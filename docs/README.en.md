# Orbit for Codex

A click-through starfield for the Codex desktop app on Windows. Orbit follows the foreground window, extends across the sidebar and pauses drawing when Codex loses focus. It runs locally without modifying the app.

**[Download for Windows x64](https://github.com/allowing8628/codex-orbit/releases/latest)** · [中文说明](../README.md) · [MITNC-1.0](../LICENSE)

> **No Claude access.** The maintainer objects to Claude, Claude Code and Anthropic's crawlers and agents reading, indexing or processing this repository or its releases. Please do not submit project material to Claude. The [full notice](../CLAUDE.md) leaves [MITNC-1.0 §2(c)](../LICENSE#L61-L69) and third-party asset licenses unchanged.

![Full-brightness preview of the spiral galaxy, Sun, Moon and Earth](preview.png)

The standalone preview has a black background. The live overlay preserves the native Codex background and dims the reading area. A dark theme works best.

| Model | Scene | Pointer interaction |
| --- | --- | --- |
| Astra | A counterclockwise spiral galaxy, about 262 seconds per revolution | Pull nearby stars toward the pointer |
| Sol | Moving solar granules and prominences | Light up the solar limb |
| Luna / Lunna | Lunar maria and craters under shifting light | Illuminate the surface |
| Terra | Rotating Earth with drifting clouds and night lights | Draw an aurora |

## Run

Extract the Windows x64 ZIP and launch `Orbit.exe`. Bring Codex to the foreground. Left-click the galaxy icon in the notification area to pause or resume. Right-click for automatic or manual scenes, three brightness levels, a 60 or 120 FPS target, preview or exit.

Run the executable again to preview the four scenes, or start `Orbit.exe /preview` without Codex. Press **1–4** to select a scene, the arrow keys or space to cycle, and **Esc** to close the viewer. Preview shortcuts are local to the viewer.

Tested on Windows 11 x64 with Direct3D 11. Actual frame rate depends on refresh rate, power mode and GPU load. The portable build is unsigned. Each release includes a SHA-256 checksum for the ZIP file.

## Privacy and compatibility

Orbit recognizes the packaged `OpenAI.Codex` app for Windows. It reads the saved conversation route and model metadata from `CODEX_HOME` or the default `.codex` folder. It does not query conversation text. See [model.h](../src/model.h) for all queries. No network service, installation, app injection, global shortcuts or startup task is used.

The client can defer saving a model selection until the next message. Multiple windows and changes to the client's local data format can also affect automatic selection. Use the tray menu to pin a scene. The tray app stays open after Codex closes. To uninstall, exit from the tray and remove the extracted folder.

## Build

Use Windows x64, PowerShell and [Zig 0.14.1](https://ziglang.org/download/#release-0.14.1). Run the following from the repository root. Pass `-Zig` with the compiler path if Zig is not on PATH.

```powershell
.\build.ps1 -Package
.\build\Orbit.exe /preview
```

The renderer embeds all assets. The executable is written to `build\`, and the ZIP and checksum are written to `dist\`. For the local integration tests, use an interactive Windows desktop with a Direct3D 11 GPU and Python 3.

```powershell
python -m pip install -r requirements-dev.txt
.\build.ps1 -Test
```

Tests use synthetic model metadata and compare rendered frames to check rotation direction, transition continuity and pointer response. Long-run checks sample specific animation times. To regenerate the five textures, place the four source images named in [ASSET_NOTICES.md](../ASSET_NOTICES.md) in `input\` and run `python tools/textures.py`. The results go to `build\textures\`.

## License

The original code and artwork are source-available under the [MIT + NO CLAUDE License, MITNC-1.0](../LICENSE). Its exclusions include Anthropic and other parties defined by the license. These restrictions conflict with [section 5 of the Open Source Definition](https://opensource.org/osd). Keep the full license and the [third-party notices](../ASSET_NOTICES.md) with redistributed copies. Orbit is an independent project and is unaffiliated with OpenAI.
