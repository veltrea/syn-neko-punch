// Neko Punch - a joke synth for the MPC by veltrea
//
// SPDX-License-Identifier: MIT
//
// What it does:
//   A small 8-voice synth (Nya / Toy Piano / Bleep). The fun part is the screen: two octaves of
//   keys light up as notes arrive, and a cat moves over the key and punches it. When the new note
//   is 3 or more keys away, the cat dives there sideways, front paws first, in a low arc, and
//   punches when it lands.
//
// How the screen moves (the MPC gives plugins no drawing API):
//   Each key and each cat position is a film-strip picture in the skin, bound to a "display"
//   parameter (Key 01..25, Cat 01..25). The plugin works out what should be shown, writes those
//   parameters itself and tells the MPC with notifyHostParameterChanged(), so the MPC redraws the
//   frame. Only changed values are sent, at the end of each block. If anything else writes a
//   display parameter (project load, a program, automation), the next block puts it right again.
//
// Signal flow per voice:
//   Nya:       saw -> two formant band-passes (vowel i -> a -> u) , pitch starts +4 st and falls
//   Toy Piano: sine fundamental + fast-decaying inharmonic partial (x3.93)
//   Bleep:     square -> low-pass with its own fast envelope
//   -> amp envelope * velocity -> sum -> Volume -> both outputs.
//
// Parameters (indices are permanent):
//   0 Volume, 1 Sound, 2 Decay, 3 Tone, 4..28 Key 01..25 (display), 29..53 Cat 01..25 (display)

#include "mpc_plugin.h"
#include "dsp/math.h"
#include "dsp/oscillator.h"
#include "dsp/svf.h"
#include "dsp/adsr.h"
#include "dsp/smoother.h"
#include "dsp/voice.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace mpc::dsp;

namespace {

constexpr int kNumKeys = 25;          // C to C, two octaves
constexpr int kLowNote = 48;          // the leftmost key's MIDI note
constexpr int kMiddleKey = 12;        // where the cat sits at first

enum ParamIndex
{
    kVolume = 0,   // dB, master
    kSound,        // choice: Nya / Toy Piano / Bleep
    kDecay,        // ms, length of the sound
    kTone,         // %, brightness
    kKeyFirst,     // Key 01 .. Key 25: is the key lit (display only)
    kCatFirst = kKeyFirst + kNumKeys,   // Cat 01 .. Cat 25: the cat above that key (display only)
    kNumParams = kCatFirst + kNumKeys
};

enum Sound { kNya = 0, kToyPiano, kBleep };
// Values of the Cat parameters = frames of assets/cat.png (art/make_art.py frame_list()).
constexpr int kJumpLevels = 6;        // heights 0..5 above the keys (14 px apart in the picture)
enum CatPose
{
    kCatNone = 0, kCatSit, kCatPunchL, kCatPunchR,
    kDiveRUp0,                              // diving right, rising, height 0..5
    kDiveRDown0 = kDiveRUp0 + kJumpLevels,  // diving right, falling
    kDiveLUp0   = kDiveRDown0 + kJumpLevels,
    kDiveLDown0 = kDiveLUp0 + kJumpLevels
};
constexpr int kJumpMinKeys = 3;       // nearer notes are reached without a jump

// Parameter ids and names must outlive the plugin: keep them in static storage.
struct DisplayNames
{
    char keyId[kNumKeys][8], keyName[kNumKeys][12], catId[kNumKeys][8], catName[kNumKeys][12];
    DisplayNames()
    {
        for (int i = 0; i < kNumKeys; ++i)
        {
            std::snprintf(keyId[i], sizeof keyId[i], "key%02d", i + 1);
            std::snprintf(keyName[i], sizeof keyName[i], "Key %02d", i + 1);
            std::snprintf(catId[i], sizeof catId[i], "cat%02d", i + 1);
            std::snprintf(catName[i], sizeof catName[i], "Cat %02d", i + 1);
        }
    }
};
const DisplayNames& displayNames() { static DisplayNames n; return n; }

// Fold any MIDI note into the 25 keys on screen by whole octaves.
int noteToKey(int note)
{
    int k = note - kLowNote;
    while (k < 0) k += 12;
    while (k >= kNumKeys) k -= 12;
    return k;
}

} // namespace

class NekoPunch : public mpc::Plugin
{
public:
    NekoPunch() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        addParam(floatParam ("volume", "Volume", -40.0f, 6.0f, -6.0f, "dB", 1));
        addParam(choiceParam("sound",  "Sound", {"Nya", "Toy Piano", "Bleep"}, kNya));
        addParam(logParam   ("decay",  "Decay", 30.0f, 3000.0f, 450.0f, "ms", 0));
        addParam(floatParam ("tone",   "Tone", 0.0f, 100.0f, 60.0f, "%", 0));
        const DisplayNames& n = displayNames();
        for (int i = 0; i < kNumKeys; ++i) addParam(boolParam(n.keyId[i], n.keyName[i], false));
        for (int i = 0; i < kNumKeys; ++i)
            addParam(choiceParam(n.catId[i], n.catName[i],
                                 {"-", "Sit", "Punch L", "Punch R",
                                  "R Up 0", "R Up 1", "R Up 2", "R Up 3", "R Up 4", "R Up 5",
                                  "R Down 0", "R Down 1", "R Down 2", "R Down 3", "R Down 4", "R Down 5",
                                  "L Up 0", "L Up 1", "L Up 2", "L Up 3", "L Up 4", "L Up 5",
                                  "L Down 0", "L Down 1", "L Down 2", "L Down 3", "L Down 4", "L Down 5"},
                                 i == kMiddleKey ? kCatSit : kCatNone));
        if (numParams() != kNumParams) mpc::log("NekoPunch: parameter count mismatch (%d vs %d)", numParams(), (int)kNumParams);

        // Built-in programs: one per sound, levels matched by ear-free measurement (see README).
        auto program = [this](const char* name, std::initializer_list<std::pair<int, float>> overrides)
        {
            std::vector<float> v((size_t)numParams());
            for (int i = 0; i < numParams(); ++i) v[(size_t)i] = param(i).def;
            for (const auto& o : overrides) v[(size_t)o.first] = o.second;
            addProgram(name, std::move(v));
        };
        program("Nya Nya",   {{kSound, kNya},      {kDecay, 450.0f}, {kTone, 60.0f}});
        program("Toy Piano", {{kSound, kToyPiano}, {kDecay, 900.0f}, {kTone, 50.0f}});
        program("Bleep",     {{kSound, kBleep},    {kDecay, 220.0f}, {kTone, 55.0f}});
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        sampleRate_ = (float)sampleRate;
        for (auto& v : voices_)
        {
            v.osc.setSampleRate(sampleRate);
            v.sine1.setSampleRate(sampleRate);
            v.sine2.setSampleRate(sampleRate);
            v.f1.setSampleRate(sampleRate);
            v.f2.setSampleRate(sampleRate);
            v.env.setSampleRate(sampleRate);
        }
        volume_.setTime(10.0f, sampleRate);
        volume_.snap(dbToGain(get(kVolume)));
        punchSamples_ = (int)(0.110f * sampleRate_);
        minLitSamples_ = (int)(0.090f * sampleRate_);
    }

    void reset() override
    {
        for (auto& v : voices_) { v.env.reset(); v.f1.reset(); v.f2.reset(); }
        alloc_.reset();
        for (int k = 0; k < kNumKeys; ++k) { keyHeld_[k] = 0; keyMinLeft_[k] = 0; }
        catPose_ = kCatSit;
        punchLeft_ = 0;
        jumpLeft_ = 0;
        catPos_ = (float)catKey_;
        catHeight_ = 0.0f;
        volume_.snap(dbToGain(get(kVolume)));
    }

    // A preset or project load sets the parameter values but does not tell the MPC, so the MPC
    // kept showing the old knob positions until the plugin screen was reopened. Neko Punch keeps
    // no extra state; it only tells the MPC that every value may have changed.
    void loadExtraState(const uint8_t* /*data*/, size_t /*size*/) override { notifyAllParams(); }
    void stateLoadedWithoutExtra() override { notifyAllParams(); }

    void notifyAllParams()
    {
        for (int k = 0; k < numParams(); ++k) notifyHostParameterChanged(k);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        sound_ = getInt(kSound);
        tone_ = get(kTone) * 0.01f;
        const float decay = get(kDecay);
        volume_.setTarget(dbToGain(get(kVolume)));

        int pos = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            if (ev.sampleOffset > pos) { render(ctx, pos, ev.sampleOffset); pos = ev.sampleOffset; }
            handleMidi(ev, decay);
        }
        render(ctx, pos, ctx.numFrames);

        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;
        for (int i = 0; i < ctx.numFrames; ++i)
        {
            L[i] = softClip(L[i] * volume_.process());
            if (R) R[i] = L[i];
        }

        advanceDisplayTimers(ctx.numFrames);
        publishDisplay();
    }

private:
    static constexpr int kNumVoices = 8;
    static constexpr int kCtrl = 16;   // samples between pitch / filter updates

    struct Voice
    {
        PolyBlepOsc osc;
        WavetableSine sine1, sine2;
        SVF f1, f2;
        ADSR env;
        int sound = kNya;
        float baseHz = 440.0f, vel = 1.0f;
        float age = 0.0f;          // seconds since note on
        float decaySec = 0.45f;
        float partial = 0.0f, partialMul = 0.0f;   // Toy Piano partial / Bleep filter envelope
        int ctrl = 0;
    };

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name         = "Neko Punch";
        info.vendor       = "veltrea";   // must match plugin.json "manufacturer"
        info.uniqueId     = MPC_FOURCC('V', 'N', 'J', '6');   // must match plugin.json "uid"
        info.version      = 1000;
        info.isInstrument = true;
        info.numInputs    = 0;
        info.numOutputs   = 2;
        return info;
    }

    // ----- MIDI -------------------------------------------------------------
    void handleMidi(const mpc::MidiEvent& ev, float decayMs)
    {
        if (ev.isNoteOn())
        {
            const int vi = alloc_.noteOn(ev.note(), ev.velocity());
            startVoice(voices_[vi], ev.note(), ev.velocity(), decayMs);

            const int k = noteToKey(ev.note());
            ++keyHeld_[k];
            keyMinLeft_[k] = minLitSamples_;
            // Time between notes, for the dive length. Notes closer than 30 ms are a chord: ignored.
            if (sinceNote_ > (int)(0.030f * sampleRate_)) lastGap_ = sinceNote_;
            sinceNote_ = 0;
            goTo(k);                                       // the cat goes to the newest note
        }
        else if (ev.isNoteOff())
        {
            const int vi = alloc_.noteOff(ev.note());
            if (vi >= 0) voices_[vi].env.noteOff();
            const int k = noteToKey(ev.note());
            if (keyHeld_[k] > 0) --keyHeld_[k];
        }
        else if (ev.isAllNotesOff())
        {
            alloc_.allNotesOff([this](int vi) { voices_[vi].env.noteOff(); });
            for (int k = 0; k < kNumKeys; ++k) keyHeld_[k] = 0;
        }
    }

    void startVoice(Voice& v, int note, int velocity, float decayMs)
    {
        v.sound = sound_;
        v.baseHz = midiToHz((float)note);
        v.vel = 0.35f + 0.65f * (float)velocity / 127.0f;
        v.age = 0.0f;
        v.decaySec = decayMs * 0.001f;
        v.ctrl = 0;
        v.f1.reset(); v.f2.reset();
        v.osc.resetPhase(); v.sine1.resetPhase(); v.sine2.resetPhase();
        switch (v.sound)
        {
            case kNya:
                v.osc.setWave(2);   // saw
                v.env.set(12.0f, decayMs, 0.0f, 80.0f);
                break;
            case kToyPiano:
                v.env.set(1.0f, decayMs, 0.0f, 120.0f);
                v.partial = 1.0f;
                v.partialMul = std::exp(-1.0f / (0.035f * sampleRate_));   // partial dies in ~35 ms
                break;
            default:   // Bleep
                v.osc.setWave(3);   // square
                v.osc.setPulseWidth(0.5f);
                v.env.set(1.0f, decayMs, 0.0f, 40.0f);
                v.partial = 1.0f;
                v.partialMul = std::exp(-1.0f / (0.060f * sampleRate_));   // filter closes in ~60 ms
                break;
        }
        v.env.noteOn();
    }

    // ----- audio ------------------------------------------------------------
    void render(mpc::ProcessContext& ctx, int from, int to)
    {
        float* out = ctx.outputs[0];
        const float dt = 1.0f / sampleRate_;
        for (int vi = 0; vi < kNumVoices; ++vi)
        {
            Voice& v = voices_[vi];
            if (!alloc_.isActive(vi)) continue;
            for (int i = from; i < to; ++i)
            {
                if (v.ctrl-- <= 0) { v.ctrl = kCtrl - 1; updateVoice(v); }
                const float a = v.env.process() * v.vel;
                float y = 0.0f;
                switch (v.sound)
                {
                    case kNya:
                    {
                        const float x = v.osc.process();
                        y = v.f1.process(x, SVF::Mode::Bandpass) + 0.75f * v.f2.process(x, SVF::Mode::Bandpass);
                        y *= 0.5f;
                        break;
                    }
                    case kToyPiano:
                    {
                        const float p = v.sine2.process() * v.partial;
                        v.partial *= v.partialMul;
                        y = 0.55f * v.sine1.process(0.12f * p) + (0.1f + 0.5f * tone_) * p;
                        break;
                    }
                    default:
                    {
                        y = 0.8f * v.f1.process(v.osc.process(), SVF::Mode::Lowpass);
                        v.partial *= v.partialMul;
                        break;
                    }
                }
                out[i] += y * a;
                v.age += dt;
            }
            if (!v.env.isActive()) alloc_.voiceFinished(vi);
        }
    }

    // Control-rate updates: pitch glide, vowel, filter.
    void updateVoice(Voice& v)
    {
        const float nyq = 0.45f * sampleRate_;
        switch (v.sound)
        {
            case kNya:
            {
                // Pitch starts 4 semitones high and falls in ~0.1 s ("nya" rather than "a").
                const float semis = 4.0f * std::exp(-v.age / 0.035f);
                v.osc.setFrequency(clamp(v.baseHz * semitonesToRatio(semis), 10.0f, nyq));
                // Vowel: i -> a over 0.12 s, then a -> u over the rest of the decay.
                float f1, f2;
                if (v.age < 0.12f)
                {
                    const float t = v.age / 0.12f;
                    f1 = lerp(300.0f, 800.0f, t);  f2 = lerp(2300.0f, 1250.0f, t);
                }
                else
                {
                    const float t = clamp((v.age - 0.12f) / (v.decaySec + 0.05f), 0.0f, 1.0f);
                    f1 = lerp(800.0f, 380.0f, t);  f2 = lerp(1250.0f, 850.0f, t);
                }
                const float res = 0.55f + 0.38f * tone_;
                v.f1.set(clamp(f1, 50.0f, nyq), res);
                v.f2.set(clamp(f2, 50.0f, nyq), res);
                break;
            }
            case kToyPiano:
                v.sine1.setFrequency(clamp(v.baseHz, 10.0f, nyq));
                v.sine2.setFrequency(clamp(v.baseHz * 3.93f, 10.0f, nyq));
                break;
            default:
            {
                v.osc.setFrequency(clamp(v.baseHz, 10.0f, nyq));
                const float open = 1.0f + (2.0f + 14.0f * tone_) * v.partial;
                v.f1.set(clamp(v.baseHz * open, 50.0f, nyq), 0.3f);
                break;
            }
        }
    }

    // ----- screen -----------------------------------------------------------
    // Send the cat to key k: a near key is reached at once, a far one with a jump. A new note during
    // a jump starts a new jump from where the cat is in the air.
    void goTo(int k)
    {
        const float dist = std::fabs((float)k - catPos_);
        if (jumpLeft_ <= 0 && dist < (float)kJumpMinKeys)
        {
            catKey_ = k;
            catPos_ = (float)k;
            punch();
            return;
        }
        jumpFrom_ = catPos_;
        jumpTo_ = k;
        jumpH0_ = catHeight_;
        // A dive is short (0.09 .. 0.16 s), and shorter still when notes come quickly, so the cat
        // always lands before the next note; otherwise it would keep starting over in the air and
        // never reach the far key. Farther dives go a little higher (2 .. 5 levels): a low arc, so
        // it reads as flying sideways rather than jumping up.
        float sec = clamp(0.08f + 0.004f * dist, 0.09f, 0.16f);
        if (lastGap_ > 0) sec = std::min(sec, 0.7f * (float)lastGap_ / sampleRate_);
        sec = std::max(sec, 0.04f);
        jumpTotal_ = jumpLeft_ = (int)(sec * sampleRate_);
        jumpPeak_ = clamp(1.5f + 0.25f * dist, 2.0f, (float)(kJumpLevels - 1));
        punchLeft_ = 0;
    }

    void punch()
    {
        catPose_ = nextPawLeft_ ? kCatPunchL : kCatPunchR;
        nextPawLeft_ = !nextPawLeft_;
        punchLeft_ = punchSamples_;
    }

    void advanceDisplayTimers(int frames)
    {
        if (sinceNote_ < (1 << 30)) sinceNote_ += frames;
        for (int k = 0; k < kNumKeys; ++k)
            keyMinLeft_[k] = keyMinLeft_[k] > frames ? keyMinLeft_[k] - frames : 0;
        if (jumpLeft_ > 0)
        {
            jumpLeft_ -= frames;
            if (jumpLeft_ <= 0)
            {
                jumpLeft_ = 0;                 // landed: punch the key
                catKey_ = jumpTo_;
                catPos_ = (float)jumpTo_;
                catHeight_ = 0.0f;
                punch();
            }
            else
            {
                const float t = 1.0f - (float)jumpLeft_ / (float)jumpTotal_;
                catPos_ = lerp(jumpFrom_, (float)jumpTo_, t);
                catHeight_ = jumpH0_ * (1.0f - t) + 4.0f * jumpPeak_ * t * (1.0f - t);
                catKey_ = (int)std::lround(clamp(catPos_, 0.0f, (float)(kNumKeys - 1)));
                const int level = (int)clamp(std::round(catHeight_), 0.0f, (float)(kJumpLevels - 1));
                const bool right = (float)jumpTo_ >= jumpFrom_;
                const int base = right ? (t < 0.5f ? kDiveRUp0 : kDiveRDown0)
                                       : (t < 0.5f ? kDiveLUp0 : kDiveLDown0);
                catPose_ = base + level;
            }
            return;
        }
        if (punchLeft_ > 0)
        {
            punchLeft_ -= frames;
            if (punchLeft_ <= 0) { punchLeft_ = 0; catPose_ = kCatSit; }
        }
    }

    // Send only the display parameters whose value is not what should be shown.
    void publishDisplay()
    {
        for (int k = 0; k < kNumKeys; ++k)
        {
            const bool lit = keyHeld_[k] > 0 || keyMinLeft_[k] > 0;
            pushIfDifferent(kKeyFirst + k, lit ? 1.0f : 0.0f);
            pushIfDifferent(kCatFirst + k, (float)(k == catKey_ ? catPose_ : kCatNone));
        }
    }

    void pushIfDifferent(int index, float plain)
    {
        const float norm = param(index).toNormalised(plain);
        if (std::fabs(getNormalised(index) - norm) < 1.0e-4f) return;
        setNormalised(index, norm);
        notifyHostParameterChanged(index);
    }

    Voice voices_[kNumVoices];
    VoiceAllocator<kNumVoices> alloc_;
    Smoother volume_;
    float sampleRate_ = 44100.0f;
    int sound_ = kNya;
    float tone_ = 0.6f;

    int keyHeld_[kNumKeys] = {};
    int keyMinLeft_[kNumKeys] = {};
    int catKey_ = kMiddleKey;
    int catPose_ = kCatSit;
    bool nextPawLeft_ = true;
    int punchLeft_ = 0;
    float catPos_ = (float)kMiddleKey;   // where the cat is, in keys (fractional while jumping)
    float catHeight_ = 0.0f;             // height above the keys, in picture levels
    int jumpLeft_ = 0, jumpTotal_ = 1;   // samples
    float jumpFrom_ = 0.0f, jumpH0_ = 0.0f, jumpPeak_ = 0.0f;
    int jumpTo_ = kMiddleKey;
    int sinceNote_ = 1 << 30;            // samples since the last note on
    int lastGap_ = 0;                    // samples between the last two notes (0 = not known yet)
    int punchSamples_ = 4851;
    int minLitSamples_ = 3969;
};

MPC_PLUGIN_ENTRY(NekoPunch)
