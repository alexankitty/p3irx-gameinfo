# Game Info (IRX)

Tells other mods whether Persona 3 FES (SLUS-21621) runs on a PS2 or in PCSX2, and how much it's upscaled.
A [PS2-IRX-ME](https://github.com/Primogenitor33/ps2-irx-me) plugin.

## Install

With AemulusCPMM, drop the package on its window, turn it on and build. By hand:

1. Set up [PS2-IRX-ME](https://github.com/Primogenitor33/ps2-irx-me/releases/latest) 1.0.0 or newer.
2. Copy `gameinfo.irx` into `irxme/p3fes/` next to the game and add it to `plugins.txt` there, above the mods that use it.

## Use it in a mod

Include the header after `irxme.hpp`, `irxme_ee.hpp` or `irxme_ram.hpp`. It works in all three.

```cpp
#include "../../p3irx-gameinfo/include/p3gameinfo.hpp"

if (game_platform() == PLATFORM_PCSX2 && game_scale() > NATIVE_SCALE) ...
```

| Function | Returns |
|---|---|
| `game_platform()` | `PLATFORM_PS2` or `PLATFORM_PCSX2` |
| `game_scale()` | The resolution in percent: 100 is native, 150 is 1.5x, 400 is 4x. 0 is unknown |
| `game_info_loaded()` | Whether `gameinfo.irx` is there |
| `measure_game_scale()` | Nothing. Measures again in the next frame |

- The platform is known while plugins load, the resolution from the first frame on. Ask each time you need it.
- Without `gameinfo.irx`, EE code still gets the platform, and 100 on a PS2. In PCSX2 the resolution is unknown, and code on the IOP gets `PLATFORM_UNKNOWN`.
- The resolution is measured again in every new area and every 10 seconds.
- The library uses `00A80000` to `00A82000` in main RAM.

`example/` writes both to the log.

## When the resolution is unknown

`game_scale()` stays 0 in PCSX2 with **Hardware Download Mode** on anything but accurate. With [Mod Settings](https://github.com/Primogenitor33/p3-mod-settings-lib), choose the resolution in the game: **Config**, then **R1**. This page isn't there on a PS2. The default for new playthroughs goes behind the name in `plugins.txt`, such as `gameinfo.irx 4` for 4x.

## Build

You need [the toolchain](https://github.com/Primogenitor33/ps2-irx-me/blob/main/docs/TOOLCHAIN.md) and PS2-IRX-ME.

    git clone https://github.com/Primogenitor33/ps2-irx-me ../ps2-irx-me
    git clone https://github.com/Primogenitor33/p3-mod-settings-lib ../p3-mod-settings-lib
    (cd ../ps2-irx-me && g++ -std=c++23 -O2 -Iinclude -Igames -o irxme tools/*.cpp games/games.cpp)
    python3 Package.py

The Aemulus package goes to `build/package`. The variable `IRXME_SDK` sets another folder for PS2-IRX-ME.

GitHub builds the package on every push. A tag like `v1.0.0` makes a draft release with it.

## Credits

Alexankitty. GPLv3, see `LICENSE`.
