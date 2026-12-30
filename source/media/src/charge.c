#include "charge.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define MAGIC 0x43480003
#define SHARED "/tmp/tfm_charge"
#define CVMIN 50.0      // minutes of the last, slow part of charging
#define CCMIN 2.4       // minutes for one per cent before anything was measured
double chg_now(void) { static double k; if (!k) { const char *e = getenv("TFM_SPEED"); k = e ? atof(e) : 1; } struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (t.tv_sec + t.tv_nsec / 1e9) * k; } // TFM_SPEED: only for tests
int chg_scale(int mv, int f) {
	const int v[] = {1000, 1020, 1070, 1140, 1210, 1280, f}, p[] = {0, 5, 20, 40, 60, 80, 100}; if (mv <= v[0]) return 0;
	for (int i = 1; i < 7; i++) if (mv <= v[i]) return p[i - 1] + (mv - v[i - 1]) * (p[i] - p[i - 1]) / (v[i] - v[i - 1]); return 100;
}
static double lim(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
void chg_step(Chg *c, double now, double mv, bool plug, int full) {
	double dt = lim(now - c->now, 0, 60); c->now = now; c->full = full;
	if (!plug) {
		if (c->plug) { // the cable was pulled out, or the console says that charging has ended
			double g = c->rp ? c->pct - c->rp : 0, m = (now - c->rt) / 60;
			if (c->phase == CH_FILL && g >= 20 && m > 20) c->lcc = lim(m / g, .5, 9);
			c->lastpct = c->pct + .5; c->lastfull = c->phase == CH_FULL || (c->phase == CH_TOP && c->pct >= 97); c->tend = now; c->plug = 0; c->phase = CH_NONE; c->base = 0; c->baset = 0;
		}
		if (!c->base) c->base = mv, c->baset = 0; else c->base += (mv - c->base) * (1 - exp(-dt / 40)), c->baset += dt;
		c->left = -1; return;
	}
	if (!c->plug) { // new
		c->plug = 1; c->sess++; c->t0 = now; c->sum = c->cnt = 0; c->phase = CH_START; c->rt = c->rp = c->tcv = c->pcv = 0; c->avg = mv;
		if (c->baset < 15) c->base = 0; c->off = 45; c->pct = chg_scale(c->base ? c->base + .5 : mv - c->off, full); c->p0 = c->pct; c->vhi = 0; c->tflat = now; c->guess = 1;
	}
	c->avg += (mv - c->avg) * (1 - exp(-dt / 60)); double on = now - c->t0;
	if (c->phase == CH_START) {
		if (on > 15) c->sum += mv, c->cnt++;
		if (on >= 60 && c->cnt > 2) {
			c->avg = c->sum / c->cnt; if (c->base) c->off = lim(c->avg - c->base, 4, 110); c->phase = CH_FILL; c->vhi = c->avg; c->tflat = now; if (!c->base) c->pct = chg_scale(c->avg - c->off, full);
			c->rt = now; c->rp = c->pct > 0 ? c->pct : .01; c->p0 = c->pct;
		}
	}
	double vt = c->ltop ? c->ltop : 1400, cc = c->lcc ? c->lcc : CCMIN, cvp = lim(chg_scale(vt - c->off, full), 60, 95);
	if (c->phase == CH_FILL || c->phase == CH_SLOW) {
		if (c->avg > c->vhi + 4) c->vhi = c->avg, c->tflat = now;
		double p = chg_scale(c->avg - c->off, full); // fine steps between two whole numbers do not matter
		if (p > 96) p = 96; if (p > c->pct) c->pct += (p - c->pct) * (1 - exp(-dt / 60)); else if (p < c->pct - 8) c->pct = p, c->rt = now, c->rp = p > 0 ? p : .01;
		double g = c->pct - c->rp, m = (now - c->rt) / 60; c->guess = !c->lcc; if (m >= 12 && g >= 6) { double w = lim(g / 25, 0, 1); cc = cc * (1 - w) + lim(m / g, .5, 9) * w; c->guess = 0; }
		bool known = c->ltop && c->avg >= c->ltop - 5, flat = now - c->tflat > 1500 && c->avg >= 1340;
		if (known || flat) { c->phase = CH_TOP; c->tcv = known ? now : c->tflat; c->pcv = c->pct > 95 ? 95 : c->pct; if (g >= 20 && m > 20) c->lcc = lim(m / g, .5, 9); }
		else c->phase = m >= 40 && g < m / 12 && c->avg < 1340 ? CH_SLOW : CH_FILL; // less than 5% in an hour
	}
	if (c->phase == CH_TOP) {
		if (c->avg > c->vhi) c->vhi = c->avg; if (c->avg < c->vhi - 45) { c->phase = CH_FILL; c->tflat = now; c->vhi = c->avg; }
		double d = lim(CVMIN * (100 - c->pcv) / 15, 12, CVMIN), x = (now - c->tcv) / 60 / d, p = c->pcv + (99.4 - c->pcv) * (1 - exp(-2.5 * x)) / (1 - exp(-2.5));
		if (p > c->pct) c->pct = p; c->left = ceil(d * (1 - x)); c->guess = 0; if (x >= 1 && c->phase == CH_TOP) { c->phase = CH_FULL; c->ltop = c->vhi; }
	}
	if (c->phase == CH_FULL) { c->pct = 100; c->left = 0; }
	else if (c->phase == CH_SLOW) c->left = -1;
	else if (c->phase != CH_TOP) { double m = c->pct < cvp ? (cvp - c->pct) * cc : 0; c->left = ceil(m + lim(CVMIN * (100 - fmax(cvp, c->pct)) / 15, 12, CVMIN)); }
}
void chg_loadset(ChgSet *s, const char *p) {
	*s = (ChgSet){1, 1, 0, 0}; FILE *f = p ? fopen(p, "r") : 0; char l[80]; if (!f) return;
	while (fgets(l, sizeof l, f)) { sscanf(l, "open_by_itself=%d", &s->autoopen); sscanf(l, "sound_when_full=%d", &s->sound); sscanf(l, "highest_voltage=%lf", &s->ltop); sscanf(l, "minutes_per_percent=%lf", &s->lcc); }
	fclose(f); if (!(s->ltop >= 1330 && s->ltop <= 1500)) s->ltop = 0; if (!(s->lcc >= .5 && s->lcc <= 9)) s->lcc = 0;
}
static void put(const char *p, const void *d, size_t n) { char t[420]; snprintf(t, sizeof t, "%s.%d", p, (int)getpid()); FILE *f = fopen(t, "wb"); if (!f) return; bool ok = fwrite(d, 1, n, f) == n; ok &= !fclose(f); if (!ok || rename(t, p)) unlink(t); }
void chg_saveset(const ChgSet *s, const char *p) { char b[200]; int n = snprintf(b, sizeof b, "open_by_itself=%d\nsound_when_full=%d\nhighest_voltage=%.0f\nminutes_per_percent=%.2f\n", s->autoopen, s->sound, s->ltop, s->lcc); put(p, b, n); }
bool chg_update(Chg *c, double mv, bool plug, int full, const char *card) {
	static bool ready; static ChgSet s; Chg f; double n = chg_now(); FILE *h = fopen(SHARED, "rb"); bool got = h && fread(&f, sizeof f, 1, h) == 1 && f.magic == MAGIC && f.now <= n + 1; if (h) fclose(h);
	if (!ready) { ready = true; chg_loadset(&s, card); }
	if (got) *c = f; else if (c->magic != MAGIC) { memset(c, 0, sizeof *c); c->magic = MAGIC; c->left = -1; c->now = n; c->ltop = s.ltop; c->lcc = s.lcc; }
	if (got && n - f.now < 1.5 && f.plug == plug) return false; // the other program has just done it
	if (n - c->now > 300) c->base = c->baset = 0;
	double a = c->ltop, b = c->lcc; chg_step(c, n, mv, plug, full); put(SHARED, c, sizeof *c);
	if ((c->ltop != a || c->lcc != b) && card) { chg_loadset(&s, card); s.ltop = c->ltop; s.lcc = c->lcc; chg_saveset(&s, card); }
	return true;
}
void chg_text(const Chg *c, char *o) {
	int m = c->left; if (c->phase == CH_FULL) strcpy(o, "The battery is full"); else if (c->phase == CH_START && c->now - c->t0 < 20) strcpy(o, "Measuring…"); else if (m < 0) strcpy(o, "Time left: not known");
	else if (m >= 60) { m = (m + 5) / 10 * 10; if (m % 60) sprintf(o, "Full in about %d h %d min", m / 60, m % 60); else sprintf(o, "Full in about %d h", m / 60); } else sprintf(o, "Full in about %d min", m <= 5 ? 5 : (m + 4) / 5 * 5);
}
void chg_forget(Chg *c) { c->ltop = c->lcc = 0; put(SHARED, c, sizeof *c); }
