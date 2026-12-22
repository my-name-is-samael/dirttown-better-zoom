# BetterZoom

A mod for Dirt Town: zoom the camera on foot with the mouse wheel, as the game already lets you do in the machines.

![the mod's preview image](assets/preview.webp)

## Features
- The mouse wheel moves the camera closer or further while you are on foot.
- The zoom is saved.
- With Mod Controls, **Zoom in** and **Zoom out** can be bound to keys or gamepad buttons (Controls page, under MODS; none by default). They work on foot and in the machines, and do what the wheel does.
- Range: x0.50 to x1.25 of the game's own distance, the same as in the machines.

## Requirements
- **[Dirt Town Mod Loader](https://www.nexusmods.com/dirttown/mods/87)** (loader 4.1.1 or newer) on Dirt Town v0.2.0 (game id `8bc760ee0dcf`).
- Optional: **[Mod Controls](https://github.com/my-name-is-samael/dirttown-mod-controls)** (the zoom keys). The wheel works without it.

## Installation
1. Install the Dirt Town Mod Loader and check that the game starts with it.
2. Copy the `better_zoom` folder (`mod.toml`, the DLL and `lang`) into `<Dirt Town>/mods/`, with `mod_controls` next to it if you want the zoom keys.
3. Start the game. `mods/modloader.log` says what the mod did (its lines start with `better_zoom:`).

## Limitations
- While a grade stick is selected, the wheel sets its height, as in the game: it does not zoom.
- The wheel is ignored while the mouse is over one of the game's windows.
- A key bound to zoom is not reserved: if the game already uses it, both actions happen.
- One game build only: on another one the mod turns itself off.

## Building from source
Copy `modloader.h` from the loader SDK into `include/`, then run `build.bat`. The result is in `dist/better_zoom/`.

## AI disclosure
This mod was written with the help of an AI assistant (Anthropic's Claude, through Claude Code): the code, the documentation and the translations were drafted by the AI, from my requests, game analysis and feedback. I test the result in the game, but it may still contain mistakes: please report any problem you find.

## License
GPL-3.0, see [LICENSE](LICENSE).

## Support
If you enjoy this mod, you can support my work by buying me a coffee. It is never expected, and the mod stays free either way. Thank you!

<p align="center">
  <a href="https://buymeacoffee.com/TontonSamael"><img src="assets/buymeacoffee.png" alt="Buy me a coffee" width="200"></a>
</p>
