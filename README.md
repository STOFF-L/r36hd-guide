# TreeFrogUI apps and R36HD guide

Ten free apps for cheap handhelds that run [TreeFrogUI](https://github.com/tzubertowski/TreeFrogUI), and a simple guide for the **R36HD**, an R36S clone.

**Current version: 2.3** (29 December 2026) · [What is new](https://stoff-l.github.io/r36hd-guide/changes.html)

### [Download the apps](https://github.com/STOFF-L/r36hd-guide/raw/main/downloads/R36HD-Apps.zip) · [Install or update](https://stoff-l.github.io/r36hd-guide/apps.html) · [Open the website](https://stoff-l.github.io/r36hd-guide/)

> [!IMPORTANT]
> **This project is made for the R36HD with board `R36S-H.05-V1.2`, and the apps were tested only on it.** They may also work on other devices with TreeFrogUI, such as the **R36SX, SF3000, SF3000 HD, SF3100, SF3500 and GB350**, but nobody has tested that. On another device you use them at your own risk. [Compatibility](https://stoff-l.github.io/r36hd-guide/compatibility.html)

> [!WARNING]
> **Back up your SD card before you install anything.** The installer offers a full backup before it changes the card.

![The folder My Apps in TreeFrogUI](images/my-apps.png)

## The apps

They appear in TreeFrogUI in **Apps > My Apps**.

| App | What it does | Guide |
|---|---|---|
| **Charging** | opens by itself with the charger: level, time until full, green screen when full | [open](https://stoff-l.github.io/r36hd-guide/charging.html) |
| **Movies and Music** | films with subtitles, songs with covers and words, playlists, night volume, sound with the screen off | [open](https://stoff-l.github.io/r36hd-guide/player.html) |
| **PDF Reader** | PDF, EPUB, MOBI, FB2, text, Markdown; bookmarks, search, two columns, full screen | [open](https://stoff-l.github.io/r36hd-guide/reader.html) |
| **Text Editor** | text, code and Markdown with colours for 28 languages | [open](https://stoff-l.github.io/r36hd-guide/editor.html) |
| **File Manager** | copy, move, delete, rename, trash, unpack ZIP | [open](https://stoff-l.github.io/r36hd-guide/files.html) |
| **Calculator** | scientific functions, graphs, equations, statistics, units | [open](https://stoff-l.github.io/r36hd-guide/calculator.html) |
| **Clock** | sets the date and time, world clocks with twelve faces, alarms, timer, stopwatch | [open](https://stoff-l.github.io/r36hd-guide/clock.html) |
| **Calendar** | English, Persian and Arabic (Hijri) dates, birthdays, reminders | [open](https://stoff-l.github.io/r36hd-guide/calendar.html) |
| **Dictionary** | 127,000 English words explained in English, with pronunciation, offline | [open](https://stoff-l.github.io/r36hd-guide/dictionary.html) |
| **Battery Care** | level, time left, history, care tips | [open](https://stoff-l.github.io/r36hd-guide/battery.html) |

| | |
|---|---|
| ![Movies and Music](images/player.png) | ![PDF Reader](images/reader.png) |
| ![Clock](images/clock.png) | ![Calendar](images/calendar.png) |
| ![Dictionary](images/dictionary.png) | ![Text Editor](images/editor.png) |
| ![Charging](images/charging.png) | ![Charging, full](images/charging-full.png) |

## What the apps can do

**Movies and Music**

- plays films with subtitles, and you can change their size, colour and delay
- songs with covers and running words, by artist and album, playlists, favourites, shuffle and repeat
- plays common and rare sound types: MP3, FLAC, OGG, M4A, WAV, and also WavPack, TTA, AIFF and more
- remembers the place in every film, sleep timer, speed, chapters, repeat a part
- the music goes on with the screen off, and there are eight extra-quiet steps for the night

**PDF Reader**

- opens PDF, EPUB, MOBI, AZW3, FB2, comics (CBZ), text and Markdown
- **one button brings you back to where you were**, up to 64 places
- search, bookmarks, contents, small pictures of all pages, links
- follows two columns, cuts empty margins, shows only the text in big letters, full screen
- white, sepia, night and grey pages, scrolls by itself

**Text Editor**

- writes text, code and Markdown, with colours for 28 languages
- shows the finished page of Markdown and HTML
- undo, find and replace, suggested words, list of functions and headings
- brings back unsaved text when the battery went empty

**File Manager**

- copy, move, rename, delete and search on the SD card, without a computer
- trash to bring files back, unpacks ZIP and TAR, can compare every copy
- protects the folders that the console needs

**Calculator**

- scientific functions, fractions, history and memory
- graphs of up to three formulas, zero points and crossings
- equations, statistics, slopes and areas
- unit converter, number systems, constants

**Clock**

- sets the date and the time of the console
- world clocks for 84 cities with summer time, and twelve beautiful clock faces
- alarms, timer and stopwatch

**Calendar**

- English, Persian and Arabic (Hijri) dates side by side
- birthdays, appointments and reminders that repeat in any of the three calendars
- turns dates into the other calendars and counts the days between two dates

**Dictionary**

- 127,000 English words and phrases explained in English, without the internet
- examples, related words, opposites, pronunciation for 32,000 words
- finds words with unknown letters (`c?t`) and corrects spelling

**Charging**

- **opens by itself when you connect the charger**, and never interrupts a game
- shows the level, the time left and when the battery will be full
- the whole screen turns green when it is full

**Battery Care**

- level, time left, use per hour and a graph of the last hours
- tips for a longer battery life

**In all apps:** volume in small steps, light, screen off while the sound goes on, time and battery at the top, and most screens are dark.

## Install

You need a card with TreeFrogUI, a card reader, and a computer with Windows 10 or 11, or Linux.

1. Download [R36HD-Apps.zip](https://github.com/STOFF-L/r36hd-guide/raw/main/downloads/R36HD-Apps.zip) and unpack it.
2. Put the console's SD card into the computer.
3. **Windows:** double-click `INSTALL.bat`. **Linux:** run `bash install.sh` in the unpacked folder.
4. Choose the full backup and the apps, and wait for **READY**.
5. Eject the card. On the console, open **Apps** and press Down until you see **My Apps**.

## Update

You already have an older version? Do not remove anything.

1. Download the new ZIP and unpack it into a new folder.
2. **Windows:** double-click `UPDATE.bat`. **Linux:** run `bash install.sh update`.

The updater shows the version on the card and the new one. Settings, bookmarks, playlists and positions stay. In an app, **Y > Screen, sound and version** shows the version you have (from 2.0 on).

## Date and time

The console has no clock that runs while it is switched off. Installing and updating put the time of your computer on the card. To do only that, use `SET THE CLOCK.bat` or `bash install.sh clock`. [What else helps](https://stoff-l.github.io/r36hd-guide/clock.html#why-the-clock-can-be-wrong)

## Where to put your files

| Your files | Folder on the SD card |
|---|---|
| Films and subtitles | `roms/videos` |
| Songs | `roms/music` |
| PDF, books, text, Markdown | `roms/Ebook` |

**Remove the apps:** `UNDO (remove the apps).bat` or `bash install.sh undo`. TreeFrogUI is then as it was before.

More: [backup choices](https://stoff-l.github.io/r36hd-guide/apps.html#back-up-first) · [what the installer changes](https://stoff-l.github.io/r36hd-guide/apps.html#what-the-installer-changes) · [bring a backup back](https://stoff-l.github.io/r36hd-guide/apps.html#bring-a-backup-back) · [help with problems](https://stoff-l.github.io/r36hd-guide/apps.html#if-something-does-not-work)

## Tested or not

Version 1.0 runs on one real R36HD. What is new since then was tested in an emulator and still needs tests on real consoles. Please open an [issue](https://github.com/STOFF-L/r36hd-guide/issues) and tell what works, also on other devices.

## The R36HD guide

| Topic | Pages |
|---|---|
| **Device and hardware** | [Check your device](https://stoff-l.github.io/r36hd-guide/#check) · [Hardware compared](https://stoff-l.github.io/r36hd-guide/#hardware) |
| **MicroSD and backup** | [Buy a good card](https://stoff-l.github.io/r36hd-guide/#card) · [Back up the original](https://stoff-l.github.io/r36hd-guide/backup.html) · [Card not recognised](https://stoff-l.github.io/r36hd-guide/backup.html#unreadable) |
| **TreeFrogUI** | [Install the menu](https://stoff-l.github.io/r36hd-guide/#ui) · [Project page](https://github.com/tzubertowski/TreeFrogUI) |

| Part | Original R36S | R36HD |
|---|---|---|
| Chip | Rockchip RK3326 | HiChip HC1600 |
| Processor | 4 × ARM Cortex-A35, up to about 1.5 GHz | 1 × MIPS 74Kc, 1188 MHz |
| 3D graphics | Mali-G31 | none |
| Memory | 1 GB (some clones 512 MB) | 128 MB |
| Screen | 640 × 480 | 640 × 480 |

The unit tested here has **no HDMI port**, in spite of its name. Go by the board number. Do not use ArkOS or other systems for the original R36S on this console.

## Licence and credits

- The apps and the installer: [GNU AGPL 3.0](LICENSE). Their source code is in [`source`](source). There is no warranty, and you use everything at your own risk.
- The apps use [MuPDF](https://mupdf.com/) (AGPL 3.0), [FFmpeg](https://ffmpeg.org/) (LGPL 2.1) and the fonts Noto and URW Nimbus (SIL OFL 1.1), Droid Sans Fallback (Apache 2.0) and DejaVu Sans Mono (free licence). The licence texts are in the download.
- The words of the Dictionary come from [Open English WordNet 2025](https://en-word.net/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)), based on Princeton WordNet, and the [CMU Pronouncing Dictionary](https://github.com/cmusphinx/cmudict). They were made smaller for this app. The time zones come from the IANA database.
- [TreeFrogUI](https://github.com/tzubertowski/TreeFrogUI) by Tomasz Zubertowski and contributors. The menu pictures show TreeFrogUI ([CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)). This project is not part of TreeFrogUI.
- [r36hd-tweaks](https://github.com/OverkillLabs3/r36hd-tweaks) for the hardware measurements.
