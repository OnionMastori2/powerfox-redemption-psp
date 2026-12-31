# Powerfox Redemption for PSP

The Flash games Powerfox 2, 3 and 4 combined into one PSP game that runs on Powerfox 4's engine: one campaign of 8 fights, with the full Powerfox 4 moveset in all of them. The games' own scripts, animation and graphics run on a small Flash (ActionScript 1/2) player written for the PSP.

This repository contains no game code or assets. The converter makes them from the original SWF files when you build.

## Play
You need a PSP with custom firmware, or PPSSPP. Get the ZIP from [Releases](../../releases) and copy its `PSP` folder to the root of the Memory Stick.

| Button | Action |
|---|---|
| D-pad / nub | move |
| Cross | jump, confirm |
| Square | attack |
| Circle | drill / tool |
| Triangle | magic, continue |
| R / L | get in / out of a vehicle |
| Start | pause (then Select quits to the title) |

Genie wishes: up/down to pick, Cross to choose.

| Fights | From |
|---|---|
| Zorro Horse, Hannibal | Powerfox 2 |
| Monster Toad, Baron Boom, Killer Bonzai | Powerfox 3 |
| Shiva, Ganesha, Hanuman | Powerfox 4 |

## Build
Linux or WSL with [pspdev](https://github.com/pspdev/pspdev), a Java JDK, Python 3, gcc, ffmpeg, curl, unzip and the DejaVu fonts, about 6 GB of free RAM, and these three files. They are recognised by checksum, so the names don't matter:

| Game | Usual file name | MD5 |
|---|---|---|
| Powerfox 2 | `212598_fuchs2.swf` | `ebf017c30063a9579cd5ed8dcbb98e30` |
| Powerfox 3 | `215318_powerfox_newgrounds.swf` | `5f80b882da4415b02e7909ad4184c8ce` |
| Powerfox 4 | `powerfox4.swf` | `7a7fdcee182eee907b35abede980008c` |

    pip install -r tools/requirements.txt
    PSPDEV=/path/to/pspdev ./build.sh /folder/with/the/swfs

The game ends up in `dist/`. The first build downloads the JPEXS decompiler.

An empty file named `debug.on` next to `EBOOT.PBP` makes the game write frame rate and memory figures to `log.txt`.

## Files
* `src/pf.c` - the player: script interpreter, timelines, display list, buttons
* `src/game.inc` - what joins the three games: campaign, old bosses in the new engine, camera, pause, wish menu
* `src/main_psp.c` - PSP graphics, texture cache, sound mixer, input; `src/host.c` - desktop build for testing
* `tools/conv.py` - SWF to `game.dat`, `tex.dat` and `snd.dat`; `avm.py` compiles the scripts, `merge.py` picks the stages and replacements, `art.py` draws the new logo, button icons and Baron Boom, `Render.java` renders the shapes
* `tools/prepare.py` - checks the SWFs and exports what the converter needs; `tools/icons.py` - XMB icon and background

## Differences from the Flash games
Fights fill the screen and the camera follows the fox. Keyboard icons are PSP buttons. Powerfox 3's Berlin boss is now Baron Boom. Website branding and ads are gone.

## License and credits
Powerfox 2, 3 and 4 are by Felix Wiesner (Wiesi) / Mausland. This is an unofficial fan project. The code in this repository is GPL-3.0, see `LICENSE`; that does not cover the games, their graphics, music or sound. The fonts in `tools/fonts` (Poppins, Anton) are under the SIL Open Font License.

Built with [pspdev](https://github.com/pspdev/pspdev) and the [JPEXS](https://github.com/jindrapetrik/jpexs-decompiler) decompiler.
