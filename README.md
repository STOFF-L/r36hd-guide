# R36HD guide and apps

A guide and four free apps for **one specific R36S clone: the R36HD with board `R36S-H.05-V1.2`**.

### 👉 [Open the guide](https://STOFF-L.github.io/r36hd-guide/) · [Install the apps](https://STOFF-L.github.io/r36hd-guide/apps.html) · [Download the apps](https://github.com/STOFF-L/r36hd-guide/raw/main/downloads/R36HD-Apps.zip)

> [!WARNING]
> **Back up your SD card before you install anything.** The installer offers a full backup before it changes the card. Say yes.

![The folder My Apps in TreeFrogUI](images/my-apps.png)

## The apps

They run under [TreeFrogUI](https://github.com/tzubertowski/TreeFrogUI) and appear in **Apps > My Apps**.

| App | What it does | Guide |
|---|---|---|
| **Movies and Music** | films with subtitles, songs with covers and words, playlists, rare sound types | [open](https://STOFF-L.github.io/r36hd-guide/player.html) |
| **PDF Reader** | PDF, EPUB, MOBI, FB2, text, Markdown; back to where you were, two columns, bookmarks, search | [open](https://STOFF-L.github.io/r36hd-guide/reader.html) |
| **Calculator** | scientific functions, graphs, equations, statistics, units | [open](https://STOFF-L.github.io/r36hd-guide/calculator.html) |
| **File Manager** | copy, move, delete, rename, trash, unpack ZIP | [open](https://STOFF-L.github.io/r36hd-guide/files.html) |

| | |
|---|---|
| ![Movies and Music](images/player.png) | ![PDF Reader](images/reader.png) |
| ![Calculator](images/calculator.png) | ![File Manager](images/files.png) |

## Install the apps

You need an R36HD with TreeFrogUI, a computer with Windows 10 or 11, and a card reader.

1. Download [R36HD-Apps.zip](https://github.com/STOFF-L/r36hd-guide/raw/main/downloads/R36HD-Apps.zip).
2. Right-click it and choose **Extract All**.
3. Put the console's SD card into the computer.
4. Double-click `INSTALL.bat`.
5. Press Enter for a **full backup**, then Enter again for all four apps.
6. Wait for the green word **READY**, then eject the card in Windows.
7. On the console, open **Apps** and press Down until you see **My Apps**.

| Your files | Folder on the SD card |
|---|---|
| Films and subtitles | `roms\videos` |
| Songs | `roms\music` |
| PDF, books, text, Markdown | `roms\Ebook` |

**Remove the apps:** double-click `UNDO (remove the apps).bat`. TreeFrogUI is then as it was before.

More: [backup choices](https://STOFF-L.github.io/r36hd-guide/apps.html#back-up-first) · [what the installer changes](https://STOFF-L.github.io/r36hd-guide/apps.html#what-the-installer-changes) · [bring a backup back](https://STOFF-L.github.io/r36hd-guide/apps.html#bring-a-backup-back) · [help with problems](https://STOFF-L.github.io/r36hd-guide/apps.html#if-something-does-not-work)

## Tested or not

The installer, backup and undo were tested on copies of a TreeFrogUI card. The apps were tested in an emulator, started from the real TreeFrogUI menu. **They still need tests on real consoles**, above all picture and sound of films. Please open an issue and tell what works.

## The guide

| Topic | Pages |
|---|---|
| **Device and hardware** | [Check your device](https://STOFF-L.github.io/r36hd-guide/#check) · [Hardware compared](https://STOFF-L.github.io/r36hd-guide/#hardware) |
| **MicroSD and backup** | [Buy a good card](https://STOFF-L.github.io/r36hd-guide/#card) · [Back up the original](https://STOFF-L.github.io/r36hd-guide/backup.html) · [Card not recognised](https://STOFF-L.github.io/r36hd-guide/backup.html#unreadable) |
| **TreeFrogUI** | [Install the menu](https://STOFF-L.github.io/r36hd-guide/#ui) · [Project page](https://github.com/tzubertowski/TreeFrogUI) |

| Part | Original R36S | R36HD |
|---|---|---|
| Chip | Rockchip RK3326 | HiChip HC1600 |
| Processor | 4 × ARM Cortex-A35, up to about 1.5 GHz | 1 × MIPS 74Kc, 1188 MHz |
| 3D graphics | Mali-G31 | none |
| Memory | 1 GB (some clones 512 MB) | 128 MB |
| Screen | 640 × 480 | 640 × 480 |

Do not use ArkOS or other systems for the original R36S on this console.

## Licence and credits

- The apps and the installer: [GNU AGPL 3.0](LICENSE). Their source code is in [`source`](source). There is no warranty, and you use everything at your own risk.
- The apps use [MuPDF](https://mupdf.com/) (AGPL 3.0), [FFmpeg](https://ffmpeg.org/) (LGPL 2.1) and the fonts Noto and URW Nimbus (SIL OFL 1.1) and Droid Sans Fallback (Apache 2.0). The licence texts are in the download.
- [TreeFrogUI](https://github.com/tzubertowski/TreeFrogUI) by Tomasz Zubertowski and contributors. The menu pictures show TreeFrogUI ([CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)). This project is not part of TreeFrogUI.
- [r36hd-tweaks](https://github.com/OverkillLabs3/r36hd-tweaks) for the hardware measurements.
