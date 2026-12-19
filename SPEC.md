# Neko Punch specification

Neko Punch is a joke synth for the MPC. When a MIDI note arrives, that key lights up on an on-screen
keyboard, and a cat on the screen moves over the key and punches it.

## 1. The screen moves by switching film-strip frames from parameters

An MPC plugin cannot draw its own graphics; it can only place the MPC's skin components.

- A film strip (frames stacked vertically in one PNG) is bound to one parameter; the value picks the frame.
- On a note, the plugin changes that parameter and calls `notifyHostParameterChanged()`.
- The MPC redraws the frame. That is how the keys and the cat move.

Knob film strips following plugin-made changes were confirmed on an MPC One on 2026-12-05.
Whether `ui.json` `pictures` (Image components) follow the same way is not yet confirmed (section 7).

## 2. Layout (one 1280 x 628 page)

- Top row (y 20-127): four knobs for the sound.
- Middle (y ~200-410): where the cat sits.
- Bottom (y 410-618): two octaves of keys, C to C (15 white, 10 black, 25 keys).

## 3. Parameters (permanent once released)

| Index | Name | Purpose |
|---|---|---|
| 0 | Volume | Master volume, -40 to +6 dB, default -6 dB |
| 1 | Sound | Nya (meow-like), Toy Piano, Bleep |
| 2 | Decay | Length of the sound, 30-3000 ms |
| 3 | Tone | Brightness, 0-100 % |
| 4-28 | Key 01-Key 25 | Display only: is the key lit (Off / On) |
| 29-53 | Cat 01-Cat 25 | Display only: the cat above that key (none / sit / punch L / punch R / diving right or left, rising at height 0-5 / falling at height 0-5) |

Parameters 4-53 exist only to drive the pictures. The plugin writes them itself; if anyone else
changes them, the plugin puts the right value back on the next block.

## 4. Notes to keys

- Notes 48-72 map to the 25 keys directly; other notes are shifted by octaves into that range.
- A key stays lit while held, and for at least 90 ms so short notes are visible.

## 5. The cat

- One cat, starting seated over the middle key (Key 13).
- On a note it moves over that key and punches, alternating left and right paws.
- The punch pose lasts 110 ms, then the cat sits again where it is.
- For a chord, it goes to the last note that arrived.

### 5.1 Far keys: the cat dives there sideways

- When the new key is 3 or more keys away from the cat, the cat dives there sideways, head first,
  front paws stretched out ahead. Within 2 keys it moves at once, as before.
- The path is a low arc, so it reads as flying sideways rather than jumping up.
- A dive takes 0.09-0.16 s, a little longer for farther keys, and goes a little higher.
- When notes come quickly, the dive takes 70 % of the time between the last two notes, so the cat
  always lands before the next note. Notes closer than 30 ms are a chord and are not counted.
- Rising, the nose tilts up a little; falling, it tilts down. It faces the way it flies.
- It punches when it lands. The key lights as soon as the note arrives.
- A new note during a dive starts a new dive from where the cat is in the air.
- Sideways the cat moves key by key; its height has 6 levels, 14 px apart.

## 6. Sound (8 voices)

- **Nya**: a bright oscillator through two formant band-pass filters that glide from an "i"-like vowel
  to "a" and then toward "u", with the pitch starting a little high and falling in 0.1 s.
- **Toy Piano**: two sines, the fundamental and a fast-decaying high partial.
- **Bleep**: a square wave through a closing low-pass filter.

Tone sets the formant strength (Nya), the amount of the high partial (Toy Piano) or the filter opening (Bleep).

## 7. To check on the MPC

1. Do the `pictures` follow values the plugin changes? If not, rebuild the cat and keys as knob components.
2. Does the redraw keep up with fast playing?
3. Does the MPC record parameters 4-53 while writing automation?

## 8. Built-in programs

Nya Nya, Toy Piano, Bleep, with matched levels.
