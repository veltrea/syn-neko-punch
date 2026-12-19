# Neko Punch

A joke synth for the MPC by veltrea. Two octaves of keys on the screen light up as notes arrive,
and a cat moves over the key and punches it, left paw and right paw in turn.

![Neko Punch: the cat punches the lit keys and dives to far ones](docs/images/neko-punch.gif)

The animation is put together on a Mac from the plugin's own picture values (`tools/demo/make_demo.sh`).
On the MPC the four knobs (Volume, Sound, Decay, Tone) are also shown above the cat.

Specification: [SPEC.md](SPEC.md) (Japanese: [SPEC.ja.md](SPEC.ja.md)).

## Controls

| Knob | Range | What it does |
|---|---|---|
| Volume | -40 to +6 dB | Master volume |
| Sound | Nya / Toy Piano / Bleep | Nya is a meow-like voice (formant filters gliding i -> a -> u, pitch falling into the note) |
| Decay | 30-3000 ms | How long a note sounds |
| Tone | 0-100 % | Brightness: formant strength, bell partial, or filter opening |

Parameters 4-53 (Key 01-25, Cat 01-25) only drive the pictures. The plugin writes them itself.

Notes 48-72 map to the 25 keys; other notes are shifted by octaves onto them. Up to 8 notes sound at once.

## Built-in programs

Nya Nya, Toy Piano, Bleep (single-note peaks matched within 0.3 dB). Add your own as preset files in
`VST2 Plugins/Presets/veltrea - VST - Neko Punch/` (format: `docs/presets.md`).

## Status

- Builds for arm32 and arm64; host simulator: 19 passed, 0 warnings, 0 failures.
- Not yet checked on an MPC: whether the key and cat pictures follow the values the plugin sets,
  whether the redraw keeps up with fast playing, and whether the MPC records parameters 4-53 when
  writing automation. If the pictures do not move, they will be rebuilt as knob components.
- CPU: about 0.06 % of a desktop core per block; expected to be light on the MPC.

## Pictures

`art/make_art.py` draws everything in `assets/` (an original cat) and prints the `pictures` list used in `ui.json`
(`python3 art/make_art.py --ui`).

Licence: MIT.
