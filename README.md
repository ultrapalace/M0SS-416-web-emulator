# M0SS-416 web edition

This browser instrument uses the firmware at
[4ef8c4b](https://github.com/marchingband/M0SS-416/tree/4ef8c4b3f14e7c93bf350d16b39047decb29ae16)
and its pinned Synth_Dexed revision 22b444b, with the upstream M0SS patches already
applied in `vendor/dexed/`. It runs the 16-voice FM DSP, plate reverb, panel logic,
MIDI learn, DX7 bank loader, preset store and LED renderer in WebAssembly.
The supplied six factory banks and 100 user slots are available. The browser
replaces the physical audio and SD interfaces. SD-based Scala scale selection
and the hardware MIDI SysEx dump are outside this port.

Build from this directory with Python 3 and an activated Emscripten SDK:

```sh
sh port/build.sh
node port/verify.mjs
```

Serve `dist/` over localhost or HTTPS. Web MIDI depends on browser support.

## GitHub Pages

The checked-in site is in `dist/`. Publish its contents (not the directory itself) to the root of a `gh-pages` branch with a `.nojekyll` file. In Settings → Pages, select **Deploy from a branch**, **gh-pages**, **/(root)**.

The browser build does not include the upstream MiniDexed hardware-only networking implementation. Its unused hardware source file is omitted from this port and the browser source download.
