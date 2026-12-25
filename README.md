# Z-Vita

Unofficial native PS Vita port of the PC game *Z* by The Bitmap Brothers (GOG version).
**No game files and no game code are included.** You need your own copy of the game.

> This project is made with AI (Claude). Paxrisen only contributed the ideas and tested on real hardware.

This is the development repository (German notes). **Downloads and guide: [Paxrisen/z-vita](https://github.com/Paxrisen/z-vita)**

## Features
- Runs natively at the original game speed, all 20 levels and videos
- Original 1996 interface and modern interface, switchable at any time; four zoom steps
- Vita menu (English/German), assignable buttons, sticks, D-pad and touch, 25 medals
- Multiplayer for two Vitas (red against blue, five maps): ad-hoc, same Wi-Fi or Internet with a code. The game's own, disabled network mode is re-enabled
- Text chat with an on-screen keyboard in the style of the game (SELECT+R) and voice chat (SELECT+L), neither pauses the game

## How it works
There is no ready-made VPK, because it would contain translated game code. The patcher translates **your own** `Z.exe` into native
code on your PC and builds a VPK for your personal use. Do not share that VPK.

1. Double-click `Z-Vita-Patcher.bat` and select your `Z.exe` (GOG version). Windows 10/11, 64-bit; Smart App Control must be off.
2. Install `Z-Vita_1.0.vpk` with VitaShell. `libshacccg.suprx` is required on the Vita.
3. Copy the complete game folder to `ux0:data/Z/`.

Controls: left stick = pointer, Cross/L = left mouse button, Circle/R = right mouse button, right stick = scroll,
Triangle/Square = zoom, SELECT = interface, START = pause menu, START+SELECT = Vita menu.

Third-party components: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Deutsche Projektdokumentation: [HANDOFF.md](HANDOFF.md).
