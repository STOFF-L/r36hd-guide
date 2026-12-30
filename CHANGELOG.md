# What is new

## Version 2.4 (30 December 2026)

**All apps**

- Mended: after Movies and Music was closed, the menu of TreeFrogUI could not start anything, shut down or reboot any more until the next start. The cause was a damaged file on the SD card. When Linux reads such a file, it locks the whole card ("read only"), and the menu needs to write on the card. Now the card is unlocked again at once. This protects all ten apps, the menu and the games.
- A damaged file of an app is put aside into the folder `apps/damaged`, and the app makes a new one. Nothing is repaired or deleted. If this happens to you, copy your saved games to a computer and get a new card.

**Movies and Music**

- New: **refresh**. Press **L2** on the page Movies, or **Y > Refresh films, songs and pictures**. The player searches the card again and makes all pictures anew.
- New: **delete** a film or a song with **Y > Delete this film** or **Delete this song**. It asks first. The file is gone for good.
- Mended: pictures of films were missing when they could not be stored or read.

**Installer**

- It finds damaged files of the apps and puts them aside.

## Version 2.3 (30 December 2026)

**All apps**

- When you close an app, you are back in the folder **My Apps**, on the app you just used. Before, the menu started at its first page.
- The big battery picture of the console no longer appears over the apps or over the menu of TreeFrogUI. It covered the clock and the battery line. The picture for a connected USB device in the same corner is gone too. The console's files are not changed: this happens only in memory, and only if the console's program is exactly the known one.

**Movies and Music**

- Mended: "Screen off" switched the screen on again at once, because the button was still held down.
- **SELECT** switches the screen off, in films and in music. One press of any button switches it on again.
- "Go to time" and "Favourite" are now in the menu (Y).

**File Manager**

- Mended: B went to the top of the card. It goes one folder up again.

**Installer**

- The helpers are in the new folder `apps/system`. Undo removes them.

## Version 2.2 (29 December 2026)

**New app**

- **Charging** opens by itself when you connect the charger in the menu. It shows the level, the time until the battery is full, and a green screen when it is full. It never interrupts a game.

**All apps**

- A small sign appears when the charger is connected, when the battery is full and when the cable is out.
- While it charges, the per cent number is no longer too high.

**Taken out**

- **USB Connection.** Nobody could show that the cable is harmless for the port. Use a card reader. The updater removes the app from your card.

**Installer**

- Adds one line to TreeFrogUI's start file for the app Charging, and removes it again with undo.

## Version 2.1 (29 December 2026)

**New apps**

- **Clock**: sets the date and the time of the console, twelve clock faces, world clocks for your favourite cities, alarms, timer and stopwatch.
- **Calendar**: English, Persian and Arabic (Hijri) calendar, with birthdays, appointments and reminders.
- **Dictionary**: English words explained in English, 127,000 words with pronunciation, without the internet.

**All apps**

- Alarms, timer and reminders ring in every one of these apps. Music and films stop for them and go on afterwards.
- The time is stored on the card every 5 minutes, so the clock does not fall back to an old date after a shutdown.

**Installer**

- `SET THE CLOCK.bat` puts the time of the computer on the card. Installing and updating do it too.

## Version 2.0 (29 December 2026)

**New apps**

- **Text Editor**: edit text, code and Markdown, with colours for 28 languages and a finished view for Markdown and HTML.
- **Battery Care**: level, time left, a graph and care tips.
- **USB Connection**: copy files by cable with Windows or Linux.

**All apps**

- Volume in small steps with SELECT + Up / Down, and eight extra-quiet night steps.
- Screen off with SELECT + X while the sound goes on, for music and films.
- Thin bar at the top with time and battery. You can switch it off. It hides during films.
- The version is shown in **Y > Screen, sound and version**.

**Movies and Music**

- Fixed: another picture size could show wrong colours until the console was restarted. The player now asks if the picture looks right and goes back by itself.
- Show films, songs and albums as pictures or as a list, and sort them by name or date.

**PDF Reader**

- Full screen with SELECT + A.

**File Manager**

- Opens files in the Text Editor.

**Installer**

- `UPDATE.bat` updates the apps and keeps all settings.
- `install.sh` installs, updates and removes the apps on Linux.
- Shows the version on the card and the new one.

## Version 1.0 (25 December 2026)

- First version: Movies and Music, PDF Reader, Calculator, File Manager.
- Installer for Windows with backup and undo.
