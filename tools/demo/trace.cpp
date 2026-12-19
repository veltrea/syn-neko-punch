// trace.cpp - play a tune into the native build of Neko Punch and print what the screen shows.
//
// SPDX-License-Identifier: MIT
//
// Loads build/native/neko-punch.dylib the way the MPC does (VST2), sends the notes of a short
// tune, and after every video frame prints one line:
//
//   <frame> <25 key values 0/1> <25 cat values: frame index of assets/cat.png>
//
// tools/demo/render.py turns those lines into pictures. The cat's moves therefore come from the
// plugin itself, not from a copy of its logic.
//
// Build and run: tools/demo/make_demo.sh

#include "mpc_vst2_abi.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <vector>

namespace {

constexpr int kKeyFirst = 4, kCatFirst = 29, kNum = 25;
constexpr float kSr = 44100.0f;
constexpr int kBlock = 128;

const char* kCatLabels[] = {
    "-", "Sit", "Punch L", "Punch R",
    "R Up 0", "R Up 1", "R Up 2", "R Up 3", "R Up 4", "R Up 5",
    "R Down 0", "R Down 1", "R Down 2", "R Down 3", "R Down 4", "R Down 5",
    "L Up 0", "L Up 1", "L Up 2", "L Up 3", "L Up 4", "L Up 5",
    "L Down 0", "L Down 1", "L Down 2", "L Down 3", "L Down 4", "L Down 5"};

struct Note { double on, len; int note; };

VstIntPtr host(AEffect*, VstInt32 opcode, VstInt32, VstIntPtr, void* ptr, float)
{
    if (opcode == audioMasterVersion) return 2400;
    if (opcode == audioMasterGetSampleRate) return (VstIntPtr)kSr;
    if (opcode == audioMasterGetBlockSize) return kBlock;
    if (opcode == audioMasterCanDo && ptr) return 0;
    return 0;
}

int catIndex(AEffect* e, int param)
{
    char text[64] = {0};
    e->dispatcher(e, effGetParamDisplay, param, 0, text, 0.0f);
    std::string s(text);
    while (!s.empty() && (s.back() == ' ')) s.pop_back();
    while (!s.empty() && (s.front() == ' ')) s.erase(0, 1);
    for (int i = 0; i < (int)(sizeof kCatLabels / sizeof *kCatLabels); ++i)
        if (s == kCatLabels[i]) return i;
    std::fprintf(stderr, "unknown cat value \"%s\" on parameter %d\n", text, param);
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 4) { std::fprintf(stderr, "usage: trace <plugin.dylib> <fps> <sound 0..2>\n"); return 2; }
    const double fps = std::atof(argv[2]);
    const int sound = std::atoi(argv[3]);

    void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { std::fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }
    auto entry = (AEffect* (*)(audioMasterCallback))dlsym(lib, "VSTPluginMain");
    if (!entry) { std::fprintf(stderr, "no VSTPluginMain\n"); return 1; }
    AEffect* e = entry(&host);
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, kSr);
    e->dispatcher(e, effSetBlockSize, 0, kBlock, nullptr, 0.0f);
    e->dispatcher(e, effOpen, 0, 0, nullptr, 0.0f);
    e->setParameter(e, 1, sound / 2.0f);   // Sound: Nya / Toy Piano / Bleep
    e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0.0f);
    e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0.0f);

    // The tune (seconds, length, MIDI note). Near notes are punched, far ones are reached by a dive.
    const double b = 0.24;   // one beat
    std::vector<Note> tune;
    double t = 0.6;
    auto add = [&](int note, double beats, double gap = 0.0) { tune.push_back({t, beats * b * 0.8, note}); t += beats * b + gap; };
    add(60, 1); add(62, 1); add(64, 1); add(62, 1); add(60, 2);
    add(72, 2, 0.15);                       // dive right
    add(71, 1); add(69, 1); add(67, 2, 0.15);
    add(52, 2, 0.15);                       // dive left
    add(53, 1); add(55, 1); add(57, 1); add(55, 1);
    add(48, 2, 0.15);                       // dive to the left end
    add(60, 1); add(64, 1); add(67, 1); add(72, 3);
    const double total = t + 1.4;

    std::vector<float> left(kBlock), right(kBlock);
    float* outs[2] = {left.data(), right.data()};
    std::vector<VstMidiEvent> midi;
    std::vector<VstEvent*> ptrs;

    long long sample = 0;
    int frame = 0;
    const long long end = (long long)(total * kSr);
    while (sample < end)
    {
        midi.clear();
        for (const Note& n : tune)
        {
            for (int on = 1; on >= 0; --on)
            {
                const long long at = (long long)((on ? n.on : n.on + n.len) * kSr);
                if (at < sample || at >= sample + kBlock) continue;
                VstMidiEvent m; std::memset(&m, 0, sizeof m);
                m.type = kVstMidiType; m.byteSize = sizeof m; m.deltaFrames = (VstInt32)(at - sample);
                m.midiData[0] = (char)(on ? 0x90 : 0x80); m.midiData[1] = (char)n.note; m.midiData[2] = (char)(on ? 100 : 0);
                midi.push_back(m);
            }
        }
        if (!midi.empty())
        {
            std::vector<char> buf(sizeof(VstEvents) + midi.size() * sizeof(VstEvent*));
            auto* ev = reinterpret_cast<VstEvents*>(buf.data());
            ev->numEvents = (VstInt32)midi.size();
            for (size_t i = 0; i < midi.size(); ++i) ev->events[i] = reinterpret_cast<VstEvent*>(&midi[i]);
            e->dispatcher(e, effProcessEvents, 0, 0, ev, 0.0f);
        }
        e->processReplacing(e, nullptr, outs, kBlock);
        sample += kBlock;

        while (frame / fps * kSr <= (double)sample)
        {
            std::printf("%d", frame);
            for (int k = 0; k < kNum; ++k) std::printf(" %d", e->getParameter(e, kKeyFirst + k) > 0.5f ? 1 : 0);
            for (int k = 0; k < kNum; ++k) std::printf(" %d", catIndex(e, kCatFirst + k));
            std::printf("\n");
            ++frame;
        }
    }
    e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0.0f);
    e->dispatcher(e, effClose, 0, 0, nullptr, 0.0f);
    return 0;
}
