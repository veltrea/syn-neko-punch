# Neko Punch

A joke synth for the MPC by veltrea. Two octaves of keys on the screen light up as notes arrive,
and a cat moves over the key and punches it, left paw and right paw in turn.

![Neko Punch: the cat punches the lit keys and dives to far ones](docs/images/neko-punch.gif)

The animation is put together on a Mac from the plugin's own picture values (`tools/demo/make_demo.sh`).
On the MPC the four knobs (Volume, Sound, Decay, Tone) are also shown above the cat.

Specification: [SPEC.md](SPEC.md) (Japanese: [SPEC.ja.md](SPEC.ja.md)).

## Installing on the MPC

Requires MPC OS 3.10.1 or later.

1. Download the zip from [Releases](https://github.com/veltrea/syn-neko-punch/releases) and unzip it.
2. Copy the folder `veltrea - VST - Neko Punch`, keeping its name, into the `VST2 Plugins` folder at the top level of
   an MPC drive (internal, USB or SD card). Create that folder if it does not exist.
3. On the MPC, open `Preferences > Enhancements (Beta)` and switch on both `Enable Enhancements` and
   `External Plugin Support`.
4. Create a Plugin program and pick Neko Punch under `External Plugins`. Play it from the pads or a keyboard.

Third-party plugins are not supported by inMusic / Akai. Save your work often.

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
`VST2 Plugins/Presets/veltrea - VST - Neko Punch/`.

## Status

- Test version. Builds for arm32 and arm64; host simulator: 20 passed, 0 warnings, 0 failures.
- Checked on an MPC One: after loading a saved preset, the knobs on the screen change to the saved values straight away.
- Not yet checked on an MPC: whether the key and cat pictures follow the values the plugin sets,
  whether the redraw keeps up with fast playing, and whether the MPC records parameters 4-53 when
  writing automation.
- CPU: about 0.06 % of a desktop core per block; expected to be light on the MPC.

## Pictures

`art/make_art.py` draws everything in `assets/` (an original cat) and prints the `pictures` list used in `ui.json`
(`python3 art/make_art.py --ui`).

Licence: MIT.
