// Clock for TreeFrogUI: clock faces, world clocks, alarms, timer, stopwatch, setting the time
#include "alarm.h"
void alarm_tick(void);
#include "zones.h"
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *tabs[] = {"Clock", "World", "Alarm", "Timer", "Stopwatch"}; static int page;
static char cfg[400]; static struct { int face, h12, home, off, seen, big; } S = {0, 0, -1, 99999, 0, 0};
static struct { int city, face; } fav[24]; static int nfav, fsel;
static const char *wd[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"}, *wds[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

// ---------------------------------------------------------------- drawing with smooth edges
static void bl(int x, int y, uint32_t c, float a) {
	if (x < 0 || y < 0 || x >= W || y >= H || a <= 0) return; int k = a >= 1 ? 256 : (int)(a * 256); uint32_t *d = cv + y * W + x, p = *d;
	*d = 0xFF000000 | ((((c & 0xFF00FF) * k + (p & 0xFF00FF) * (256 - k)) >> 8) & 0xFF00FF) | ((((c & 0xFF00) * k + (p & 0xFF00) * (256 - k)) >> 8) & 0xFF00);
}
static void seg(float x0, float y0, float x1, float y1, float w0, float w1, uint32_t c, float al_) { // a line with round ends; half width w0 to w1
	float m = fmaxf(w0, w1) + 1, dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy; if (l2 < .01f) l2 = .01f;
	for (int y = floorf(fminf(y0, y1) - m); y <= ceilf(fmaxf(y0, y1) + m); y++) {
		float ta = 0, tb = 1; if (fabsf(dy) > .5f) { ta = (y - m - y0) / dy; tb = (y + m - y0) / dy; if (ta > tb) { float q = ta; ta = tb; tb = q; } ta = ta < 0 ? 0 : ta > 1 ? 1 : ta; tb = tb < 0 ? 0 : tb > 1 ? 1 : tb; } float xa = x0 + ta * dx, xb = x0 + tb * dx; // only the part of the row near the line
		for (int x = floorf(fminf(xa, xb) - m), xe = ceilf(fmaxf(xa, xb) + m); x <= xe; x++) {
		float t = ((x - x0) * dx + (y - y0) * dy) / l2; t = t < 0 ? 0 : t > 1 ? 1 : t; float ex = x - x0 - t * dx, ey = y - y0 - t * dy; float a = w0 + (w1 - w0) * t + .5f - sqrtf(ex * ex + ey * ey); if (a > 0) bl(x, y, c, (a > 1 ? 1 : a) * al_);
	} }
}
static void disc(float cx, float cy, float r, uint32_t c, float a) { seg(cx, cy, cx, cy, r, r, c, a); }
static void circ(float cx, float cy, float r, float w, uint32_t c, float from, float to) { // a ring; angles in turns, 0 = top
	for (int y = cy - r - w - 1; y <= cy + r + w + 1; y++) for (int x = cx - r - w - 1; x <= cx + r + w + 1; x++) {
		float dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy), a = w + .5f - fabsf(d - r); if (a <= 0) continue;
		if (to - from < 1) { float t = atan2f(dx, -dy) / (2 * M_PI); if (t < 0) t += 1; if (t < from || t > to) continue; } bl(x, y, c, a > 1 ? 1 : a);
	}
}
// ---------------------------------------------------------------- clock faces
enum { M_BAR, M_DOT, M_TRACK, M_NONE4 }; enum { N_NONE, N_ALL, N_FOUR, N_ROMAN, N_ROMAN4 }; enum { H_BATON, H_SWORD, H_LEAF, H_OPEN, H_RAIL };
typedef struct { const char *name; uint32_t in, out, rim, tick, num, hour, min, sec; int marks, nums, hands; } Face;
static const Face faces[] = {
	{"Midnight", 0x1B2A41, 0x0B1220, 0x3E5C86, 0xDCE6F5, 0xDCE6F5, 0xFFFFFF, 0xFFFFFF, 0xFF8A3D, M_BAR, N_NONE, H_BATON},
	{"Emerald", 0x0F4F3F, 0x05211B, 0xD9B25F, 0xE9CF8B, 0xE9CF8B, 0xF4E2B0, 0xF4E2B0, 0x57E3B0, M_BAR, N_FOUR, H_LEAF},
	{"Pilot", 0x1C1C1C, 0x080808, 0x5A5A5A, 0xF2F2E0, 0xF2F2E0, 0xE9F7C8, 0xE9F7C8, 0xF5C542, M_TRACK, N_ALL, H_SWORD},
	{"Royal", 0x3B1F6B, 0x160A33, 0xE0B85A, 0xE8CB86, 0xE8CB86, 0xF6E3B4, 0xF6E3B4, 0xFF7AB8, M_TRACK, N_ROMAN, H_LEAF},
	{"Neon", 0x0A0A14, 0x05050B, 0x00E5FF, 0xFF2FB9, 0x00E5FF, 0x00E5FF, 0x00E5FF, 0xFF2FB9, M_DOT, N_FOUR, H_OPEN},
	{"Sunset", 0xE0603A, 0x4A1440, 0xFFC27A, 0xFFE3BE, 0xFFE3BE, 0xFFF6E8, 0xFFF6E8, 0xFFD23D, M_DOT, N_NONE, H_BATON},
	{"Ocean", 0x1487A8, 0x06283F, 0x7FD8EE, 0xDFF8FF, 0xDFF8FF, 0xFFFFFF, 0xFFFFFF, 0xFF6B5E, M_DOT, N_FOUR, H_SWORD},
	{"Rose", 0x6B2B45, 0x260C19, 0xF0A9B8, 0xFFD9E0, 0xFFD9E0, 0xFFE9ED, 0xFFE9ED, 0xF5C542, M_BAR, N_ROMAN4, H_LEAF},
	{"Classic", 0xFBF6E9, 0xE3D9BF, 0xB08D4C, 0x2B2A28, 0x2B2A28, 0x1F3F8A, 0x1F3F8A, 0xB3261E, M_TRACK, N_ROMAN, H_LEAF},
	{"Station", 0xFFFFFF, 0xE9EDF1, 0x8C97A3, 0x111111, 0x111111, 0x111111, 0x111111, 0xE2231A, M_TRACK, N_NONE, H_RAIL},
	{"Forest", 0x3F5A34, 0x141F10, 0xA8763E, 0xE8E2C8, 0xE8E2C8, 0xF3EFD9, 0xF3EFD9, 0xF08A3C, M_BAR, N_ALL, H_SWORD},
	{"Simple", 0x15181D, 0x15181D, 0x2A303A, 0x6B7688, 0x6B7688, 0xE8EDF3, 0xE8EDF3, 0x2DD4A7, M_NONE4, N_NONE, H_BATON}};
#define NF_ ((int)(sizeof faces / sizeof *faces))
static const char *rom[] = {"XII", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI"};
static void hand(float cx, float cy, float turn, float len, float w, int kind, uint32_t c, uint32_t in, bool hour) {
	float s = sinf(turn * 2 * M_PI), k = -cosf(turn * 2 * M_PI), x = cx + s * len, y = cy + k * len; seg(cx + 1.5f, cy + 2.5f, x + 1.5f, y + 2.5f, w, w * .7f, 0, .28f);
	if (kind == H_BATON) seg(cx - s * len * .12f, cy - k * len * .12f, x, y, w, w, c, 1);
	else if (kind == H_RAIL) seg(cx - s * len * .22f, cy - k * len * .22f, x, y, w * 1.25f, w * .95f, c, 1);
	else if (kind == H_LEAF) { float m = .42f; seg(cx, cy, cx + s * len * m, cy + k * len * m, w * .55f, w * 1.25f, c, 1); seg(cx + s * len * m, cy + k * len * m, x, y, w * 1.25f, .4f, c, 1); }
	else if (kind == H_SWORD) { float m = .72f; seg(cx, cy, cx + s * len * .2f, cy + k * len * .2f, w * .5f, w * .5f, c, 1); seg(cx + s * len * .24f, cy + k * len * .24f, cx + s * len * m, cy + k * len * m, w, w * 1.35f, c, 1); seg(cx + s * len * m, cy + k * len * m, x, y, w * 1.35f, .4f, c, 1); if (w > 2.6f) seg(cx + s * len * .3f, cy + k * len * .3f, cx + s * len * m, cy + k * len * m, w * .3f, w * .55f, in, .55f); }
	else { seg(cx, cy, x, y, w * 1.9f, w * 1.9f, c, .16f); seg(cx, cy, x, y, w * 1.1f, w * 1.1f, c, 1); if (w > 1.8f) seg(cx + s * len * .2f, cy + k * len * .2f, x, y, w * .42f, w * .42f, in, .9f); }
}
static void dial(const Face *f, int cx, int cy, int r) {
	float R = r, u = R / 100;
	disc(cx, cy + 2 * u, R + 1, 0, .35f);
	for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) { float d = sqrtf(x * x + y * y), a = R + .5f - d; if (a <= 0) continue; float q = d / R; q = q * q; uint32_t c = 0; for (int s = 0; s < 24; s += 8) { int A = f->in >> s & 255, B = f->out >> s & 255; c |= (uint32_t)(A + (B - A) * q) << s; } bl(cx + x, cy + y, c, a > 1 ? 1 : a); }
	if (f->hands == H_OPEN) circ(cx, cy, R - 3 * u, 3.4f * u, f->rim, 0, .999f), circ(cx, cy, R - 3 * u, 1.2f * u, 0xFFFFFF, 0, 1); else circ(cx, cy, R - 1.6f * u, 1.7f * u, f->rim, 0, 1);
	bool small = r < 60; for (int i = 0; i < 60; i++) {
		bool h5 = i % 5 == 0, q = i % 15 == 0; if (!h5 && (small || f->marks != M_TRACK)) continue; float s = sinf(i * M_PI / 30), k = -cosf(i * M_PI / 30), o = R * .92f;
		if (f->marks == M_DOT) { disc(cx + s * R * .87f, cy + k * R * .87f, (q ? 3.4f : 2.2f) * u + .3f, f->tick, 1); continue; }
		if (f->marks == M_NONE4 && !q) { disc(cx + s * R * .87f, cy + k * R * .87f, 1.1f * u + .3f, f->tick, .8f); continue; }
		float L = f->marks == M_TRACK ? (h5 ? .09f : .045f) : q ? .15f : .1f, w = h5 ? (f->hands == H_RAIL ? 2.6f : q ? 1.9f : 1.3f) * u : .55f * u; if (f->hands == H_RAIL && h5) L = .19f; seg(cx + s * o, cy + k * o, cx + s * (o - R * L), cy + k * (o - R * L), w, w, f->tick, h5 ? 1 : .8f);
	}
	int sz = small ? 0 : (int)((f->nums == N_ALL ? 17 : 15) * u); if (sz >= 9 && f->nums) for (int i = 0; i < 12; i++) {
		if ((f->nums == N_FOUR || f->nums == N_ROMAN4) && i % 3) continue; char b[8]; if (f->nums >= N_ROMAN) strcpy(b, rom[i]); else sprintf(b, "%d", i ? i : 12); int z = f->nums == N_ROMAN ? sz * 4 / 5 : sz; float q = f->marks == M_TRACK ? .68f : f->marks == M_DOT ? .68f : .66f; float x = cx + sinf(i * M_PI / 6) * R * q, y = cy - cosf(i * M_PI / 6) * R * q; int w = txtw(z, b, T_BOLD); txt(x - w / 2, y - z * .68f, z, f->num, b, 0, T_BOLD);
	}
}
static struct { int f, r; uint32_t bg, *p; unsigned used; } dc[16]; static unsigned dcu; // finished dials, so that only the hands are drawn again
static void face(const Face *f, int cx, int cy, int r, const struct tm *t, bool secs) {
	float R = r, u = R / 100; bool small = r < 60; int n = 2 * r + 9, X = cx - r - 4, Y = cy - r - 4; if (X < 0 || Y < 0 || X + n > W || Y + n > H) dial(f, cx, cy, r);
	else { uint32_t bg = cv[Y * W + X]; int id = f - faces, k = 0, o = 0; for (; k < 16; k++) { if (dc[k].p && dc[k].f == id && dc[k].r == r && dc[k].bg == bg) break; if (dc[k].used < dc[o].used) o = k; } if (k == 16) { dial(f, cx, cy, r); k = o; free(dc[k].p); dc[k].p = malloc(n * n * 4); dc[k].f = id; dc[k].r = r; dc[k].bg = bg; if (dc[k].p) for (int y = 0; y < n; y++) memcpy(dc[k].p + y * n, cv + (Y + y) * W + X, n * 4); } else for (int y = 0; y < n; y++) memcpy(cv + (Y + y) * W + X, dc[k].p + y * n, n * 4); dc[k].used = ++dcu; }
	float se = t->tm_sec / 60.f, mi = (t->tm_min + (secs ? se : 0)) / 60.f, ho = (t->tm_hour % 12 + t->tm_min / 60.f) / 12.f, w = small ? 4.4f * u : 3.3f * u;
	hand(cx, cy, ho, R * .5f, w * 1.15f, f->hands, f->hour, f->out, true); hand(cx, cy, mi, R * .76f, w * .85f, f->hands, f->min, f->out, false);
	if (secs) { float s = sinf(se * 2 * M_PI), k = -cosf(se * 2 * M_PI); seg(cx - s * R * .2f, cy - k * R * .2f, cx + s * R * (f->hands == H_RAIL ? .62f : .84f), cy + k * R * (f->hands == H_RAIL ? .62f : .84f), 1.1f * u, .7f * u, f->sec, 1); if (f->hands == H_RAIL) disc(cx + s * R * .62f, cy + k * R * .62f, 6 * u, f->sec, 1); }
	disc(cx, cy, 5 * u, secs ? f->sec : f->hour, 1); disc(cx, cy, 2 * u, f->out, 1);
}
// ---------------------------------------------------------------- time in the world. The console counts the time of the user's own city.
static void tz(const char *z) { if (z) setenv("TZ", z, 1); else unsetenv("TZ"); tzset(); }
static time_t utc(void) { time_t t = time(0); struct tm m; localtime_r(&t, &m); if (S.home < 0) return t; m.tm_isdst = -1; tz(zones[S.home].tz); t = mktime(&m); tz(0); return t; }
static int zone_at(int z, time_t u, struct tm *m) { tz(zones[z].tz); localtime_r(&u, m); int o = m->tm_gmtoff; bool d = m->tm_isdst > 0; tz(0); m->tm_isdst = d; return o; }
static void offs(int s, char *o) { int a = abs(s) / 60; if (!s) strcpy(o, "same time"); else if (a % 60) sprintf(o, "%c%d:%02d h", s < 0 ? '-' : '+', a / 60, a % 60); else sprintf(o, "%c%d h", s < 0 ? '-' : '+', a / 60); }
static void hm(const struct tm *m, char *o) { if (S.h12) sprintf(o, "%d:%02d", m->tm_hour % 12 ? m->tm_hour % 12 : 12, m->tm_min); else sprintf(o, "%02d:%02d", m->tm_hour, m->tm_min); }
static void save(void) {
	char b[900]; int n = sprintf(b, "seen_help=%d\nface=%d\nh12=%d\nbig=%d\noffset=%d\nhome=%s\n", S.seen, S.face, S.h12, S.big, S.off, S.home >= 0 ? zones[S.home].city : "");
	for (int i = 0; i < nfav; i++) n += sprintf(b + n, "city=%d,%s\n", fav[i].face, zones[fav[i].city].city); file_write(cfg, b, n);
}
static int zfind(const char *n) { for (int i = 0; i < NZ; i++) if (!strcmp(zones[i].city, n)) return i; return -1; }
static void load(void) {
	char *b = file_read(cfg, 4000, 0), *l = b; while (l && *l) { char *e = strchr(l, '\n'); if (e) *e = 0; int v; if (sscanf(l, "seen_help=%d", &v) == 1) S.seen = v; if (sscanf(l, "face=%d", &v) == 1 && v >= 0 && v < NF_) S.face = v; if (sscanf(l, "h12=%d", &v) == 1) S.h12 = v; if (sscanf(l, "big=%d", &v) == 1) S.big = v; if (sscanf(l, "offset=%d", &v) == 1) S.off = v; if (!strncmp(l, "home=", 5)) S.home = zfind(l + 5);
		if (!strncmp(l, "city=", 5) && nfav < 24) { char *c = strchr(l, ','); int z = c ? zfind(c + 1) : -1; v = atoi(l + 5); if (z >= 0) { fav[nfav].city = z; fav[nfav++].face = v >= 0 && v < NF_ ? v : 0; } } l = e ? e + 1 : 0; } free(b);
	if (!nfav) { static const char *d[] = {"New York", "London", "Paris", "Dubai", "Tokyo", "Sydney"}; static const int f[] = {0, 8, 7, 1, 5, 6}; for (int i = 0; i < 6; i++) { fav[i].city = zfind(d[i]); fav[i].face = f[i]; } nfav = 6; }
}
// ---------------------------------------------------------------- stopwatch: goes on while other apps are used, until the console is switched off
static int64_t swrun, swacc, lap[60]; static int nlap, ltop;
static void swsave(void) { char b[1600]; int n = sprintf(b, "%lld %lld %d", (long long)swrun, (long long)swacc, nlap); for (int i = 0; i < nlap; i++) n += sprintf(b + n, " %lld", (long long)lap[i]); if (swrun || swacc) file_write("/tmp/tfm_watch", b, n); else unlink("/tmp/tfm_watch"); }
static void swload(void) { char *b = file_read("/tmp/tfm_watch", 1600, 0), *p = b; if (!b) return; swrun = strtoll(p, &p, 10); swacc = strtoll(p, &p, 10); nlap = strtol(p, &p, 10); if (nlap < 0 || nlap > 60) nlap = 0; for (int i = 0; i < nlap; i++) lap[i] = strtoll(p, &p, 10); free(b); }
static int64_t swnow(void) { return swacc + (swrun ? now_ms() - swrun : 0); }
static void cs(int64_t ms, char *o) { int c = ms / 10; if (ms >= 3600000) sprintf(o, "%d:%02d:%02d.%02d", c / 360000, c / 6000 % 60, c / 100 % 60, c % 100); else sprintf(o, "%02d:%02d.%02d", c / 6000, c / 100 % 60, c % 100); }
// ---------------------------------------------------------------- pages
static int64_t tleft, ttotal = 300000; static int preset = 2; static const int pre[] = {1, 3, 5, 10, 15, 20, 30, 45, 60, 90}; static int asel, atop;
static void daystr(const Alarm *a, char *o) { if (!a->days) { time_t x = al_next(a, time(0)); struct tm m; localtime_r(&x, &m); strcpy(o, m.tm_mday == ({ time_t t = time(0); struct tm q; localtime_r(&t, &q); q.tm_mday; }) ? "once, today" : "once, tomorrow"); return; } if (a->days == 127) { strcpy(o, "every day"); return; } if (a->days == 62) { strcpy(o, "Monday to Friday"); return; } if (a->days == 65) { strcpy(o, "Saturday and Sunday"); return; } o[0] = 0; for (int i = 1; i < 8; i++) if (a->days >> (i % 7) & 1) { if (o[0]) strcat(o, " "); strcat(o, wds[i % 7]); } }
static bool nextal(char *o) { time_t t = time(0), b = 0; Alarm *w = 0; for (int i = 0; i < nal; i++) if (al[i].on) { time_t x = al_next(al + i, t); if (x && (!b || x < b)) b = x, w = al + i; } if (!w) return false; int m = (b - t + 59) / 60; struct tm q; localtime_r(&b, &q); if (m < 1440) sprintf(o, "%02d:%02d, in %d h %d min", w->h, w->m, m / 60, m % 60); else sprintf(o, "%s %02d:%02d", wds[q.tm_wday], w->h, w->m); return true; }
static void p_clock(const struct tm *m) {
	char b[80]; int cy = 46 + (H - 46 - 32) / 2, r = (H - 46 - 32) / 2 - 10; face(&faces[S.face], r + 18, cy, r, m, true); int x = 2 * r + 40, w = W - x - 14, y = 54;
	hm(m, b); txt(x, y, 58, C_TEXT, b, w, T_BOLD); int q = txtw(58, b, T_BOLD); sprintf(b, ":%02d%s", m->tm_sec, S.h12 ? m->tm_hour < 12 ? " am" : " pm" : ""); txt(x + q + 4, y + 34, 22, C_ACC, b, w - q, 0); y += 84;
	txt(x, y, 22, C_ACC, wd[m->tm_wday], w, T_BOLD); y += 30; int dn = today(), Y, M, D; sprintf(b, "%d %s %d", m->tm_mday, cal_mon[0][m->tm_mon], m->tm_year + 1900); txt(x, y, 19, C_TEXT, b, w, 0); y += 27;
	for (int c = 1; c < 3; c++) { cal_of(c, dn, &Y, &M, &D); sprintf(b, "%d %s %d", D, cal_mon[c][M - 1], Y); txt(x, y, 15, C_DIM, b, w, 0); y += 21; } sprintf(b, "Week %d", iso_week(dn)); txt(x, y, 15, C_DIM, b, w, 0); y += 30;
	rbox(x - 8, y, w + 14, 96, 12, RGB(C_CARD)); txt(x + 4, y + 6, 14, C_DIM, "Next alarm", w, 0); if (!nextal(b)) strcpy(b, "none"); txt(x + 4, y + 23, 16, C_TEXT, b, w - 10, 0);
	if (tm_end()) { char e[24]; fmt_time(tm_end() - now_ms() + 999, e); txt(x + 4, y + 50, 14, C_DIM, "Timer", w, 0); txt(x + 4, y + 67, 16, C_TEXT, e, w, 0); }
	else { txt(x + 4, y + 50, 14, C_DIM, "Time was set", w, 0); time_t t = time(0); int d = (t - clock_lastset) / 86400; if (!clock_lastset) strcpy(b, "never: press X"); else if (!clock_sameboot) strcpy(b, "before switching off"); else if (d < 1) strcpy(b, "today"); else sprintf(b, "%d day%s ago", d, d > 1 ? "s" : ""); txt(x + 4, y + 67, 16, clock_lastset && clock_sameboot ? C_TEXT : 0xFFB13D, b, w - 10, 0); }
	txt(18, H - 52, 13, C_DIM, faces[S.face].name, 120, 0);
}
static int wtop; static void p_world(void) {
	time_t u = utc(); struct tm h, m; time_t t = time(0); localtime_r(&t, &h); int cw = (W - 16) / 3, ch = (H - 46 - 32) / 2; if (fsel / 3 < wtop) wtop = fsel / 3; if (fsel / 3 > wtop + 1) wtop = fsel / 3 - 1; int ho = 0; if (S.home >= 0) ho = zone_at(S.home, u, &m);
	for (int i = wtop * 3; i <= nfav && i < wtop * 3 + 6; i++) {
		int x = 8 + (i % 3) * cw, y = 46 + (i / 3 - wtop) * ch; rbox(x + 4, y + 2, cw - 8, ch - 6, 14, RGB(i == fsel ? C_CARD2 : C_CARD)); if (i == fsel) rframe(x + 4, y + 2, cw - 8, ch - 6, 14, 2, RGB(C_ACC));
		if (i == nfav) { txt(x, y + ch / 2 - 48, 48, C_ACC, "+", cw, T_CENTER); txt(x, y + ch / 2 + 12, 16, C_DIM, "Add a city", cw, T_CENTER); continue; }
		int o = zone_at(fav[i].city, u, &m), r = 46; face(&faces[fav[i].face], x + cw / 2, y + r + 12, r, &m, true); bool day = m.tm_hour >= 6 && m.tm_hour < 19; float sx = x + cw - 26, sy = y + 22; if (day) { disc(sx, sy, 5, 0xFFC83D, 1); for (int k = 0; k < 8; k++) seg(sx + cosf(k * M_PI / 4) * 8, sy + sinf(k * M_PI / 4) * 8, sx + cosf(k * M_PI / 4) * 10, sy + sinf(k * M_PI / 4) * 10, .6f, .6f, 0xFFC83D, 1); } else { disc(sx, sy, 7, 0xB9C7E8, 1); disc(sx + 4, sy - 2, 6.4f, i == fsel ? C_CARD2 : C_CARD, 1); }
		char b[60], z[20]; txt(x + 10, y + 2 * r + 17, 17, C_TEXT, zones[fav[i].city].city, cw - 20, T_CENTER | T_BOLD); hm(&m, b); if (S.h12) strcat(b, m.tm_hour < 12 ? " am" : " pm"); txt(x + 10, y + 2 * r + 37, 20, C_ACC, b, cw - 20, T_CENTER | T_BOLD);
		if (S.home >= 0) offs(o - ho, z); else z[0] = 0; int dd = m.tm_yday - h.tm_yday; if (m.tm_year != h.tm_year) dd = m.tm_year > h.tm_year ? 1 : -1; snprintf(b, sizeof b, "%s%s%s", dd ? wds[m.tm_wday] : "today", z[0] ? "  " : "", z); if (ch > 2 * r + 80) txt(x + 10, y + 2 * r + 61, 14, C_DIM, b, cw - 20, T_CENTER);
	}
}
static void p_alarm(void) {
	int vis = (H - 46 - 60) / 62; if (asel < atop) atop = asel; if (asel >= atop + vis) atop = asel - vis + 1;
	for (int i = atop; i <= nal && i < atop + vis; i++) {
		int y = 48 + (i - atop) * 62; rbox(12, y, W - 24, 56, 14, RGB(i == asel ? C_CARD2 : C_CARD)); if (i == asel) rframe(12, y, W - 24, 56, 14, 2, RGB(C_ACC)); if (i == nal) { txt(0, y + 15, 19, C_ACC, "+  New alarm", W, T_CENTER | T_BOLD); break; }
		Alarm *a = al + i; char b[60]; struct tm m = {0}; m.tm_hour = a->h; m.tm_min = a->m; hm(&m, b); uint32_t c = a->on ? C_TEXT : C_DIM; int w = txt(28, y + 7, 32, c, b, 0, T_BOLD); if (S.h12) txt(32 + w, y + 24, 15, c, a->h < 12 ? "am" : "pm", 0, 0); txt(170, y + 7, 18, c, a->name[0] ? a->name : "Alarm", W - 170 - 100, 0); daystr(a, b); txt(170, y + 31, 15, C_DIM, b, W - 270, 0);
		rbox(W - 80, y + 16, 48, 24, 12, RGB(a->on ? C_ACC : 0x3A424E)); disc(a->on ? W - 45 : W - 67, y + 27.5f, 9, 0xFFFFFF, 1);
	}
	txt(16, H - 54, 14, C_DIM, "An alarm can only ring while the console is on and one of these apps is open.", W - 32, 0);
}
static void p_timer(void) {
	int64_t e = tm_end(), left = e ? e - now_ms() : tleft ? tleft : ttotal, tot = e ? tm_total() : ttotal; if (left < 0) left = 0; int cy = 46 + 142, r = 118; circ(W / 2, cy, r, 7, C_CARD2, 0, 1); float f = tot ? (float)left / tot : 0; if (f > .999f) f = 1; if (f > 0) circ(W / 2, cy, r, 7, C_ACC, 0, f); char b[24]; fmt_time(left + (e ? 999 : 0), b); txt(0, cy - 40, left >= 3600000 ? 44 : 56, C_TEXT, b, W, T_CENTER | T_BOLD); txt(0, cy + 34, 16, C_DIM, e ? "running" : tleft ? "paused" : "ready", W, T_CENTER);
	int n = 10, w = (W - 24) / (n + 1); for (int i = 0; i <= n; i++) { int x = 12 + i * w; bool s = i == preset; rbox(x + 2, H - 118, w - 4, 44, 12, RGB(s ? C_ACC : C_CARD)); char c[8]; if (i < n) sprintf(c, "%d", pre[i]); else strcpy(c, "…"); txt(x, H - 113, 20, s ? C_ONACC : C_TEXT, c, w, T_CENTER | T_BOLD); } txt(0, H - 66, 15, C_DIM, preset < n ? "minutes" : "any time", W, T_CENTER);
}
static void p_watch(void) {
	char b[30]; int64_t v = swnow(); cs(v, b); txt(0, 58, v >= 3600000 ? 58 : 72, C_TEXT, b, W, T_CENTER | T_BOLD); txt(0, 148, 16, C_DIM, swrun ? "running" : swacc ? "stopped" : "ready", W, T_CENTER);
	int y = 180, vis = (H - 32 - y - 6) / 26; int64_t best = 0, worst = 0; for (int i = 0; i < nlap; i++) { int64_t d = lap[i] - (i ? lap[i - 1] : 0); if (!i || d < best) best = d; if (d > worst) worst = d; } if (ltop > nlap - vis) ltop = nlap - vis; if (ltop < 0) ltop = 0;
	if (nlap) rbox(60, y - 4, W - 120, (nlap < vis ? nlap : vis) * 26 + 8, 12, RGB(C_CARD)); for (int k = 0; k < vis && k + ltop < nlap; k++) { int i = nlap - 1 - k - ltop; int64_t d = lap[i] - (i ? lap[i - 1] : 0); uint32_t c = nlap > 2 && d == best ? 0x5BD68B : nlap > 2 && d == worst ? 0xFF8A7A : C_TEXT; char q[30]; sprintf(q, "Round %d", i + 1); txt(80, y + k * 26, 17, C_DIM, q, 120, 0); cs(d, b); txt(210, y + k * 26, 17, c, b, 130, T_RIGHT); cs(lap[i], b); txt(360, y + k * 26, 17, C_DIM, b, 190, T_RIGHT); }
}
static void draw(void) {
	time_t t = time(0); struct tm m; localtime_r(&t, &m); noclip(); clr(RGB(C_BG)); header(tabs, 5, page);
	if (page == 0) p_clock(&m); else if (page == 1) p_world(); else if (page == 2) p_alarm(); else if (page == 3) p_timer(); else p_watch();
	hints(page == 0 ? "L1/R1 Page   X Set the time   Left/Right Face   A Full screen   Y Menu" : page == 1 ? "A Big clock   L2/R2 Face   X Add   Y Menu   B Close" : page == 2 ? "A Change   X On/Off   Y Menu   B Close" : page == 3 ? (tm_end() ? "A Pause   X Stop   Y Menu   B Close" : "Left/Right Minutes   A Start   X Reset   Y Menu") : swrun ? "A Stop   X Round   Up/Down Rounds   Y Menu" : "A Start   X Reset   Up/Down Rounds   Y Menu"); toast_draw();
}
// ---------------------------------------------------------------- setting the time
static void settime(void) {
	time_t t = time(0); struct tm m; localtime_r(&t, &m); int v[5] = {m.tm_mday, m.tm_mon + 1, m.tm_year + 1900, m.tm_hour, m.tm_min}, f = 3; bool ch = false, nd = true; if (v[2] < 2026) v[2] = 2026;
	for (;;) {
		unsigned k = ui_poll(); if (ui_quit) return; if (k & KB(K_B)) return; int d = k & KB(K_UP) ? 1 : k & KB(K_DOWN) ? -1 : k & KB(K_R1) ? 10 : k & KB(K_L1) ? -10 : 0; if (k & KB(K_RIGHT)) f = (f + 1) % 5; if (k & KB(K_LEFT)) f = (f + 4) % 5;
		if (d) { ch = true; v[f] += d; int l = cal_mlen(GREG, v[2], v[1] < 1 || v[1] > 12 ? 1 : v[1]); if (f == 0) v[0] = v[0] < 1 ? l : v[0] > l ? 1 : v[0]; if (f == 1) v[1] = v[1] < 1 ? 12 : v[1] > 12 ? 1 : v[1]; if (f == 2) v[2] = v[2] < 2026 ? 2026 : v[2] > 2037 ? 2037 : v[2]; if (f == 3) v[3] = (v[3] + 24) % 24; if (f == 4) v[4] = (v[4] + 60) % 60; l = cal_mlen(GREG, v[2], v[1]); if (v[0] > l) v[0] = l; }
		if (k & KB(K_A)) { struct tm n = {0}; n.tm_mday = v[0]; n.tm_mon = v[1] - 1; n.tm_year = v[2] - 1900; n.tm_hour = v[3]; n.tm_min = v[4]; n.tm_isdst = -1; if (ch) { clock_put(mktime(&n)); struct tm q; if (S.home >= 0) { S.off = zone_at(S.home, utc(), &q); save(); } toast("The time is set and stored on the card"); } else { clock_put(time(0)); toast("Good, the time is right"); } return; }
		if (!k && !nd) continue; nd = false; noclip(); clr(RGB(C_BG)); txt(24, 22, 26, C_TEXT, "Set the date and the time", W, T_BOLD); char b[100]; static const char *nm[] = {"Day", "Month", "Year", "Hour", "Minute"}; int xs[5] = {30, 130, 270, 420, 520}, ws[5] = {90, 130, 120, 90, 90};
		for (int i = 0; i < 5; i++) { bool s = i == f; txt(xs[i], 88, 15, C_DIM, nm[i], ws[i], T_CENTER); if (s) { txt(xs[i], 104, 22, C_ACC, "▲", ws[i], T_CENTER); txt(xs[i], 216, 22, C_ACC, "▼", ws[i], T_CENTER); } rbox(xs[i], 136, ws[i], 76, 14, RGB(s ? C_ACC : C_CARD)); if (i == 1) snprintf(b, 4, "%s", cal_mon[0][v[1] - 1]); else sprintf(b, i == 2 ? "%d" : "%02d", v[i]); txt(xs[i], 148, i == 2 ? 36 : 42, s ? C_ONACC : C_TEXT, b, ws[i], T_CENTER | T_BOLD); } txt(508, 146, 42, C_DIM, ":", 14, T_CENTER);
		int dn = cal_dn(GREG, v[2], v[1], v[0]), Y, M, D, Y2, M2, D2; cal_of(PERS, dn, &Y, &M, &D); cal_of(HIJR, dn, &Y2, &M2, &D2); sprintf(b, "%s   ·   %d %s %d   ·   %d %s %d", wd[dn_wday(dn)], D, cal_mon[1][M - 1], Y, D2, cal_mon[2][M2 - 1], Y2); txt(0, 256, 17, C_ACC, b, W, T_CENTER);
		txt_wrap(30, 296, 16, C_DIM, "Look at a phone or a watch, choose the next minute, and press A exactly when it begins. The console has no clock that runs while it is off, so check the time after a long pause. How to help with that: Y > Keeping the time.", W - 60, 6, 0); hints("Left/Right Choose   Up/Down Change   L1/R1 10 steps   A Set   B Back"); toast_draw(); ui_present();
	}
}
#define FSET "/mnt/sdcard/frogui/settings.txt"
static int bump(int set) { // minutes TreeFrogUI adds at every start; -1 = only ask
	char *b = file_read(FSET, 60000, 0), *p = b; if (!b) return -1; while (p && strncmp(p, "rtc_bump_minutes=", 17)) { p = strchr(p, '\n'); if (p) p++; } int v = p ? atoi(p + 17) : 0; if (set < 0) { free(b); return v < 0 || v > 1440 ? 0 : v; }
	size_t n = strlen(b); char *o = malloc(n + 60); size_t l = p ? p - b : n; memcpy(o, b, l); if (l && o[l - 1] != '\n') o[l++] = '\n'; l += sprintf(o + l, "rtc_bump_minutes=%d\n", set); if (p) { p = strchr(p, '\n'); if (p) { strcpy(o + l, p + 1); l += strlen(p + 1); } } bool ok = file_write(FSET, o, l); free(o); free(b); return ok ? set : -1;
}
static time_t newest; static char newname[80]; static int nseen; static int64_t scan0; // files written by a computer carry the true time
static void scan(const char *d, int deep) { DIR *o = opendir(d); struct dirent *e; char p[600]; while (o && (e = readdir(o)) && nseen < 9000 && now_ms() - scan0 < 2500) { if (e->d_name[0] == '.' || (!deep && (!strcmp(e->d_name, "apps") || !strcmp(e->d_name, "cubegm") || !strcmp(e->d_name, "frogui")))) continue; snprintf(p, sizeof p, "%s/%s", d, e->d_name); struct stat s; if (stat(p, &s)) continue; nseen++; time_t w = s.st_ctime > s.st_mtime ? s.st_ctime : s.st_mtime; if (!S_ISDIR(s.st_mode) && w > newest) { newest = w; snprintf(newname, sizeof newname, "%s", e->d_name); } if (S_ISDIR(s.st_mode) && deep < 3) scan(p, deep + 1); } if (o) closedir(o); }
static void fromfiles(bool say) {
	newest = 0; nseen = 0; scan0 = now_ms(); scan("/mnt/sdcard", 0); time_t t = time(0); if (newest < t + 120 || newest > t + 370LL * 86400) { if (say) toast("No file on the card is newer than the clock"); return; }
	struct tm m; localtime_r(&newest, &m); char b[500]; snprintf(b, sizeof b, "The clock is behind. The file “%s” was put on the card on %d %s %d at %02d:%02d, so it must be at least that late now. Set the clock to that time? You can correct the minutes after that.", newname, m.tm_mday, cal_mon[0][m.tm_mon], m.tm_year + 1900, m.tm_hour, m.tm_min); if (ui_confirm("A better time was found", b, draw)) { clock_put(newest); toast("The clock was moved forward"); settime(); }
}
static void keepmenu(void) {
	static Menu m; m.sel = 0; for (;;) { m_reset(&m, "Keeping the time"); int v = bump(-1); m_add(&m, 1, "Set the time now", 0); m_add(&m, 2, "Look for a newer time on the card", 0); if (v >= 0) m_add(&m, 3, "Add at every start", "%d min", v); m_add(&m, 4, "How does it work?", 0); int d = 0, r = m_run(&m, draw, &d); if (r < 0) return; if (r == 1 && !d) { settime(); return; } if (r == 2 && !d) fromfiles(true);
		if (r == 3) { static const int st[] = {0, 1, 2, 5, 10, 15, 30, 45, 60, 90, 120, 180, 240, 360, 480, 600, 720, 960, 1200, 1440}; int i = 0; while (i < 19 && st[i] < v) i++; i += d ? d : 1; if (i < 0) i = 0; if (i > 19) i = d ? 19 : 0; if (bump(st[i]) < 0) toast("The setting could not be stored"); }
		if (r == 4) ui_info("Keeping the time", "This console has no clock with its own battery. While it is off, nothing counts the time.\n\nWhat these apps do:\n• They store the time on the card every 5 minutes and when an app closes. After the next start the clock goes on from there.\n• If you use the card in a computer, start SET THE CLOCK there (it comes with the installer). It puts the computer's time on the card.\n• This app looks at the files on the card. If a computer wrote one later than the clock says, it offers that time.\n• “Add at every start” moves the clock forward by a fixed time at each start. Choose about how long the console is usually off. It is only a guess, but the clock stays closer.\n\nThe exact way is still to set the time by hand: Clock page, button X.", draw); }
}
// ---------------------------------------------------------------- choosing
static int pickcity(const char *title, int sel) { static Menu m; m_reset(&m, title); time_t u = utc(); for (int i = 0; i < NZ; i++) { struct tm q; zone_at(i, u, &q); char b[8]; hm(&q, b); if (S.home >= 0) m_add(&m, i, zones[i].city, "%s   %s", zones[i].land, b); else m_add(&m, i, zones[i].city, "%s", zones[i].land); } m.sel = sel < 0 ? 0 : sel; return m_run(&m, draw, 0); }
static void sethome(void) { int z = pickcity("Which city is nearest to you?", S.home >= 0 ? S.home : zfind("London")); if (z < 0) return; S.home = z; struct tm q; S.off = zone_at(z, utc(), &q); save(); toast("Your city: %s", zones[z].city); }
static void pickface(int *f) { static Menu m; m_reset(&m, "Clock face"); for (int i = 0; i < NF_; i++) m_add(&m, i, faces[i].name, i == *f ? "now" : 0); m.sel = *f; int r = m_run(&m, draw, 0); if (r >= 0) *f = r, save(); }
static bool pickhm(const char *title, int *h, int *mi) { int f = 0; bool nd = true; for (;;) { unsigned k = ui_poll(); if (ui_quit || k & KB(K_B)) return false; if (k & KB(K_A)) return true; if (k & (KB(K_LEFT) | KB(K_RIGHT))) f = !f; int d = k & KB(K_UP) ? 1 : k & KB(K_DOWN) ? -1 : k & KB(K_R1) ? 10 : k & KB(K_L1) ? -10 : 0; if (f) *mi = (*mi + d + 60) % 60; else *h = (*h + d + 24) % 24; if (!k && !nd) continue; nd = false; draw(); box(0, 0, W, H, 0xA0000000); int w = 360, x = (W - w) / 2, y = 120; rbox(x, y, w, 200, 18, RGB(C_CARD)); txt(x, y + 14, 20, C_TEXT, title, w, T_CENTER | T_BOLD); for (int i = 0; i < 2; i++) { char b[8]; sprintf(b, "%02d", i ? *mi : *h); rbox(x + 40 + i * 150, y + 54, 130, 90, 16, RGB(i == f ? C_ACC : C_CARD2)); txt(x + 40 + i * 150, y + 64, 56, i == f ? C_ONACC : C_TEXT, b, 130, T_CENTER | T_BOLD); } txt(x + 170, y + 66, 48, C_DIM, ":", 20, T_CENTER); txt(x, y + 162, 15, C_DIM, "Up/Down 1     L1/R1 10     A Done", w, T_CENTER); ui_present(); } }
static void editalarm(int i) {
	bool neu = i < 0; if (neu) { if (nal >= 24) { toast("24 alarms are the most"); return; } time_t t = time(0); struct tm m; localtime_r(&t, &m); Alarm a = {true, 7, 0, 0, 0, ""}; if (!pickhm("New alarm", &a.h, &a.m)) return; i = nal++; al[i] = a; al_save(); asel = i; }
	static Menu m; m.sel = 0; for (;;) {
		Alarm *a = al + i; char b[60]; m_reset(&m, "Alarm"); m_add(&m, 1, "Time", "%02d:%02d", a->h, a->m); daystr(a, b); m_add(&m, 2, "Repeat", "%s", b); m_add(&m, 3, "Choose the days", 0); m_add(&m, 4, "Name", "%s", a->name[0] ? a->name : "Alarm"); m_add(&m, 5, "Sound", "%s", ring_names[a->snd]); m_add(&m, 6, "Hear the sound", 0); m_add(&m, 7, "Alarm is", "%s", a->on ? "On" : "Off"); m_add(&m, 8, "Delete this alarm", 0); m_add(&m, 9, "Done", 0);
		int d = 0, r = m_run(&m, draw, &d); if (r < 0 || r == 9) break; if (r == 1) { if (pickhm("Alarm time", &a->h, &a->m)) a->on = true; } if (r == 2) { static const int o[] = {0, 127, 62, 65}; int k = 0; while (k < 4 && o[k] != a->days) k++; k = k > 3 ? 0 : (k + (d < 0 ? 3 : 1)) % 4; a->days = o[k]; }
		if (r == 3 && !d) { static Menu q; q.sel = 0; for (;;) { m_reset(&q, "Days"); for (int j = 1; j < 8; j++) m_add(&q, j % 7, wd[j % 7], "%s", a->days >> (j % 7) & 1 ? "Yes" : "No"); int e = 0, z = m_run(&q, draw, &e); if (z < 0) break; a->days ^= 1 << z; } }
		if (r == 4 && !d) { char n[48]; snprintf(n, sizeof n, "%s", a->name); kb_page = 0; if (ui_keyboard("Name of the alarm", n, sizeof n, draw)) snprintf(a->name, sizeof a->name, "%s", n); } if (r == 5) a->snd = (a->snd + (d < 0 ? ring_n - 1 : 1)) % ring_n; if (r == 6 && !d) { if (a->snd == ring_n - 1) toast("This alarm is silent, it only shows"); else al_test(a->snd); } if (r == 7) a->on = !a->on;
		if (r == 8 && !d && ui_confirm("Delete this alarm?", "", draw)) { memmove(al + i, al + i + 1, (nal - i - 1) * sizeof *al); nal--; al_save(); if (asel > nal) asel = nal; return; } al_save();
	}
	al_save(); if (neu && nextal((char[60]){0})) { char q[60]; nextal(q); toast("Next alarm: %s", q); }
}
static void help(void) { ui_info("Clock", "L1 / R1: change the page.\n\nClock: Left and Right change the clock face. X sets the date and the time. A shows only the clock, for the night table.\n\nWorld: add your favourite cities with X. Each one has its own face: L2 and R2 change it. Tell the app your own city first (Y > My city).\n\nAlarm: rings while the console is on and one of these apps is open, also with the screen off (SELECT + X). It cannot switch the console on, and it does not ring in games or in the main menu.\n\nTimer and Stopwatch go on while you use the other apps.\n\nThe console has no clock that runs while it is off. Y > Keeping the time explains what helps.", draw); }
static void big(int city) { // only the clock
	ui_full(true); al_awake = true; bool nd = true; time_t l = 0; for (;;) { unsigned k = ui_poll(); if (ui_quit) break; if (k & (KB(K_A) | KB(K_B))) break; if (k & KB(K_X)) { S.big = !S.big; save(); nd = true; } int d = k & (KB(K_RIGHT) | KB(K_R2)) ? 1 : k & (KB(K_LEFT) | KB(K_L2)) ? -1 : 0; int *f = city >= 0 ? &fav[city].face : &S.face; if (d) { *f = (*f + d + NF_) % NF_; save(); nd = true; } if (city >= 0 && k & (KB(K_UP) | KB(K_DOWN))) { city = (city + (k & KB(K_UP) ? nfav - 1 : 1)) % nfav; fsel = city; f = &fav[city].face; nd = true; }
		time_t t = time(0); if (t == l && !nd) continue; l = t; nd = false; struct tm m; localtime_r(&t, &m); if (city >= 0) zone_at(fav[city].city, utc(), &m); noclip(); clr(0xFF000000); char b[80]; const Face *F = &faces[*f]; uint32_t c = F->rim;
		if (S.big) { hm(&m, b); txt(0, 110, 190, F->in > 0xC0C0C0 ? F->rim : F->min, b, W, T_CENTER | T_BOLD); sprintf(b, "%s, %d %s", wd[m.tm_wday], m.tm_mday, cal_mon[0][m.tm_mon]); txt(0, 350, 30, c, b, W, T_CENTER); if (city >= 0) txt(0, 50, 34, c, zones[fav[city].city].city, W, T_CENTER | T_BOLD); }
		else { int r = city >= 0 ? 200 : 222; face(F, W / 2, city >= 0 ? 216 : H / 2, r, &m, true); if (city >= 0) { char q[8]; hm(&m, q); sprintf(b, "%s   %s   %s", zones[fav[city].city].city, q, wds[m.tm_wday]); txt(0, H - 48, 28, C_TEXT, b, W, T_CENTER | T_BOLD); } } ui_present(); }
	ui_full(false); al_awake = false;
}
static void menu(void) {
	static Menu m; m.sel = 0; for (;;) {
		m_reset(&m, "Clock"); if (page == 1 && fsel < nfav) { m_add(&m, 20, "Face of this clock", "%s", faces[fav[fsel].face].name); m_add(&m, 21, "Remove this city", "%s", zones[fav[fsel].city].city); m_add(&m, 22, "Move it", "to the left"); m_add(&m, 23, "Add a city", 0); } if (page == 2 && asel < nal) m_add(&m, 24, "Delete this alarm", 0);
		m_add(&m, 1, "Set the date and time", 0); m_add(&m, 2, "Clock face", "%s", faces[S.face].name); m_add(&m, 3, "My city", "%s", S.home >= 0 ? zones[S.home].city : "not chosen"); m_add(&m, 4, "Hours", "%s", S.h12 ? "12, am / pm" : "24"); m_add(&m, 5, "Keeping the time…", 0); m_add(&m, 6, "Screen, sound and version…", 0); m_add(&m, 7, "Help", 0);
		int d = 0, r = m_run(&m, draw, &d); if (r < 0) return; if (r == 1 && !d) { settime(); return; } if (r == 2) { if (d) S.face = (S.face + d + NF_) % NF_, save(); else pickface(&S.face); } if (r == 3 && !d) sethome(); if (r == 4) S.h12 = !S.h12, save(); if (r == 5 && !d) keepmenu(); if (r == 6 && !d) ui_system(draw); if (r == 7 && !d) help();
		if (r == 20) { if (d) fav[fsel].face = (fav[fsel].face + d + NF_) % NF_, save(); else pickface(&fav[fsel].face); } if (r == 21 && !d) { memmove(fav + fsel, fav + fsel + 1, (nfav - fsel - 1) * sizeof *fav); nfav--; save(); return; } if (r == 22 && fsel > 0) { typeof(*fav) z = fav[fsel]; fav[fsel] = fav[fsel - 1]; fav[--fsel] = z; save(); } if (r == 23 && !d) { ui_eat(); goto add; } if (r == 24 && !d) { memmove(al + asel, al + asel + 1, (nal - asel - 1) * sizeof *al); nal--; al_save(); return; }
	}
add: if (nfav >= 24) { toast("24 cities are the most"); return; } int z = pickcity("Add a city", zfind("Istanbul")); if (z >= 0) { fav[nfav].city = z; fav[nfav].face = nfav % NF_; fsel = nfav++; save(); }
}
static void addcity(void) { if (nfav >= 24) { toast("24 cities are the most"); return; } int z = pickcity("Add a city", zfind("Istanbul")); if (z >= 0) { fav[nfav].city = z; fav[nfav].face = nfav % NF_; fsel = nfav++; save(); } }
static void homecheck(void) { if (S.home < 0 || S.off == 99999) return; struct tm q; int o = zone_at(S.home, utc(), &q); if (o == S.off) return; char b[260]; int d = o - S.off; sprintf(b, "In %s the clocks were moved %s by %d minutes since you set the time. Move this clock too?", zones[S.home].city, d > 0 ? "forward" : "back", abs(d) / 60); if (ui_confirm(d > 0 ? "Summer time has started" : "Summer time is over", b, draw)) { time_t s = clock_lastset; clock_put(time(0) + d); (void)s; toast("The clock was moved"); } S.off = o; save(); }
int main(int c, char **v) {
	setbuf(stdout, 0); char d[300] = "/mnt/sdcard/apps/clock", f[400]; if (getenv("TFM_DIR")) snprintf(d, sizeof d, "%s", getenv("TFM_DIR")); snprintf(f, sizeof f, "%s/fonts", d); if (!ui_init(d, f)) { ui_close(); return 77; } ui_theme(1); snprintf(cfg, sizeof cfg, "%s/data/settings.txt", d); load(); swload(); alarm_tick();
	draw(); ui_present(); if (!S.seen) { S.seen = 1; save(); help(); if (!ui_quit && !clock_lastset && ui_confirm("Is the time right?", "The console does not know the time by itself. Set the date and the time now?", draw)) settime(); if (!ui_quit && S.home < 0) sethome(); } else { if (!clock_sameboot) fromfiles(false); homecheck(); }
	bool dr = true; time_t l = 0; int64_t at = 0; while (!ui_quit) {
		unsigned k = ui_poll(); if (ui_quit) break; int64_t n = now_ms(); if (k) dr = true; if (k & KB(K_L1)) page = (page + 4) % 5; if (k & KB(K_R1)) page = (page + 1) % 5; if (k & (KB(K_L1) | KB(K_R1)) && page == 1 && S.home < 0) toast("Choose your own city first: Y > My city");
		int dx = k & KB(K_RIGHT) ? 1 : k & KB(K_LEFT) ? -1 : 0, dy = k & KB(K_DOWN) ? 1 : k & KB(K_UP) ? -1 : 0, df = k & KB(K_R2) ? 1 : k & KB(K_L2) ? -1 : 0;
		if (page == 0) { if (dx || df) S.face = (S.face + (dx ? dx : df) + NF_) % NF_, save(); if (k & KB(K_X)) settime(); if (k & KB(K_A)) big(-1); }
		else if (page == 1) { int q = fsel + dx + dy * 3; if (q >= 0 && q <= nfav) fsel = q; else if (dy > 0 && fsel / 3 < nfav / 3) fsel = nfav; if (df && fsel < nfav) fav[fsel].face = (fav[fsel].face + df + NF_) % NF_, save(); if (k & KB(K_X) || (k & KB(K_A) && fsel == nfav)) addcity(); else if (k & KB(K_A)) big(fsel); }
		else if (page == 2) { asel += dy; if (asel < 0) asel = nal; if (asel > nal) asel = 0; if (k & KB(K_A)) editalarm(asel < nal ? asel : -1); if (k & KB(K_X) && asel < nal) { al[asel].on = !al[asel].on; al_save(); char q[60]; if (al[asel].on && nextal(q)) toast("Next alarm: %s", q); } }
		else if (page == 3) { if (!tm_end()) { if (dx) { preset = (preset + dx + 11) % 11; tleft = 0; if (preset < 10) ttotal = pre[preset] * 60000LL; } if (k & KB(K_A)) { if (preset == 10 && !tleft) { int64_t z = ui_time("Timer", ttotal, 24 * 3600000LL - 1000, draw); if (z >= 1000) { ttotal = z; tm_set(now_ms() + z, z); } } else { int64_t z = tleft ? tleft : ttotal; tm_set(now_ms() + z, ttotal); tleft = 0; } } if (k & KB(K_X)) tleft = 0; } else { if (k & KB(K_A)) { tleft = tm_end() - now_ms(); ttotal = tm_total(); if (tleft < 1000) tleft = 1000; tm_set(0, 0); } if (k & KB(K_X)) { ttotal = tm_total(); tleft = 0; tm_set(0, 0); } } }
		else { ltop += dy; if (ltop < 0) ltop = 0; if (k & KB(K_A)) { if (swrun) swacc += now_ms() - swrun, swrun = 0; else swrun = now_ms(); swsave(); } if (k & KB(K_X)) { if (swrun) { if (nlap < 60) lap[nlap++] = swnow(), ltop = 0, swsave(); else toast("60 rounds are the most"); } else { swacc = 0; nlap = 0; swsave(); } } }
		if (k & KB(K_Y)) menu(); if (k & KB(K_B)) break; al_awake = swrun != 0; time_t t = time(0); for (int i = 0; i < nal && !al_awake; i++) if (al[i].on && al_next(al + i, t) - t < 12 * 3600) al_awake = true;
		if (t != l) l = t, dr = true; if (page == 4 && swrun && n >= at) at = n + 60, dr = true; if (toast_until + 100 > n) dr = true; if (dr) { dr = false; draw(); ui_present(); }
	}
	ui_close(); return 0;
}
