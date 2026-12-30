# Fluid Smoke Dynamics · Proper

**[Fluid Smoke Dynamics by itdoesntmatterwhoiam](https://github.com/itdoesntmatterwhoiam/fluid-smoke-dynamics)** · **[Original GTA VI mod by robin00795](https://github.com/robin00795/gta6-volumetric-drift-smoke)** · Unofficial fork by [Proper](https://github.com/properrrr)

Tune tire smoke, dust and snow while you drive. Keep DLSS enabled and choose whether to use Ray Reconstruction.

**[Download the full mod from Releases](https://github.com/properrrr/fluid-smoke-dynamics/releases)** · [Installation](#installation) · [Controls](#controls)

## What Proper did

- **Made Ray Reconstruction optional.** When DLSS doesn’t supply camera matrices, the smoke engine uses the VISE camera to keep smoke aligned with the car.
- **Built a standalone settings panel.** Press **Ctrl + Shift + S** to open it in the upper-right corner. The panel groups 142 controls into 10 categories and leaves F9 free for VODKA’s FPS counter.
- **Kept driving controls active.** Click switches and drag sliders with the mouse while driving. No input mode switch is required.
- **Added automatic saving, Return to default and Undo session.** Try a new look, then restore the defaults or go back to the settings you started with.
- **Added adjustable interface scaling.** Text renders at the selected size. Set `ScalePercent` from 70 to 150 in `SmokeMenu.ini`.

![Smoke settings showing the Overview tab, live adjustments and reset controls](assets/smoke-settings.webp)

## Installation

Use VODKA Continued with VISE, an NVIDIA RTX GPU and **DLSS enabled**. Use borderless or windowed mode for the panel. The new panel replaces the smoke settings in the VISE menu. **VISE itself is still required.**

> [!WARNING]
> **Run only one smoke engine.** Close the game and move any older `fumee_drift.asi`, `fumee_drift_proper.asi`, `drift_smoke_menu.asi`, `Fluid Smoke Dynamics Light.asi` or `Fluid Smoke Menu.asi` outside your plugins folder. Back up any custom settings first.

1. In [Releases](https://github.com/properrrr/fluid-smoke-dynamics/releases), download **Fluid-Smoke-Dynamics-v4.1.14-proper.1-Full.zip**. It includes both plugins and their settings. No separate download of the original mod is needed.
2. Drag the **plugins** folder into your VODKA Continued folder. For a fresh install, copy all four files. For an upgrade, replace both ASIs and keep your existing INIs to preserve your settings.
3. Start the game, drive straight for a few seconds, then press **Ctrl + Shift + S**. The included smoke settings use the Realistic preset.

## Controls

| Action | Control |
| --- | --- |
| Open or close the panel | Ctrl + Shift + S or LB + RB + D-pad Up |
| Adjust a value | Click or drag with the mouse |
| Scroll | Mouse wheel |
| Switch categories | Page Up / Page Down |
| Restore defaults | Ctrl + R twice |
| Undo this session’s edits | Ctrl + U twice |

Start with **Overview** for smoke amount, opacity and brightness. Try **Performance** if heavy smoke lowers your frame rate. To change the shortcut or panel scale, edit `plugins/SmokeMenu.ini` and restart the game.

## Troubleshooting

If the smoke is missing, confirm DLSS is enabled and check `plugins/Fluid Smoke Dynamics.log`. If the panel is missing, check that both ASIs are in the same plugins folder and switch to borderless mode.

This prerelease uses the tested 4.1.14 engine and custom menu. The ASIs retain their test labels in some logs and file details. The [upstream 4.1.15 menu changes](https://github.com/itdoesntmatterwhoiam/fluid-smoke-dynamics) apply to the VISE menu.

## Credits

- [robin00795](https://github.com/robin00795/gta6-volumetric-drift-smoke) created the original GTA VI mod, including the 3D simulation, DLSS integration and stock tire smoke suppression.
- [itdoesntmatterwhoiam](https://github.com/itdoesntmatterwhoiam/fluid-smoke-dynamics) developed Fluid Smoke Dynamics, including its dust, snow, surface effects, lighting and presets. This fork builds on [4.1.14](https://github.com/itdoesntmatterwhoiam/fluid-smoke-dynamics/releases/tag/v4.1.14).
- Volumetric Drift Smoke for Cyberpunk 2077 provided the simulation behind the original port.
- [Proper](https://github.com/properrrr) added the camera fallback and standalone settings panel.
- MinHook by Tsuda Kageyu. See the [license notice](package/licenses/MinHook.txt).

## Building from source

The original `menu/module.cpp` and batch installers under `package/` remain for upstream reference. The fork builds `menu/menu.cpp` and uses the drag-and-drop ZIP instead.

Place the VISE source under `vise/` so `vise/sdk/include` is available.

- **Windows x64** — Install Visual Studio C++20, the Windows SDK with DXC, CMake 3.24+ and Ninja. Run `build.bat` to build both plugins into `package/files`. Run `test.bat` to build and exercise the menu.
- **Linux cross-build** — Install Python 3 and LLVM-MinGW on PATH. Place the Linux DXC distribution under `dx/` with `dx/bin/dxc`. Run `bash build-linux.sh`, then `python3 package.py --plugins .`.
- **Package** — Run `python package.py` to create the full ZIP and SHA-256 checksum from `package/files`. The script refuses to overwrite an existing ZIP.
