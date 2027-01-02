<div align="center">

<img src="docs/images/logo.png" alt="Shadows Input" width="180">

# Shadows Input

**A native input overlay plugin for OBS Studio.**

Keyboard · Mouse · Gamepad · Steering wheel & pedals

**Version 1.6.1** · Windows x64 · OBS Studio 33.0.3 · GPL-2.0-or-later

[Download](#download-version-161) · [Features](#features) · [Installation](#installation) · [Layout Editor](#layout-editor) · [Documentation](README-RU.md)

[Русский](README.md) · **English**

Developed by **Shadows Captains**

</div>

---

## About

**Shadows Input** displays keyboard and mouse input, gamepad buttons and analog sticks, steering wheel rotation, and pedal travel as an OBS source with a transparent background.
Choose a game-inspired theme to fit your stream or create a custom layout in the visual Layout Editor.

Built for streamers, content creators, competitive players, and sim racing enthusiasts.

## Features

| Device | What you can display |
| --- | --- |
| Keyboard | Full keyboard, gaming key sets, customizable legends |
| Keyboard + mouse | Gaming or full keyboard alongside five mouse buttons and scrolling |
| Mouse | Primary and side buttons, scroll wheel |
| Gamepad | Buttons, D-pad, two analog sticks, and analog triggers |
| Steering wheel | Steering angle, accelerator, brake, clutch, buttons, and hats |
| USB pedals | Independent device assignment, calibration, and saved settings |

- **36 game-specific layouts** available directly in OBS source properties.
- **43 design options**, including five general themes, 36 game-inspired themes, custom colors, and automatic theme selection.
- **27 steering wheel profiles** for Logitech, Thrustmaster, and MOZA.
- **71 ready-to-use templates** in the visual editor, with search and categories.
- Automatic wheel detection by device name and USB identifier.
- Live input preview, button and axis assignment, and pedal calibration.
- Personal template library, file and folder import, and JSON export.
- Adjustable transparency, colors, and PNG textures.
- OBS plugin localization in English, Russian, and Ukrainian.

## New in 1.6.1

Choose **Keyboard + mouse** in the source properties to show both devices without a gamepad. Clear the custom JSON path to use a built-in layout.

The editor’s **Одиночные игры** (single-player) category adds eight customizable layouts with matching themes for DOOM: The Dark Ages, Serious Sam Classic, Serious Sam 4, Palworld, Cyberpunk 2077, The Witcher 3: Wild Hunt, Metro Exodus, and Half-Life 2.

![New game layouts](docs/images/single-player.png)

## Game-inspired designs

Select a game to apply its matching theme automatically, or choose any design manually for your layout.

<div align="center">
  <img src="docs/images/game-designs.png" alt="28 game-inspired Shadows Input designs" width="100%">
</div>

Templates include Counter-Strike 2, VALORANT, Apex Legends, Fortnite, PUBG, Minecraft, Rust, GTA V, League of Legends, Dota 2, Forza, Assetto Corsa, and more.

## Steering wheel support in version 1.6

| Logitech | Thrustmaster | MOZA |
| --- | --- | --- |
| G25, G27, G29 | T128, T150, TMX | R3, R5, R9 |
| G920, G923, PRO | T248, T300 RS, TX | R12, R16, R21 |
| Driving Force GT / Pro, MOMO | T500 RS, TS-PC, TS-XW, T-GT / T-GT II, T598 | Shared R16 / R21 profile |

<div align="center">
  <img src="docs/images/wheel-preview.png" alt="Steering wheel rotation, pedal travel, and button overlay example" width="480">
</div>

Device detection uses SDL to determine the available axes, buttons, and hats. You can calibrate the recommended layout and assign separately connected USB pedals. Ready-to-use starting layouts are also available in [layouts/wheels](layouts/wheels).

> [!NOTE]
> Initial axis assignments depend on your drivers, hardware configuration, and USB connection mode. Check the accelerator, brake, and clutch in live preview. All profiles were tested programmatically with virtual SDL devices and sample input data. Individual physical wheel models still require hardware testing.

## Download version 1.6.1

All Windows packages are available in [downloads/v1.6.1](downloads/v1.6.1).

| Package | Contents | Download |
| --- | --- | --- |
| **Shadows Input 1.6.1** | OBS 33.0.3 x64 plugin, installer, Live Editor, and layouts | [Download ZIP](https://github.com/Notchcrus/Shadows-Input/raw/refs/heads/main/downloads/v1.6.1/Shadows-Input-1.6.1-OBS-33.0.3-Windows-x64.zip) |
| **Live Editor 1.6.1** | Standalone visual layout editor with SDL input preview | [Download ZIP](https://github.com/Notchcrus/Shadows-Input/raw/refs/heads/main/downloads/v1.6.1/Shadows-Input-Editor-1.6.1.zip) |
| **Source code** | C++17 source, editor, and build scripts | [Download ZIP](https://github.com/Notchcrus/Shadows-Input/raw/refs/heads/main/downloads/v1.6.1/Shadows-Input-1.6.1-source.zip) |

[SHA-256 checksums](downloads/v1.6.1/SHA256SUMS.txt)

## Installation

**Requirements:** Windows x64 and OBS Studio 33.0.3.

1. Download the [Shadows Input 1.6.1 package](#download-version-161).
2. Extract the archive and close OBS Studio.
3. Run **INSTALL.cmd** as administrator.
4. Start OBS Studio and add the **Shadows Input** source.
5. Choose your device, game preset, and design in the source properties.

Portable installation is supported. See the [detailed documentation (Russian)](README-RU.md) for the installation path and additional options.

## Layout Editor

The local editor lets you create, customize, test, and save your input overlay before using it in OBS.

1. Run **Shadows-Input-Editor-Live.exe** from the extracted package.
2. Select a preset or apply the recommended layout for your connected steering wheel.
3. Enable live input (**Живой ввод**), then assign your buttons and axes and calibrate the pedals.
4. Choose a design and click Save JSON (**Сохранить JSON**).
5. In OBS, select the saved file in the **Custom JSON layout** source property and enable the option to use its design.

The current editor uses Russian labels. The Windows Live Editor provides matching SDL device indices for OBS. The HTML editor can also be opened directly, with gamepad and wheel access depending on the browser's Gamepad API support.

## Privacy

Shadows Input operates locally and displays the current input state. Input history is neither stored nor sent to external servers. The Live Editor runs on the local loopback address, 127.0.0.1.

Hide the OBS source or disable input display before entering private information.

## Build and validation

C++17 · OBS SDK · Qt 6 · SDL3 · HTML/CSS/JavaScript

The project builds on Windows using Visual Studio and CMake. Version 1.6.1 targets OBS Studio 33.0.3 x64. Plugin loading and source properties were tested with libobs 33.0.3 and 33.1.0.

Validation includes loading the DLL through libobs, game layouts, JSON export, device detection, calibration, independent USB device assignment, and installation into a test directory. Full live graphical testing in OBS and physical hardware validation are still pending.

- [Detailed build documentation (Russian)](README-RU.md)
- [GitHub Actions](https://github.com/Notchcrus/Shadows-Input/actions)
- [Report an issue](https://github.com/Notchcrus/Shadows-Input/issues)

## License

The source code is available under the [GPL-2.0-or-later license](LICENSE). SDL3, Qt, and OBS Studio are distributed under their respective licenses.

<div align="center">

**Shadows Captains · Shadows Input**

</div>
