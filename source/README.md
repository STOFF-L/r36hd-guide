# Source code of the apps for TreeFrogUI, version 2.4

| File | App or part |
|---|---|
| `media/src/player.c`, `av.c`, `snd.c` | Movies and Music |
| `media/src/reader.c`, `text.h`, `md.h`, `gbk.h`, `codepages.h` | PDF Reader |
| `media/src/calc.c` | Calculator |
| `media/src/files.c` | File Manager |
| `media/src/editor.c`, `lang.h` | Text Editor |
| `media/src/battery.c` | Battery Care |
| `media/src/charging.c`, `charge.c` | Charging, and the calculation of level and time |
| `media/src/watch.c` | the small helper that sees the charger and opens Charging |
| `media/src/icon.c` | part of that helper: asks the running system program not to draw the big battery picture |
| `media/src/card.h` | makes the card writable again after Linux locked it because of a damaged file |
| `media/src/back.c`, `menu.sh` | after an app closes, TreeFrogUI opens My Apps again |
| `media/src/clock.c`, `zones.h` | Clock |
| `media/src/calendar.c`, `calsys.c` | Calendar |
| `media/src/dict.c` | Dictionary |
| `media/src/alarm.c` | alarms, timer, reminders and keeping the time, for all apps |
| `media/dict/build_dict.py`, `small_words.txt` | make the file `dict.dat` from Open English WordNet and CMUdict |
| `media/src/ui.c`, `ui.h` | screen, buttons, menus, keyboard, volume, status bar and version number (`APPS_VERSION`) for all apps |
| `media/src/hcp.h` | the functions used from the console's own video player, `libffplayer.so` |
| `media/src/stub.c` | stands in for that library when you build and test on a computer |
| `installer/setup.ps1`, `install.sh` | the installers for Windows and Linux. The small start scripts for the console are in the download, in `files/card/apps`. |

## Build

Tested on Windows with Git Bash. You need Python 3 and, in this folder:

| Put it here | What |
|---|---|
| `tools/zig/ziglang/` | [Zig](https://ziglang.org/) 0.17.1, used as the C compiler (or set `ZIG` for the FFmpeg part) |
| `dl/mupdf/` | [MuPDF 1.26.12](https://mupdf.com/releases), the source package with its `thirdparty` folder |
| `dl/ffmpeg/` | [FFmpeg 4.4](https://ffmpeg.org/releases/) source |

Neither library is changed. Then run:

```sh
sh build.sh
```

The programs are written to `media/out`. All apps except the player come out exactly as in the download. The player in the download was linked with the console's own `libffplayer.so` instead of the stand-in, so its file differs slightly. It uses the same functions.

The target is MIPS32r2, little endian, glibc 2.17 or newer.

Licence: GNU AGPL 3.0, see `LICENSE` one folder up.
