// Battery Care for TreeFrogUI: level, time left, history, care
#include "ui.h"
#include <dirent.h>
#include <sys/sysinfo.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>

typedef struct { unsigned boot; long up, t; int mv, pct, plug; } Smp;
static Smp *sm; static int ns, page; static char logp[400];
static double rate = -1; static int nrate;      // per cent per hour, and from how many minutes
static char cput[40]; static float temps[4]; static char tname[4][32]; static int ntemp;
static const char *tabs[] = {"Battery", "History", "Details", "Care"};

static void readlog(void) {
	size_t n; char *b = file_read(logp, 4000000, &n), *l = b; ns = 0; if (!b) return;
	if (n > 400000) { char *q = strchr(b + n - 200000, '\n'); if (q) { l = q + 1; file_write(logp, l, n - (l - b)); } }
	int cap = 0; while (l && *l) {
		if (ns == cap) { cap = cap ? cap * 2 : 256; sm = realloc(sm, cap * sizeof *sm); }
		Smp s; if (sscanf(l, "%u,%ld,%ld,%d,%d,%d", &s.boot, &s.up, &s.t, &s.mv, &s.pct, &s.plug) == 6) sm[ns++] = s;
		l = strchr(l, '\n'); if (l) l++;
	}
	free(b);
	// use of the battery: only pairs without a cable, in one go of the console, not over a sleep
	double dp = 0, dt = 0; for (int i = ns - 1; i > 0 && dt < 6 * 3600; i--) { Smp *a = &sm[i - 1], *c = &sm[i]; long d = c->up - a->up; if (a->boot != c->boot || a->plug || c->plug || d < 60 || d > 1500 || c->pct > a->pct + 2) continue; dp += a->mv > c->mv ? a->pct - c->pct : 0; dt += d; }
	nrate = dt / 60; rate = dt >= 1800 && dp >= 2 ? dp * 3600 / dt : -1;
}
static void readtemp(void) {
	ntemp = 0; DIR *d = opendir("/sys/class/thermal"); struct dirent *e; char p[200];
	while (d && (e = readdir(d)) && ntemp < 4) { if (strncmp(e->d_name, "thermal_zone", 12)) continue; snprintf(p, sizeof p, "/sys/class/thermal/%s/temp", e->d_name); char *b = file_read(p, 30, 0); if (b) { float v = atof(b); if (v > 1000 || v < -1000) v /= 1000; if (v > -30 && v < 150) { snprintf(p, sizeof p, "/sys/class/thermal/%s/type", e->d_name); char *n = file_read(p, 30, 0); snprintf(tname[ntemp], 32, "%s", n ? strtok(n, "\n") : e->d_name); free(n); temps[ntemp++] = v; } free(b); } }
	if (d) closedir(d);
}
static uint32_t lcol(void) { return !bat.ok ? C_DIM : bat.plug ? 0x5BD68B : bat.pct <= 10 ? 0xFF5C5C : bat.pct <= 20 ? 0xFFB13D : C_ACC; }
static void row(int y, const char *a, const char *b) { txt(24, y, 17, C_DIM, a, W / 2, 0); txt(W / 2 - 40, y, 17, C_TEXT, b, W / 2 + 16, T_RIGHT); }
static void dur(double h, char *o) { int m = h * 60; if (m >= 60) sprintf(o, "about %d h %d min", m / 60, m % 60 / 10 * 10); else sprintf(o, "about %d min", m < 5 ? 5 : m / 5 * 5); }

static void now_(void) {
	char b[120]; int x = 40, y = 78, w = 210, h = 104; uint32_t c = lcol();
	rframe(x, y, w, h, 16, 4, RGB(C_DIM)); rbox(x + w + 3, y + h / 2 - 18, 9, 36, 4, RGB(C_DIM));
	if (bat.ok) { int k = (w - 20) * bat.pct / 100; if (k < 8) k = 8; rbox(x + 10, y + 10, k, h - 20, 9, RGB(c)); }
	if (bat.ok) sprintf(b, "%d%%", bat.pct); else strcpy(b, "?"); txt(290, y - 2, 60, C_TEXT, b, 320, T_BOLD);
	txt(292, y + 70, 20, c, !bat.ok ? "The battery cannot be read" : bat.plug ? "Charging cable connected" : bat.pct <= 10 ? "Almost empty, charge it now" : bat.pct <= 20 ? "Low, charge it soon" : "Running on battery", 340, 0);
	y = 214; rbox(12, y - 8, W - 24, 138, 14, RGB(C_CARD));
	if (bat.plug) chg_text(&chg, b); else if (rate > 0) { dur(bat.pct / rate, b); } else sprintf(b, "still measuring"); row(y, bat.plug ? "Charging" : "Time left", b);
	if (rate > 0) sprintf(b, "%.0f%% per hour", rate); else strcpy(b, "–"); row(y + 32, "Use of the battery", b);
	if (ntemp) sprintf(b, "%.0f °C  (chip, not battery)", temps[0]); else strcpy(b, "this console has no sensor"); row(y + 64, "Temperature", b);
	row(y + 96, "Volume", ui_volname());
	txt_wrap(24, y + 144, 15, C_DIM, bat.plug ? "While it charges, the level is an estimate. The app Charging shows it big, with the time until it is full." : "The level is worked out from the voltage. It can jump by a few per cent when the console works hard or the light is changed.", W - 48, 3, 0);
}
static void hist(void) {
	int x0 = 54, y0 = 56, w = W - 78, h = H - 158; char b[80]; rbox(12, 44, W - 24, h + 52, 14, RGB(C_CARD));
	for (int p = 0; p <= 100; p += 25) { int y = y0 + h - h * p / 100; box(x0, y, w, 1, RGB(C_CARD2)); sprintf(b, "%d%%", p); txt(12, y - 9, 13, C_DIM, b, 36, T_RIGHT); }
	int i0 = ns; double tot = 0; while (i0 > 0 && tot < 12 * 3600) { i0--; if (i0 + 1 < ns) { long d = sm[i0 + 1].boot == sm[i0].boot ? sm[i0 + 1].up - sm[i0].up : 600; tot += d < 0 || d > 1500 ? 600 : d; } }
	if (ns - i0 < 2) { txt(0, y0 + h / 2 - 14, 18, C_DIM, "Nothing to show yet", W, T_CENTER); }
	double t = 0; int px = 0, py = 0; for (int i = i0; i < ns && ns - i0 >= 2; i++) {
		bool gap = i == i0 || sm[i].boot != sm[i - 1].boot; if (i > i0) { long d = gap ? 600 : sm[i].up - sm[i - 1].up; if (d < 0 || d > 1500) d = 600, gap = true; t += d; }
		int x = x0 + w * t / (tot > 0 ? tot : 1), y = y0 + h - h * sm[i].pct / 100; uint32_t c = sm[i].plug ? 0x5BD68B : C_ACC;
		if (i > i0 && !gap) { int n = x - px; for (int k = 0; k <= n; k++) { int yy = py + (y - py) * k / (n ? n : 1); box(px + k, yy, 1, y0 + h - yy, ARGB(50, c)); box(px + k, yy - 1, 1, 3, RGB(c)); } } else if (gap && i > i0) box(x, y0, 1, h, RGB(C_CARD2)); box(x - 1, y - 1, 3, 3, RGB(c)); px = x; py = y;
	}
	sprintf(b, "%.1f hours of use", tot / 3600); txt(x0, y0 + h + 8, 14, C_DIM, b, w, 0); txt(x0, y0 + h + 8, 14, C_DIM, "now", w, T_RIGHT);
	rbox(24, H - 60, 12, 12, 3, RGB(C_ACC)); txt(42, H - 64, 14, C_DIM, "on battery", 120, 0); rbox(140, H - 60, 12, 12, 3, RGB(0x5BD68B)); txt(158, H - 64, 14, C_DIM, "cable connected", 160, 0); txt(300, H - 64, 14, C_DIM, "Measured while one of these apps is open", W - 320, T_RIGHT);
}
static void det(void) {
	char b[120]; struct sysinfo s; sysinfo(&s); int y = 50, d = 30; rbox(12, 42, W - 24, 11 * d + 14, 14, RGB(C_CARD));
	if (bat.ok) sprintf(b, "%d%%", bat.pct); else strcpy(b, "?"); row(y, "Level", b); y += d;
	sprintf(b, "%.3f V", bat.mv / 1000.0); row(y, "Voltage at the sensor", b); y += d;
	sprintf(b, "%.3f V", uset.full / 1000.0); row(y, "Counts as full from", b); y += d;
	row(y, "Charging cable", bat.plug ? "connected" : "not connected"); y += d;
	if (rate > 0) sprintf(b, "%.1f%% per hour, from %d min", rate, nrate); else sprintf(b, "needs 30 min, has %d", nrate); row(y, "Use of the battery", b); y += d;
	if (ntemp) { int k = 0; for (int i = 0; i < ntemp && i < 2; i++) k += snprintf(b + k, sizeof b - k, "%s%s %.1f °C", i ? ", " : "", tname[i], temps[i]); } else strcpy(b, "no sensor for the chip"); row(y, "Temperature of the chip", b); y += d;
	row(y, "Temperature of the battery", "no sensor"); y += d; row(y, "Health, charge cycles", "not stored by the console"); y += d;
	sprintf(b, "%.2f  %.2f  %.2f", s.loads[0] / 65536., s.loads[1] / 65536., s.loads[2] / 65536.); row(y, "Work of the processor", b); y += d;
	sprintf(b, "%ld of %ld MB", (long)(s.freeram + s.bufferram) * (long)s.mem_unit / 1000000, (long)(s.totalram / 1000 * s.mem_unit / 1000)); row(y, "Free memory", b); y += d;
	sprintf(b, "%ld h %ld min", s.uptime / 3600, s.uptime / 60 % 60); row(y, "Switched on for", b);
}
static const char *tips[] = {
	"Charge at about 20%. Many deep discharges down to 0% wear the battery out fastest.",
	"Pull the cable out when it is full: the app Charging tells you. Do not leave it charging over night or alone.",
	"Use a plain 5 V charger, for example 5 V and 1 A or 2 A, and the DC port. Fast chargers bring nothing here.",
	"Heat is the worst thing for it: no sun, no hot car, no charging under a pillow.",
	"Not used for weeks? Store it about half full and charge it a little every two or three months.",
	"Less light, less volume and the screen off while music plays (SELECT + X) give the most extra time.",
	"Stop using it if the case bulges, smells or gets hot. A swollen battery must be replaced, never pressed or opened."};
static int tip; static void care(void) {
	int y = 48; for (int i = tip; i < 7; i++) { int h = txt_wrap(0, 0, 17, 0, tips[i], W - 92, 4, 0) + 16; if (y + h > H - 32) break; rbox(12, y, W - 24, h, 12, RGB(i == 6 ? 0x4A2020 : C_CARD)); char n[4]; sprintf(n, "%d", i + 1); txt(24, y + 7, 17, C_ACC, n, 20, T_BOLD); txt_wrap(54, y + 7, 17, C_TEXT, tips[i], W - 92, 4, 0); y += h + 6; }
}
static void draw(void) {
	noclip(); clr(RGB(C_BG)); header(tabs, 4, page); if (page == 0) now_(); else if (page == 1) hist(); else if (page == 2) det(); else care();
	hints(page == 3 ? "L1/R1 Page   Up/Down More   Y Menu   B Close" : "L1/R1 Page   X Save power now   Y Menu   B Close"); toast_draw();
}
static void save_power(void) { for (int i = 0; i < 13; i++) ui_brightstep(-1); for (int i = 0; i < 3; i++) ui_brightstep(1); toast("The screen is darker while this app is open"); }
static void menu(void) {
	static Menu m; m.sel = 0; for (;;) {
		m_reset(&m, "Battery Care"); m_add(&m, 1, "Darker screen", 0); m_add(&m, 2, "The battery is full now", "set 100%% here"); m_add(&m, 3, "Back to the normal 100%", 0); m_add(&m, 4, "Clear the history", 0); m_add(&m, 5, "Screen, sound and version…", 0); m_add(&m, 6, "What can be measured?", 0);
		int d = 0, r = m_run(&m, draw, &d); if (r < 0) return; if (d) continue;
		if (r == 1) { save_power(); return; }
		if (r == 2) { if (bat.plug) toast("Pull the cable out and wait 5 minutes first"); else if (bat.mv < 1290) toast("The voltage is too low for a full battery"); else if (ui_confirm("Is the battery really full?", "Do this only right after a full charge, with the cable out for 5 minutes. This voltage then counts as 100% in all apps.", draw)) { int v = bat.mv - 5; uset.full = v < 1300 ? 1300 : v > 1500 ? 1500 : v; ui_saveset(); toast("Saved"); } }
		if (r == 3) { uset.full = 1380; ui_saveset(); toast("Back to normal"); }
		if (r == 4 && ui_confirm("Clear the history?", "The graph starts again from nothing.", draw)) { unlink(logp); ns = 0; rate = -1; nrate = 0; }
		if (r == 5) ui_system(draw);
		if (r == 6) ui_info("What can be measured?", "This console only has a voltage sensor and a cable sensor. It has no battery chip, so nobody can read the real health, the charge cycles or the battery temperature. This app says so instead of inventing numbers.", draw);
	}
}
int main(int c, char **v) {
	setbuf(stdout, 0); char d[300] = "/mnt/sdcard/apps/battery-care", f[400]; if (getenv("TFM_DIR")) snprintf(d, sizeof d, "%s", getenv("TFM_DIR")); snprintf(f, sizeof f, "%s/fonts", d);
	if (!ui_init(d, f)) { ui_close(); return 77; } ui_theme(0); snprintf(logp, sizeof logp, "%s/../battery.csv", d); readlog(); readtemp();
	bool dr = true; int64_t at = 0, rl = now_ms() + 60000; while (!ui_quit) {
		unsigned k = ui_poll(); if (ui_quit) break; int64_t n = now_ms(); if (k) dr = true;
		if (k & (KB(K_L1) | KB(K_LEFT))) page = (page + 3) % 4, tip = 0; if (k & (KB(K_R1) | KB(K_RIGHT))) page = (page + 1) % 4, tip = 0;
		if (page == 3 && k & KB(K_DOWN) && tip < 3) tip++; if (page == 3 && k & KB(K_UP) && tip) tip--;
		if (k & KB(K_X) && page != 3) save_power(); if (k & KB(K_Y)) menu(); if (k & KB(K_B)) break;
		if (n > at) { at = n + 2000; readtemp(); dr = true; } if (n > rl) { rl = n + 60000; readlog(); } if (toast_until + 100 > n) dr = true;
		if (dr) { dr = false; draw(); ui_present(); }
	}
	ui_close(); return 0;
}
