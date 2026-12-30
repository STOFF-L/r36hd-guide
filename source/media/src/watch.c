// charge_watch: a very small program that runs beside TreeFrogUI. It sees when the charger is connected and opens the app Charging.
// It makes the card writable again when a damaged file had locked it (card.h), so the menu always works.
// It also keeps the big battery picture of the console away (icon.c).
// It runs from /tmp and keeps no file of the card open. It never stops a game: it only acts while the menu of TreeFrogUI is shown.
#include "charge.h"
#include "card.h"
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>
#define CARD "/mnt/sdcard"
#define LAUNCH CARD "/cubegm/frogui_launch.txt"
#define APP CARD "/apps/charging/run.sh"
#define SET CARD "/apps/charge.txt"
void icon_check(void);
static int bfd = -1, cfd = -1;
static int adc(int fd) { static const char *t; static bool r; if (!r) { r = true; t = getenv("TFM_BATF"); } if (t) { int a = -1, b = -1; FILE *f = fopen(t, "r"); if (f) { fscanf(f, "%d %d", &a, &b); fclose(f); } return fd == -7 ? a : b; } unsigned char v = 0; if (fd < 0) return -1; lseek(fd, 0, SEEK_SET); return read(fd, &v, 1) == 1 ? v : -1; }
static int node(const char *n, const char *def) { char p[100], b[64]; snprintf(p, sizeof p, "/proc/device-tree/panel/%s", n); int f = open(p, O_RDONLY | O_CLOEXEC), l = 0; if (f >= 0) { l = read(f, b, 63); close(f); } b[l > 0 ? l : 0] = 0; if (strncmp(b, "/dev/", 5)) strcpy(b, def); f = open(b, O_RDWR | O_CLOEXEC); return f >= 0 ? f : open(b, O_RDONLY | O_CLOEXEC); }
// what is on the screen? 1 = the menu, 2 = one of these apps, 0 = something else, for example a game; -1 = the menu, but it is busy
static int shown(void) {
	DIR *d = opendir("/proc"); struct dirent *e; int r = 0; bool busy = false; if (!d) return 0;
	while ((e = readdir(d))) {
		if (!isdigit((unsigned char)e->d_name[0])) continue; char p[300], b[600]; snprintf(p, sizeof p, "/proc/%s/cmdline", e->d_name); int f = open(p, O_RDONLY | O_CLOEXEC); if (f < 0) continue; int l = read(f, b, sizeof b - 1); close(f); if (l <= 0) continue; b[l] = 0; for (int i = 0; i < l - 1; i++) if (!b[i]) b[i] = ' ';
		if (strstr(b, "tfm_watch")) continue; if (strstr(b, CARD "/apps/")) r = 2; else if (strstr(b, "/picoarch") && strstr(b, "frogui_libretro.so") && r != 2) r = 1;
		if (strstr(b, "usb_m") || strstr(b, "mtp-server") || strstr(b, "tfupdate") || strstr(b, "theme_installer") || strstr(b, "shutdown") || strstr(b, "powergpio")) busy = true;
	}
	closedir(d); return busy && r == 1 ? -1 : r;
}
static bool start(void) {
	if (access(APP, R_OK) || !access(LAUNCH, F_OK)) return false; FILE *f = fopen(LAUNCH ".new", "w"); if (!f) return false; bool ok = fputs("standalone\n" APP "\n/auto\n", f) >= 0; ok &= !fclose(f);
	if (ok && shown() == 1 && access(LAUNCH, F_OK) && !rename(LAUNCH ".new", LAUNCH)) return true; unlink(LAUNCH ".new"); return false;
}
static int full(void) { int v = 1380; char l[80]; FILE *f = fopen(CARD "/apps/settings.txt", "r"); if (f) { while (fgets(l, sizeof l, f)) sscanf(l, "battery_full=%d", &v); fclose(f); } return v < 1300 || v > 1500 ? 1380 : v; }
int main(void) {
	int lk = open("/tmp/tfm_watch.lock", O_CREAT | O_RDWR | O_CLOEXEC, 0600); if (lk < 0 || flock(lk, LOCK_EX | LOCK_NB)) return 0; chdir("/"); signal(SIGHUP, SIG_IGN); nice(10);
	if (getenv("TFM_BATF")) bfd = -7, cfd = -5; else { bfd = node("adc-bat-level", "/dev/check_adc1"); cfd = node("adc-bat-charging", "/dev/check_adc5"); if (bfd < 0 || cfd < 0) for (;; sleep(2)) icon_check(), card_rw(); }
	static Chg c; int fv = full(), was = 0, same = 0, seen = 0, want = 0; bool told = false; // want: 1 = connected, 2 = full
	for (;; sleep(want ? 1 : 2)) {
		icon_check(); card_rw();
		int r = adc(bfd), g = adc(cfd); if (r <= 0 || g < 0) continue; int pl = g * 1890 / 241 >= 400; same = pl == was ? same + 1 : 0; was = pl; if (same < 1) continue; // two equal readings
		if (pl != c.plug) fv = full(); int before = c.plug; chg_update(&c, r * 1890 / 241.0, pl, fv, SET);
		if (!pl) { want = seen = 0; told = false; continue; }
		if (!before || !seen) { if (!seen) want = shown() == 2 ? 0 : 1; seen = 1; }
		if (c.phase == CH_FULL && !told) { told = true; want = shown() == 2 ? 0 : 2; }
		if (!want) continue; static int menu; int s = shown(); if (s == 2) { want = 0; continue; } menu = s == 1 ? menu + 1 : 0; if (menu < 3) continue; // the menu is there for 3 seconds
		ChgSet o; chg_loadset(&o, SET); if (!o.autoopen) { want = 0; continue; } if (start()) want = 0, menu = 0;
	}
}
