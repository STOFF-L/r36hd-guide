// Charging for TreeFrogUI: how full, how long still, and a green screen when it is full. charge_watch opens it by itself
#include "alarm.h"
#include <unistd.h>
static ChgSet cs; static bool detail, bright = true, wasplug; static int64_t tlit, tout_; static int light = 1;
#define GREEN 0x5BD68B
static uint32_t col(void) { int p = bat.pct; return p < 20 ? 0xFF7A5C : p < 50 ? 0xFFB13D : GREEN; }
static void bolt(int cx, int cy, float u, uint32_t c) { // two triangles, drawn row by row
	for (int i = 0; i < 20 * u; i++) { float t = i / (20 * u), a, b; if (t < .55f) { a = 3.5f - 9 * t / .55f; b = 4.2f - (t > .42f ? 0 : 3.4f * t / .42f); if (t > .42f) b = 5.5f; } else { a = -2.2f - (t - .55f) * .6f; b = 5.5f - 7.9f * (t - .55f) / .45f; } if (b > a) box(cx + a * u, cy - 10 * u + i, (b - a) * u + 1, 1, RGB(c)); }
}
static void battery(int x, int y, int w, int h, int pct, uint32_t c, bool b) {
	rframe(x, y, w, h, 20, 4, RGB(0x8C99A8)); rbox(x + w + 3, y + h / 2 - 22, 10, 44, 5, RGB(0x8C99A8)); int k = (w - 24) * pct / 100; if (k < 14) k = 14; rbox(x + 12, y + 12, k, h - 24, 11, RGB(c)); if (b) bolt(x + w / 2 - h / 20, y + h / 2, h / 26.f, 0xFFFFFF);
}
static void clock_at(int min, char *o) { time_t t = time(0) + min * 60; struct tm m; localtime_r(&t, &m); strftime(o, 20, "%H:%M", &m); }
static void draw(void) {
	char b[120], q[32]; noclip(); bool full = bat.plug && chg.phase == CH_FULL; clr(RGB(full ? 0x0B5A33 : 0x000000)); int y = 34;
	if (!bat.ok) { txt(0, 200, 24, C_TEXT, "The battery cannot be read", W, T_CENTER | T_BOLD); hints("B Close"); return; }
	if (!bat.plug) {
		battery(200, y + 20, 230, 110, bat.pct, col(), false); bool ended = wasplug; if (ended && chg.lastfull) strcpy(b, "The battery is full"); else sprintf(b, ended ? "Charged to about %d%%" : "%d%%", ended ? chg.lastpct : bat.pct);
		txt(0, 200, 44, C_TEXT, b, W, T_CENTER | T_BOLD); txt(0, 262, 20, C_DIM, ended ? "The cable is out, or charging has ended." : "No charger connected.", W, T_CENTER);
		txt_wrap(60, 300, 17, C_DIM, ended ? "The true level can be a few per cent lower. It shows after some minutes without the cable." : "Plug the charger into the port marked DC. This screen then shows how full the battery is and how long it still takes.", W - 120, 3, 0);
		hints(ended ? "B Close" : "Y Settings   B Close"); toast_draw(); return;
	}
	battery(170, y, 290, 140, full ? 100 : bat.pct, full ? 0xFFFFFF : col(), !full);
	if (full) {
		txt(0, 196, 70, 0xFFFFFF, "FULL", W, T_CENTER | T_BOLD); txt(0, 284, 26, 0xFFFFFF, "Pull the cable out now", W, T_CENTER); txt(0, 326, 17, 0xBFE8CF, "This is good for the battery: it does not like to stay on the charger.", W, T_CENTER);
	} else {
		sprintf(b, "%d%%", bat.pct); txt(0, 184, 72, C_TEXT, b, W, T_CENTER | T_BOLD); chg_text(&chg, b); txt(0, 274, 28, col(), b, W, T_CENTER | T_BOLD);
		if (chg.left > 0 && chg.phase != CH_START) { clock_at(chg.left < 5 ? 5 : chg.left, q); sprintf(b, "at about %s", q); txt(0, 312, 20, C_DIM, b, W, T_CENTER); }
		const char *n = chg.phase == CH_SLOW ? "It charges very slowly. Use a charger with 5 V and 1 A or more, or switch the console off." : chg.phase == CH_START ? "The first minute measures the charger." : chg.phase == CH_TOP ? "The last part is slow. That is normal." : chg.guess ? "The time is a first guess. It gets better while it charges, and after the first full charge." : "The time is measured while it charges.";
		txt_wrap(50, 348, 16, C_DIM, n, W - 100, 2, T_CENTER);
	}
	if (detail) { double m = (chg.now - chg.t0) / 60; sprintf(b, "%.2f V at the sensor   connected for %d h %02d min   since then +%d%%", chg.avg / 1000, (int)m / 60, (int)m % 60, bat.pct > chg.p0 ? (int)(bat.pct - chg.p0) : 0); txt(0, 400, 15, full ? 0xFFFFFF : C_DIM, b, W, T_CENTER); }
	hints("A Details   X Screen off   Y Settings   B Close"); toast_draw();
}
static void menu(void) {
	static Menu m; m.sel = 0; for (;;) {
		m_reset(&m, "Charging"); m_add(&m, 1, "Open by itself when charging", "%s", cs.autoopen ? "On" : "Off"); m_add(&m, 2, "Sound when full", "%s", cs.sound ? "On" : "Off"); m_add(&m, 3, "Darker after 20 seconds", "%s", light ? "On" : "Off"); m_add(&m, 4, "Try the sound", 0); m_add(&m, 5, "Forget what was learned", 0); m_add(&m, 6, "How exact is this?", 0); m_add(&m, 7, "And the light on the console?", 0); m_add(&m, 8, "Screen, sound and version…", 0);
		int d = 0, r = m_run(&m, draw, &d); if (r < 0) return; chg_loadset(&cs, ui_chgfile());
		if (r == 1) cs.autoopen = !cs.autoopen; if (r == 2) cs.sound = !cs.sound; if (r == 3) { light = !light; file_write("data/light.txt", light ? "1" : "0", 1); } if (r <= 2) chg_saveset(&cs, ui_chgfile()); if (d) continue;
		if (r == 4) al_chime(1);
		if (r == 5 && ui_confirm("Forget what was learned?", "The app has learned how fast your charger is and at which voltage the battery is full. It starts with a guess again.", draw)) { cs.ltop = cs.lcc = 0; chg_saveset(&cs, ui_chgfile()); chg_forget(&chg); toast("Done"); }
		if (r == 6) ui_info("How exact is this?", "The console only has a sensor for the voltage and one for the cable. The level and the time are worked out from them, so they are estimates. Expect about 5 to 10 per cent, and about half an hour. The app learns with each full charge.\n\n“Full” comes a little late rather than too early. Playing or a bright screen makes charging slower.", draw);
		if (r == 7) ui_info("And the light on the console?", "The system of this console has no switch for that light, so an app cannot change its colour. Instead the whole screen turns green when the battery is full.", draw);
		if (r == 8) ui_system(draw);
	}
}
static void lit(void) { tlit = now_ms(); if (!bright) { bright = true; ui_dim(false); } }
int main(int c, char **v) {
	setbuf(stdout, 0); char d[300] = "/mnt/sdcard/apps/charging", f[400]; if (getenv("TFM_DIR")) snprintf(d, sizeof d, "%s", getenv("TFM_DIR")); snprintf(f, sizeof f, "%s/fonts", d); bool byself = c > 1 && !strcmp(v[1], "/auto");
	if (!ui_init(d, f)) { ui_close(); return 77; } ui_theme(0); ui_nocard = true; ui_full(true); al_awake = true; chg_loadset(&cs, ui_chgfile()); char *l = file_read("data/light.txt", 4, 0); if (l) light = *l != '0'; free(l);
	wasplug = bat.plug; bool dr = true, full = chg.phase == CH_FULL && bat.plug; int64_t at = 0; tlit = now_ms(); if (byself && full && cs.sound) tout_ = -1;
	while (!ui_quit) {
		bool off = ui_isoff; unsigned k = ui_poll(); if (ui_quit) break; int64_t n = now_ms();
		if (k || (off && !ui_isoff)) { dr = true; if (off && !ui_isoff) bright = true; if (k && !bright) { lit(); k &= KB(K_B); } else lit(); } // the first button only brings the light back
		if (k & KB(K_B)) break; if (k & KB(K_A)) detail = !detail; if (k & KB(K_X)) { ui_dim(false); bright = true; ui_screen(false); continue; } if (k & KB(K_Y)) { menu(); lit(); }
		if (n > at) {
			at = n + 5000; dr = true; if (bat.plug) { if (!wasplug || tout_ > 0) printf("cable in, %d mV\n", bat.mv); wasplug = true; if (tout_ > 0) tout_ = 0; } else if (wasplug && !tout_) { printf("cable out, %d%%\n", chg.lastpct); tout_ = n + 12000; if (ui_isoff) ui_screen(true); lit(); }
			bool nf = bat.plug && chg.phase == CH_FULL; if ((nf && !full) || tout_ == -1) { tout_ = 0; printf("FULL\n"); if (ui_isoff) ui_screen(true); lit(); tlit = n + 100000; draw(); ui_present(); if (cs.sound) al_chime(1); } full = nf;
		}
		if (tout_ > 0 && n > tout_ && byself) break;
		if (light && bat.plug && bright && !ui_isoff && n - tlit > 20000) { bright = false; ui_dim(true); }
		if (toast_until + 100 > n) dr = true; if (dr && !ui_isoff) { dr = false; draw(); ui_present(); } if (!bright || ui_isoff) usleep(40000);
	}
	ui_close(); return 0;
}
