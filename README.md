# Mouse camera with aiming and acceleration for Ocarina of Time (Switch 2) on Fritchii / Lichii

**[Ember controls guide](https://yehsukasthelomassus.github.io/ember/)** · Use this helper for aiming and sensitivity. For configurable layouts and prompts, see the [Lichii controls fork](https://github.com/YehsukasThelomassus/oot-lichii-keyboard-mouse). Start with one input method. Back up your settings before changing profiles. [Ember](https://github.com/YehsukasThelomassus/Ember-Emu) tracks the Windows emulator separately.

A mouse helper, a camera patch and a key-hint builder that make the game play like a PC game. It builds on the *Native camera* of [exgde/oot-lichii-keyboard-mouse](https://github.com/exgde/oot-lichii-keyboard-mouse) (MIT) and fixes these problems with it:

| Problem | Fix here |
|---|---|
| The camera patch overlaps Fritchii's own patches: Fritchii then skips its "High refresh fixes", and both write to the same memory (water ripples) | The patch sits in two free gaps and uses free memory |
| Bow, slingshot and hookshot cannot be aimed with the mouse | While the right mouse button is held, the helper turns mouse movement into the right stick |
| No acceleration | Optional: slow hand = precise, fast hand = turns further |
| Speed changes need a restart | A key or mouse button changes it while you play, with an on-screen message |

**Game version:** main build `E0F3CCFAF50065AE…` (2.0.0). Checked against the Fritchii 6.5 source. No game files are included, and you need your own copy of the game.

## Install

1. Close the emulator. Copy `MouseCamera-Native` (from the release, or `camera-patch/`) to `<user folder>/load/0400486024DEC000/`.
2. Run `.\Set-Config.ps1 -UserFolder "<user folder>" -Buttons`. It backs up `qt-config.ini`, gives the game the real mouse and points Player 1's right stick at the helper. `-Buttons` also hands A, X, Y and + to the helper, which Esc and "Space continues a conversation" need; leave it out to keep your own buttons.
3. Bind "use item" (ZR) to the **right mouse button** in the emulator, so holding it aims.
4. Start `ZeldaMouse.exe --resident`, then the game. **New mods start switched off in Fritchii:** right-click the game, *Properties → Add-Ons*, tick `MouseCamera-Native`.
5. Click the picture. The pointer hides at the first input of an XInput controller (or an analog keyboard in gamepad mode). With a plain keyboard, press **Ctrl+F9** once.

`ZeldaMouse.exe "<path>\fritchii.exe"` starts the emulator and the helper together.

## While playing

Remap the two DPI buttons behind the wheel to **F13** and **F14** in your mouse software (for other keys, put decimal virtual-key codes under `[keys]` as `speed=` and `acceleration=` in `ZeldaMouse.ini`).

- **F13:** tap for one of 14 camera speeds up, hold to run up.
- **F14:** tap for acceleration on or off (off is exactly 1:1), hold to run the speed down.
- **P:** frames per second on or off. Needs an administrator or a member of *Performance Log Users*. Frames added by the graphics driver are not counted.
- **K:** a panel with every key.
- **Space and left click** also continue conversations. While playing, in menus and for ocarina notes they stay X and Y.
- **Esc:** opens the menu while playing and goes back in menus. Held, it is always the menu button.
- **Esc to quit:** twice in Fritchii's game list or before you first control Link closes Fritchii. After playing, the title screen cannot be told from a conversation or cutscene, so there it takes four presses (the third says so), and Fritchii asks before it closes.
- Every change shows a short message near the top of the picture. It also tells you when the mouse camera is ready, and when an analog keyboard is still in its typing profile.
- Alt+Tab gives the normal mouse back. Windows' own mouse settings are never saved over and come back when the game loses focus.

Settings are kept in `ZeldaMouse.ini`; what the helper sees goes to `ZeldaMouse-log.txt`.

## A layout that works well on PC

| Key | Button | Action |
|---|---|---|
| Shift **and** F | A | dash, roll / talk, confirm |
| Space | X | jump |
| Left / right click | Y / ZR | attack / use item, aim |
| Back side button (hold) | ZL | target, shield |
| Forward side button | B | put away, back |
| Q / E | L / R | quick select |
| 1 2 3 4 | D-pad up, left, right, down | accessory, ocarina, Navi, boots |
| Tab / C | + / − | menu / map |
| Middle click / H | right / left stick click | reset camera / hide |

A on two keys needs a keyboard or tool that can send one controller button from two keys.

## Key hints

`key-hints/keyhints.py` redraws the in-game button icons for the keys in its `KEYS` table, from your own `.nup`:
`pip install -r key-hints/requirements.txt`, then `python key-hints/keyhints.py`. The "Basic Controls" picture is drawn for the layout above (German key labels); change it in `tools/make_ctrl_kbm.py`. Tick `ButtonPrompts-KeyboardMouse` in Add-Ons afterwards.

## Fritchii puts settings back

Fritchii 6.5 keeps a second copy of some settings (console mode, VSync, GPU accuracy, anti-aliasing, window filter and others) in `config/frizti.ini` and restores them from there at every start. If you edit `qt-config.ini` by hand, change the matching `global.` line there too, or use Fritchii's own settings window, which updates both.

## What has been tested

- Patch: run in an ARM64 emulator (`camera-patch/sim.py`): 1:1 at every speed, all registers kept.
- Helper: unit test, and a live test against a dummy window (`helper/build.bat test`).
- In the real game: the patch loads together with all of Fritchii's built-in patches, and the helper captures the mouse. The feel of aiming (`aim()` in `ZeldaMouse.c`) has had little play time, so reports are welcome.

## Build

`helper/build.bat` (Visual Studio C++ Build Tools). Patch: `pip install ziglang unicorn`, then `python build.py` and `python sim.py` in `camera-patch`.

## Credits

[exgde](https://github.com/exgde) and contributors for the original camera patch, pointer capture and icon tools. MIT, see `LICENSE` and `LICENSE.upstream`.
