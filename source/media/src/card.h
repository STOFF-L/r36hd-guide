// When Linux meets a damaged file on the card, it switches the whole card to "read only" until the next start. The menu of TreeFrogUI then cannot
// start anything or shut down any more, because it writes its wishes to the card. This makes the card writable again, like a restart does. It repairs nothing.
#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#define CARD_ "/mnt/sdcard"
static bool card_rw(void) { // true = the card was read only and can be written again
	FILE *f = fopen("/proc/mounts", "r"); char l[1200], dev[300], at[300], ty[40], op[500], d[300] = "", t[40] = ""; bool ro = false; unsigned long fl = 0; if (!f) return false;
	while (fgets(l, sizeof l, f)) if (sscanf(l, "%299s %299s %39s %499s", dev, at, ty, op) == 4 && !strcmp(at, CARD_)) {
		strcpy(d, dev); strcpy(t, ty); ro = false; fl = 0; for (char *s = 0, *o = strtok_r(op, ",", &s); o; o = strtok_r(0, ",", &s)) {
			if (!strcmp(o, "ro")) ro = true; if (!strcmp(o, "sync")) fl |= MS_SYNCHRONOUS; if (!strcmp(o, "dirsync")) fl |= MS_DIRSYNC; if (!strcmp(o, "noatime")) fl |= MS_NOATIME; if (!strcmp(o, "nodiratime")) fl |= MS_NODIRATIME; if (!strcmp(o, "relatime")) fl |= MS_RELATIME; if (!strcmp(o, "nosuid")) fl |= MS_NOSUID; if (!strcmp(o, "nodev")) fl |= MS_NODEV; if (!strcmp(o, "noexec")) fl |= MS_NOEXEC; } }
	fclose(f); return ro && mount(d, CARD_, t, MS_REMOUNT | fl, 0) == 0;
}
