// File manager for the R36HD: copy, cut, paste, delete with a trash, rename, search, unzip
#include "ui.h"
#include <dirent.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <ctype.h>

typedef struct { char *path; const char *name; int64_t size; time_t t; bool dir, sel; } Ent;
static Ent *en; static int ne, cape, cur, top_;
static char root[300] = "/mnt/sdcard", data[300], cwd[1024], home_[300], query[100], self_[400];
static char **clip_; static int nclip; static bool cut;
static struct { int accent, sort, hidden, check, seen; } S = {4, 0, 0, 0, 0};
static const char *sorts[] = {"Name", "Newest first", "Biggest first", "Kind"};

// ---------------------------------------------------------------- small helpers
static char *fsz(int64_t b, char *o) {
	if (b < 1000) sprintf(o, "%d bytes", (int)b);
	else if (b < 1000000) sprintf(o, "%.1f KB", b / 1e3);
	else if (b < 1000000000) sprintf(o, "%.1f MB", b / 1e6);
	else sprintf(o, "%.2f GB", b / 1e9);
	return o;
}
static const char *why(int e) {
	switch (e) {
	case ENOSPC: return "The card is full";
	case EROFS: return "The card cannot be written. It may be damaged";
	case EIO: return "The card is damaged at this place";
	case EACCES: case EPERM: return "This is not allowed here";
	case ENOENT: return "It is not there any more";
	case EFBIG: return "The file is too big for this card (limit 4 GB)";
	case ENAMETOOLONG: return "The name is too long";
	case EINVAL: return "This name is not possible on the card";
	case ENOTEMPTY: case EEXIST: return "The folder is not empty";
	case EBUSY: return "It is being used now";
	}
	return strerror(e);
}
static const char *extof(const char *n) { const char *d = strrchr(n, '.'); return d && d != n ? d + 1 : ""; }
static bool isin(const char *n, const char *list) { // list: " pdf txt "
	char t[24]; const char *e = extof(n); if (!*e || strlen(e) > 12) return false;
	int k = 0; t[k++] = ' '; for (; *e; e++) t[k++] = tolower((uint8_t)*e); t[k++] = ' '; t[k] = 0; return strstr(list, t) != 0;
}
static const char *BOOK = " pdf epub mobi fb2 xps cbz azw azw3 prc html htm xhtml md markdown ", *TEXT = " txt log ini cfg conf text sh json xml csv lst nfo srt c h py lua m3u m3u8 cue yml yaml bat cmd ps1 cpp cc cxx hpp cs java kt go rs swift php rb pl js mjs jsx tsx css scss less sql toml env properties desktop service conf mk make cmake diff patch tex rst asm s vbs r awk opt cht app ",
	*PIC = " png jpg jpeg bmp gif tif tiff ", *SONG = " mp3 m4a aac wav flac ogg opus wma aif aiff aifc m4b mp1 mp2 mpga wv tta mpc mp+ tak shn dsf dff amr awb caf au w64 dts dtshd eac3 ec3 ac3 thd mlp oma aa3 ra weba voc ape mka alac ",
	*FILM = " mp4 mkv avi mov m4v mpg mpeg ts webm wmv flv 3gp vob asf rm rmvb divx xvid mts m2t m2ts tp trp mpe m1v m2v m2p mpv f4v 3g2 ogv ogm mk3d h264 264 hevc h265 265 mjpeg mjpg dat ", *ZIP = " zip tar ";
enum { T_DIR, T_BOOK, T_TEXT, T_PIC, T_SONG, T_FILM, T_ZIP, T_OTHER };
static int kind(const Ent *e) { return e->dir ? T_DIR : isin(e->name, BOOK) ? T_BOOK : isin(e->name, TEXT) ? T_TEXT : isin(e->name, PIC) ? T_PIC : isin(e->name, SONG) ? T_SONG : isin(e->name, FILM) ? T_FILM : isin(e->name, ZIP) ? T_ZIP : T_OTHER; }
static const char *kindn[] = {"Folder", "Book or document", "Text", "Picture", "Music", "Film", "Packed files", "File"};
static bool under(const char *p, const char *d) { size_t l = strlen(d); return !strncasecmp(p, d, l) && (!p[l] || p[l] == '/'); }
static bool there(const char *p, struct stat *s) { struct stat t; return lstat(p, s ? s : &t) == 0; }
static void join(char *o, size_t n, const char *d, const char *f) { snprintf(o, n, "%s/%s", strcmp(d, "/") ? d : "", f); }
static void parent(const char *p, char *o, size_t n) { if (o != p) snprintf(o, n, "%s", p); char *s = strrchr(o, '/'); if (s && s != o) *s = 0; else strcpy(o, "/"); }
// 0 free, 1 a game or app, 2 a system place, 3 never
static int guard(const char *p) {
	char t[400]; if (!under(p, root)) return 0; const char *r = p + strlen(root); while (*r == '/') r++;
	if (!*r || !strcasecmp(r, "cubegm") || !strcasecmp(r, "roms") || !strcasecmp(r, "roms/ports") || !strcasecmp(r, "roms/rockbox") || !strcasecmp(r, "apps") || under(home_, p)) return 3;
	static const char *sys[] = {"cubegm", "frogui", "picoarch", "rootfs", "install_first", "System Volume Information", 0};
	for (int i = 0; sys[i]; i++) { join(t, sizeof t, root, sys[i]); if (under(p, t)) return 2; }
	if (!strchr(r, '/') && (isin(r, " cfg ") || !strcasecmp(r, "sf3000_keymap.txt"))) return 2;
	static const char *app[] = {"roms/ports", "roms/rockbox", "apps", 0}; for (int i = 0; app[i]; i++) { join(t, sizeof t, root, app[i]); if (under(p, t)) return 1; }
	return 0;
}
// ---------------------------------------------------------------- the list
static void freelist(void) { for (int i = 0; i < ne; i++) free(en[i].path); ne = 0; }
static Ent *addent(const char *path, struct stat *s) {
	if (ne == cape) { cape = cape ? cape * 2 : 128; en = realloc(en, cape * sizeof *en); }
	Ent *e = &en[ne++]; e->path = strdup(path); e->name = base_name(e->path); e->size = s->st_size; e->t = s->st_mtime; e->dir = S_ISDIR(s->st_mode); e->sel = false; return e;
}
static int cmp(const void *a, const void *b) {
	const Ent *x = a, *y = b; if (x->dir != y->dir) return y->dir - x->dir;
	if (S.sort == 1 && x->t != y->t) return x->t < y->t ? 1 : -1;
	if (S.sort == 2 && x->size != y->size && !x->dir) return x->size < y->size ? 1 : -1;
	if (S.sort == 3) { int k = strcasecmp(extof(x->name), extof(y->name)); if (k) return k; }
	int k = natcmp(x->name, y->name); return k ? k : strcmp(x->path, y->path);
}
static int walked; static void walk(const char *d, int depth) {
	DIR *f = opendir(d); if (!f) return; struct dirent *e; char p[1200]; struct stat s;
	while ((e = readdir(f)) && ne < 500 && !ui_quit) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue; if (e->d_name[0] == '.' && !S.hidden) continue;
		join(p, sizeof p, d, e->d_name); if (lstat(p, &s)) continue; walked++;
		if (strcasestr(e->d_name, query)) addent(p, &s);
		if (S_ISDIR(s.st_mode) && depth < 14) walk(p, depth + 1);
	}
	closedir(f);
}
static void note(const char *t);
static void refresh(const char *focus) { // focus: path to stand on
	char keep[1200]; snprintf(keep, sizeof keep, "%s", focus ? focus : ne && cur < ne ? en[cur].path : ""); int old = cur; freelist();
	if (query[0]) { note("Searching…"); walk(cwd, 0); }
	else {
		DIR *f; while (!(f = opendir(cwd))) { if (!strcmp(cwd, root) || !strcmp(cwd, "/")) break; parent(cwd, cwd, sizeof cwd); }
		struct dirent *e; struct stat s; char p[1200];
		while (f && (e = readdir(f))) { if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue; if (e->d_name[0] == '.' && !S.hidden) continue; join(p, sizeof p, cwd, e->d_name); if (lstat(p, &s)) memset(&s, 0, sizeof s); addent(p, &s); }
		if (f) closedir(f);
	}
	if (ne > 1) qsort(en, ne, sizeof *en, cmp);
	cur = old; for (int i = 0; i < ne; i++) if (!strcasecmp(en[i].path, keep)) cur = i;
	if (cur >= ne) cur = ne - 1; if (cur < 0) cur = 0;
}
static int nsel(void) { int n = 0; for (int i = 0; i < ne; i++) n += en[i].sel; return n; }
static int64_t freeb(const char *p) { struct statvfs v; return statvfs(p, &v) ? -1 : (int64_t)v.f_bavail * v.f_frsize; }

static const int kicon[] = {I_FOLDER, I_BOOK, I_LIST, I_SUB, I_NOTE, I_FILM, I_CHECK, I_LIST};
static const uint32_t kcol[] = {0xFFC857, 0x6FB3FF, 0xB9C3D0, 0x7EE0A1, 0xFF8FB8, 0xC79BFF, 0xFFA366, 0x7C8796};
#define ROWS 10
#define RH ((H-110)/ROWS)
static void draw(void) {
	noclip(); clr(RGB(C_BG)); char b[300], c[60]; int n = nsel();
	box(0, 0, W, 34, RGB(C_CARD)); icon(query[0] ? I_SEARCH : I_FOLDER, 12, 8, 18, C_ACC);
	const char *r = under(cwd, root) ? cwd + strlen(root) : cwd; while (*r == '/' && r[1] && r != cwd) r++;
	if (query[0]) snprintf(b, sizeof b, "“%s”  in  %s  –  %d found", query, *r ? r : "SD card", ne); else snprintf(b, sizeof b, "%s%s%s", under(cwd, root) ? "SD card" : "", *r && under(cwd, root) ? " / " : "", r);
	int w = txtw(18, b, T_BOLD); clip(38, 0, W - 190, 34); txt(w > W - 194 ? 38 + W - 194 - w : 38, 6, 18, C_TEXT, b, 9999, T_BOLD | T_NOCUT); noclip();
	int64_t fr = freeb(cwd); if (fr >= 0) { snprintf(b, sizeof b, "%s free", fsz(fr, c)); txt(W - 146, 9, 14, C_DIM, b, 134, T_RIGHT); }
	if (cur < top_) top_ = cur; if (cur >= top_ + ROWS) top_ = cur - ROWS + 1; if (top_ > ne - ROWS) top_ = ne - ROWS; if (top_ < 0) top_ = 0;
	if (!ne) txt(0, 200, 20, C_DIM, query[0] ? "Nothing found" : "This folder is empty", W, T_CENTER);
	for (int i = top_; i < ne && i < top_ + ROWS; i++) {
		Ent *e = &en[i]; int y = 40 + (i - top_) * RH, k = kind(e); bool on = i == cur, cutm = false;
		for (int j = 0; j < nclip && cut; j++) if (!strcmp(clip_[j], e->path)) cutm = true;
		if (on) rbox(8, y, W - 22, RH - 3, 10, RGB(C_CARD2)); if (on) rframe(8, y, W - 22, RH - 3, 10, 2, RGB(C_ACC));
		if (e->sel) { rbox(16, y + 6, 22, 22, 6, RGB(C_ACC)); icon(I_CHECK, 18, y + 8, 18, C_ONACC); } else icon(kicon[k], 17, y + 7, 20, kcol[k]);
		int vw = 0; if (query[0]) { char q[1100]; parent(e->path, q, sizeof q); const char *z = under(q, root) ? q + strlen(root) : q; if (*z == '/') z++; vw = 220; txt(W - 246, y + 8, 14, C_DIM, *z ? z : "SD card", vw, T_RIGHT); }
		else if (!e->dir) { vw = 90; txt(W - 116, y + 8, 14, C_DIM, fsz(e->size, c), vw, T_RIGHT); }
		txt(48, y + 5, 18, e->sel ? C_ACC : cutm ? C_DIM : C_TEXT, e->name, W - 48 - 34 - vw, on ? T_SCROLL : 0);
	}
	if (ne > ROWS) { int h = ROWS * RH, bh = h * ROWS / ne; if (bh < 24) bh = 24; rbox(W - 9, 40 + (h - bh) * top_ / (ne - ROWS), 4, bh, 2, RGB(C_DIM)); }
	if (n) { int64_t t = 0; bool d = false; for (int i = 0; i < ne; i++) if (en[i].sel) { t += en[i].dir ? 0 : en[i].size; d |= en[i].dir; } snprintf(b, sizeof b, "%d selected%s%s%s", n, t ? "   " : "", t ? fsz(t, c) : "", d ? " + folders" : ""); txt(14, H - 54, 16, C_ACC, b, 0, T_BOLD); }
	if (nclip) { snprintf(b, sizeof b, "%d %s, go to a folder and press R2", nclip, cut ? "to move" : "to copy"); txt(W - 414, H - 54, 15, C_DIM, b, 400, T_RIGHT); }
	if (!n && !nclip && ne) { snprintf(b, sizeof b, "%d / %d", cur + 1, ne); txt(14, H - 54, 14, C_DIM, b, 0, 0); struct tm *m = localtime(&en[cur].t); if (m) { strftime(b, sizeof b, "%d.%m.%Y  %H:%M", m); txt(W - 214, H - 54, 14, C_DIM, b, 200, T_RIGHT); } }
	hints(nclip ? "A Open  B Up  X Select  R2 Paste  L2 All  Y Menu  START Places" : "A Open  B Up  X Select  L2 All  Y Menu  START Places"); toast_draw();
}
static void note(const char *t) { draw(); box(0, 0, W, H, 0x90000000); rbox(150, 200, 340, 76, 18, RGB(C_CARD)); txt(150, 226, 20, C_TEXT, t, 340, T_CENTER); ui_present(); }

// ---------------------------------------------------------------- copy, move, delete
static struct { int64_t total, done; int files, nfiles, errs, skipped; bool stop; int policy, once; char what[80], err[200], name[260]; int64_t t0, last; bool ask; } op;
enum { P_ASK, P_REPLACE, P_BOTH, P_SKIP };
static void opfail(const char *path) { int e = errno; op.errs++; if (!op.err[0]) snprintf(op.err, sizeof op.err, "%.80s: %s", base_name(path), why(e)); if (e == ENOSPC || e == EROFS) op.stop = true; }
static void opdraw(void) {
	draw(); box(0, 0, W, H, 0xA0000000); int x = 90, y = 140, w = W - 180; rbox(x, y, w, 200, 18, RGB(C_CARD)); char b[200], c[40], d[40];
	txt(x + 24, y + 18, 22, C_TEXT, op.what, w - 48, T_BOLD); txt(x + 24, y + 54, 17, C_DIM, op.name, w - 48, 0);
	double f = op.total > 0 ? (double)op.done / op.total : op.nfiles ? (double)op.files / op.nfiles : 0; if (f > 1) f = 1; bar(x + 24, y + 92, w - 48, 12, f, RGB(C_CARD2), RGB(C_ACC));
	if (op.total > 0) snprintf(b, sizeof b, "%s of %s", fsz(op.done, c), fsz(op.total, d)); else snprintf(b, sizeof b, "%d of %d", op.files, op.nfiles); txt(x + 24, y + 116, 16, C_TEXT, b, 0, 0);
	int64_t el = now_ms() - op.t0; if (op.total > 0 && el > 2500 && op.done > 0) { int s = (int)((double)(op.total - op.done) * el / op.done / 1000); if (s < 60) snprintf(b, sizeof b, "about %d s left", s + 1); else snprintf(b, sizeof b, "about %d min left", (s + 30) / 60); txt(x + 24, y + 116, 16, C_DIM, b, w - 48, T_RIGHT); }
	txt(x, y + 156, 16, C_DIM, "Hold B to stop", w, T_CENTER); ui_present();
}
static void step(void) { // shows progress, looks at the B button
	int64_t n = now_ms(); if (n - op.last < 200) return; op.last = n; ui_poll(); if (ui_quit) op.stop = true; else if (ui_raw() & KB(K_B)) { if (op.ask) { if (ui_confirm("Stop now?", "What is already done stays done.", opdraw)) op.stop = true; op.ask = false; } else op.ask = true; } else op.ask = false; if (!op.stop) opdraw();
}
static void count(const char *p) { struct stat s; if (op.stop || lstat(p, &s)) return; op.nfiles++; if (S_ISREG(s.st_mode)) op.total += s.st_size; if (S_ISDIR(s.st_mode)) { DIR *f = opendir(p); struct dirent *e; char q[1200]; while (f && (e = readdir(f))) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) { join(q, sizeof q, p, e->d_name); count(q); } if (f) closedir(f); } }
static void begin(const char *what) { memset(&op, 0, sizeof op); snprintf(op.what, sizeof op.what, "%s", what); op.t0 = now_ms(); }
static void both(const char *p, char *o, size_t n, bool dir) { // "name (2).ext"
	char d[1100], b[300]; parent(p, d, sizeof d); snprintf(b, sizeof b, "%s", base_name(p)); char ex[40] = ""; char *e = strrchr(b, '.'); if (!dir && e && e != b && strlen(e) < 16) { strcpy(ex, e); *e = 0; }
	int k = 2, l = strlen(b); if (l > 3 && b[l - 1] == ')') { char *q = strrchr(b, '('); if (q && q > b + 1 && q[-1] == ' ' && isdigit((uint8_t)q[1])) { k = atoi(q + 1) + 1; q[-1] = 0; } }
	if (strlen(b) > 230) b[230] = 0; for (;; k++) { snprintf(o, n, "%s/%s (%d)%s", d, b, k, ex); if (!there(o, 0)) return; }
}
static int conflict(const char *src, const char *dst) {
	if (op.policy) return op.policy; static Menu m; struct stat a, b; char t[90], u[40], v[40]; lstat(src, &a); lstat(dst, &b); snprintf(t, sizeof t, "“%.60s” is already here", base_name(dst)); m_reset(&m, t); m.sel = 0;
	m_add(&m, P_BOTH, "Keep both", 0); m_add(&m, P_REPLACE, "Replace it", "%s → %s", fsz(b.st_size, u), fsz(a.st_size, v)); m_add(&m, P_SKIP, "Skip", 0); m_add(&m, -1, "", 0); m_add(&m, 10 + P_BOTH, "Keep both, for all", 0); m_add(&m, 10 + P_REPLACE, "Replace all", 0); m_add(&m, 10 + P_SKIP, "Skip all", 0);
	int64_t t0 = now_ms(); int r; do r = m_run(&m, opdraw, 0); while (r == -1 && !ui_quit && !(op.stop = ui_confirm("Stop now?", "What is already done stays done.", opdraw))); op.t0 += now_ms() - t0; if (op.stop || ui_quit) { op.stop = true; return P_SKIP; } if (r > 10) return op.policy = r - 10; return r;
}
static uint32_t roll(uint32_t h, const uint8_t *p, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
static uint8_t *cbuf; 
#define CB (256 * 1024)
static bool copyfile(const char *src, const char *dst, struct stat *s) { // through a part file, so a stop never leaves half a file under the real name
	char part[1300]; parent(dst, part, sizeof part); size_t l = strlen(part); snprintf(part + l, sizeof part - l, "/.part-%08x.tmp", hash32(dst)); if (!cbuf) cbuf = malloc(CB);
	if (s->st_size >= 4294967295LL) { struct statvfs v; if (!statvfs(dst, &v) || 1) { /* FAT32 refuses by itself with EFBIG */ } }
	int a = open(src, O_RDONLY); if (a < 0) { opfail(src); return false; } int b = open(part, O_WRONLY | O_CREAT | O_TRUNC, 0755); if (b < 0) { opfail(dst); close(a); return false; }
	bool ok = true; int64_t n = 0, start = op.done; uint32_t h = 2166136261u; int since = 0;
	while (ok) { ssize_t r = read(a, cbuf, CB); if (r < 0) { opfail(src); ok = false; break; } if (!r) break; if (S.check) h = roll(h, cbuf, r); for (ssize_t w = 0; w < r;) { ssize_t k = write(b, cbuf + w, r - w); if (k <= 0) { if (!k) errno = ENOSPC; opfail(dst); ok = false; break; } w += k; } n += r; op.done += r; if ((since += r) > 4 << 20) { fdatasync(b); posix_fadvise(b, 0, 0, POSIX_FADV_DONTNEED); posix_fadvise(a, 0, 0, POSIX_FADV_DONTNEED); since = 0; } step(); if (op.stop) ok = false; }
	if (ok && fsync(b)) { opfail(dst); ok = false; } struct timespec tm[2] = {{s->st_mtime, 0}, {s->st_mtime, 0}}; futimens(b, tm); if (close(b) && ok) { opfail(dst); ok = false; } close(a);
	if (ok && n != s->st_size) { errno = EIO; opfail(src); ok = false; }
	if (ok && S.check) { int c = open(part, O_RDONLY); uint32_t g = 2166136261u; ssize_t r; if (c >= 0) { posix_fadvise(c, 0, 0, POSIX_FADV_DONTNEED); while ((r = read(c, cbuf, CB)) > 0) { g = roll(g, cbuf, r); step(); if (op.stop) break; } close(c); } if (op.stop) ok = false; else if (g != h) { errno = EIO; opfail(dst); ok = false; } }
	if (ok && rename(part, dst)) { opfail(dst); ok = false; } if (!ok) { unlink(part); if (op.done < start + s->st_size) op.done = start + s->st_size; } return ok;
}
static bool wipe(const char *p) { // deletes for good
	struct stat s; if (op.stop) return false; if (lstat(p, &s)) { opfail(p); return false; } snprintf(op.name, sizeof op.name, "%s", base_name(p));
	if (S_ISDIR(s.st_mode)) { bool ok = true; char q[1200]; char **l = 0; int n = 0, c = 0; DIR *f = opendir(p); struct dirent *e; while (f && (e = readdir(f))) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) { if (n == c) l = realloc(l, (c = c ? c * 2 : 32) * sizeof *l); l[n++] = strdup(e->d_name); } if (f) closedir(f); for (int i = 0; i < n; i++) { join(q, sizeof q, p, l[i]); if (!wipe(q)) ok = false; free(l[i]); } free(l); if (!ok) return false; if (rmdir(p)) { opfail(p); return false; } }
	else if (unlink(p)) { opfail(p); return false; } op.files++; step(); return true;
}
static bool put(const char *src, const char *to, bool move) { // src becomes to
	struct stat s, d; char dst[1200]; snprintf(dst, sizeof dst, "%s", to); if (op.stop) return false; if (lstat(src, &s)) { opfail(src); return false; } snprintf(op.name, sizeof op.name, "%s", base_name(src));
	bool dir = S_ISDIR(s.st_mode); if (!dir && !S_ISREG(s.st_mode)) { op.skipped++; return false; }
	if (there(dst, &d)) {
		bool same = d.st_ino == s.st_ino && d.st_dev == s.st_dev; if (same && move) return true;
		if (same || S_ISDIR(d.st_mode) != dir) both(dst, dst, sizeof dst, dir);
		else if (!dir) { int r = conflict(src, dst); if (op.stop) return false; if (r == P_SKIP) { op.skipped++; op.done += s.st_size; op.files++; return false; } if (r == P_BOTH) both(dst, dst, sizeof dst, dir); }
	}
	if (move) { if (!there(dst, &d) || !S_ISDIR(d.st_mode)) { if (!rename(src, dst)) { op.files++; if (!dir) op.done += s.st_size; step(); return true; } if (errno != EXDEV) { opfail(src); return false; } } }
	if (!dir) { bool ok = copyfile(src, dst, &s); if (ok && move && unlink(src)) { opfail(src); ok = false; } op.files++; return ok; }
	if (mkdir(dst, 0755) && errno != EEXIST) { opfail(dst); return false; }
	char **l = 0; int n = 0, c = 0; DIR *f = opendir(src); if (!f) { opfail(src); return false; } struct dirent *e; while ((e = readdir(f))) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) { if (n == c) l = realloc(l, (c = c ? c * 2 : 32) * sizeof *l); l[n++] = strdup(e->d_name); } closedir(f);
	bool ok = true; for (int i = 0; i < n; i++) { char a[1200], b[1200]; join(a, sizeof a, src, l[i]); join(b, sizeof b, dst, l[i]); if (!op.stop && !put(a, b, move)) ok = false; free(l[i]); } free(l); if (op.stop) ok = false; if (ok && move && rmdir(src)) { opfail(src); ok = false; } op.files++; return ok;
}
static void finish(const char *did) { note("Saving to the card…"); sync(); char t[260]; if (op.err[0]) { snprintf(t, sizeof t, "%s%s", op.err, op.errs > 1 ? "  (and more)" : ""); static Menu m; m_reset(&m, "Not everything worked"); m.sel = 0; m_add(&m, 0, t, 0); char u[72]; snprintf(u, sizeof u, "%d problem%s", op.errs, op.errs > 1 ? "s" : ""); m_add(&m, 0, u, 0); refresh(0); m_run(&m, draw, 0); } else if (op.stop) toast("Stopped"); else if (op.skipped) toast("%s, %d skipped", did, op.skipped); else toast("%s", did); }
static void clearclip(void) { for (int i = 0; i < nclip; i++) free(clip_[i]); free(clip_); clip_ = 0; nclip = 0; }
static void take(bool c) { // copy or cut
	int n = nsel(); if (!ne) return; if (c) for (int i = 0; i < ne; i++) if (n ? en[i].sel : i == cur) { int g = guard(en[i].path); if (g == 3) { toast("“%.30s” is needed by the console", en[i].name); return; } if (g == 2 && !ui_confirm("Move a system file?", "Without it the console may stop working.", draw)) return; }
	clearclip(); clip_ = malloc((n ? n : 1) * sizeof *clip_); for (int i = 0; i < ne; i++) if (n ? en[i].sel : i == cur) clip_[nclip++] = strdup(en[i].path); for (int i = 0; i < ne; i++) en[i].sel = false; cut = c;
}
static void paste(void) {
	if (!nclip) { toast("Copy or cut something first"); return; } if (query[0]) { toast("Leave the search first (B)"); return; } { char in[1100]; join(in, sizeof in, cwd, "x"); if (guard(in) == 2 && !ui_confirm("Paste into a system folder?", "Replacing files here can stop the console from working.", draw)) return; }
	for (int i = 0; i < nclip; i++) if (under(cwd, clip_[i])) { toast("A folder cannot go into itself"); return; }
	begin(cut ? "Moving" : "Copying"); struct stat a, b; bool near_ = cut && !lstat(clip_[0], &a) && !stat(cwd, &b) && a.st_dev == b.st_dev; note("Counting the files…"); for (int i = 0; i < nclip; i++) count(clip_[i]); int64_t fr = freeb(cwd); char x[40], y[40], t[200];
	if (!near_ && fr >= 0 && op.total > fr) { snprintf(t, sizeof t, "It needs %s, but only %s is free.", fsz(op.total, x), fsz(fr, y)); toast("%s", t); return; }
	char last[1200] = ""; op.t0 = now_ms(); for (int i = 0; i < nclip && !op.stop; i++) { join(last, sizeof last, cwd, base_name(clip_[i])); put(clip_[i], last, cut); } if (cut) clearclip(); refresh(last); finish(cut ? "Moved" : "Copied"); refresh(last);
}
// ---------------------------------------------------------------- trash: data/Trash/<number>/{from.txt, item/<name>}
static void trashdir(char *o, size_t n) { snprintf(o, n, "%s/Trash", data); }
static int trashlist(int *id, int max) { char t[400]; trashdir(t, sizeof t); int n = 0; DIR *f = opendir(t); struct dirent *e; while (f && (e = readdir(f))) if (isdigit((uint8_t)e->d_name[0]) && n < max) id[n++] = atoi(e->d_name); if (f) closedir(f); for (int i = 1; i < n; i++) for (int j = i; j && id[j] > id[j - 1]; j--) { int k = id[j]; id[j] = id[j - 1]; id[j - 1] = k; } return n; }
static int *ids; static int ntrash(void) { if (!ids) ids = malloc(4000 * sizeof *ids); return trashlist(ids, 4000); }
static bool totrash(const char *p) { // -> false and errno
	char t[400], d[500], q[1300]; trashdir(t, sizeof t); mkdirs(t); int n = ntrash(), id = n ? ids[0] + 1 : 1; snprintf(d, sizeof d, "%s/%06d", t, id); if (mkdir(d, 0755)) return false; snprintf(q, sizeof q, "%s/from.txt", d); if (!file_write(q, p, strlen(p))) { int e = errno; unlink(q); rmdir(d); errno = e ? e : EIO; return false; } snprintf(q, sizeof q, "%s/item", d); mkdir(q, 0755); snprintf(q, sizeof q, "%s/item/%s", d, base_name(p));
	if (rename(p, q)) { int e = errno; snprintf(q, sizeof q, "%s/from.txt", d); unlink(q); snprintf(q, sizeof q, "%s/item", d); rmdir(q); rmdir(d); errno = e; return false; } return true;
}
static void delete_(bool forever) {
	int n = nsel(), k = 0; char t[160], u[200]; if (!ne) return; int worst = 0; for (int i = 0; i < ne; i++) if (n ? en[i].sel : i == cur) { int g = guard(en[i].path); if (g == 3) { toast("“%.30s” is needed by the console", en[i].name); return; } if (g > worst) worst = g; k++; }
	if (k == 1) { Ent *e = &en[cur]; if (n) for (int i = 0; i < ne; i++) if (en[i].sel) e = &en[i]; snprintf(t, sizeof t, "Delete “%.40s”?", e->name); } else snprintf(t, sizeof t, "Delete %d items?", k);
	if (!ui_confirm(t, forever ? "It will be gone for good. This cannot be undone." : "It goes to the trash, and you can bring it back.", draw)) return; if (worst && !ui_confirm(worst == 2 ? "This belongs to the system!" : "This belongs to a game or app!", worst == 2 ? "Without it the console may not start. Really delete it?" : "It may stop working. Really delete it?", draw)) return;
	begin("Deleting"); if (forever) { note("Counting the files…"); for (int i = 0; i < ne; i++) if (n ? en[i].sel : i == cur) count(en[i].path); op.total = 0; } int done = 0; for (int i = 0; i < ne && !op.stop; i++) if (n ? en[i].sel : i == cur) { if (forever) { if (wipe(en[i].path)) done++; } else if (totrash(en[i].path)) done++; else if (errno == EXDEV) { op.errs++; snprintf(op.err, sizeof op.err, "The trash is only for the SD card. Use “Delete for good”"); } else opfail(en[i].path); }
	refresh(0); snprintf(u, sizeof u, forever ? "%d deleted" : "%d in the trash", done); finish(u); refresh(0);
}
static void emptytrash(int id) { char t[400], q[460]; trashdir(t, sizeof t); begin("Emptying the trash"); if (id >= 0) { snprintf(q, sizeof q, "%s/%06d", t, id); count(q); op.total = 0; wipe(q); } else { int n = ntrash(); count(t); op.total = 0; for (int i = 0; i < n; i++) { snprintf(q, sizeof q, "%s/%06d", t, ids[i]); wipe(q); } } finish("Deleted for good"); }
static void trash(void) {
	static Menu m; m.sel = 0; for (;;) { int n = ntrash(), sh = n > 90 ? 90 : n; char t[400], q[600]; trashdir(t, sizeof t); m_reset(&m, "Trash"); if (!n) { toast("The trash is empty"); return; }
		for (int i = 0; i < sh; i++) { snprintf(q, sizeof q, "%s/%06d/from.txt", t, ids[i]); char *f = file_read(q, 2000, 0); if (!f) f = strdup("?"); char d[1100]; parent(f, d, sizeof d); const char *z = under(d, root) ? d + strlen(root) : d; if (*z == '/') z++; m_add(&m, ids[i], base_name(f), "%.40s", *z ? z : "SD card"); free(f); }
		m_add(&m, -1, "", 0); m_add(&m, 10000000, "Empty the trash", "%d", n); int r = m_run(&m, draw, 0); if (r < 0) return; if (r == 10000000) { if (ui_confirm("Empty the trash?", "Everything in it will be gone for good.", draw)) emptytrash(-1); continue; }
		static Menu a; m_reset(&a, "Trash"); a.sel = 0; m_add(&a, 1, "Bring it back", 0); m_add(&a, 2, "Delete it for good", 0); int z = m_run(&a, draw, 0); if (z == 2 && ui_confirm("Delete it for good?", "This cannot be undone.", draw)) emptytrash(r);
		if (z == 1) { snprintf(q, sizeof q, "%s/%06d/from.txt", t, r); char *f = file_read(q, 2000, 0); if (!f) { toast("The old place is not known"); continue; } char to[1200], d[1100], it[1400]; snprintf(to, sizeof to, "%s", f); free(f); parent(to, d, sizeof d); mkdirs(d); snprintf(it, sizeof it, "%s/%06d/item/%s", t, r, base_name(to)); struct stat s; if (lstat(it, &s)) { toast("It is not there any more"); continue; } if (there(to, 0)) both(to, to, sizeof to, S_ISDIR(s.st_mode)); if (rename(it, to)) { toast("%s", why(errno)); continue; } unlink(q); snprintf(q, sizeof q, "%s/%06d/item", t, r); rmdir(q); snprintf(q, sizeof q, "%s/%06d", t, r); rmdir(q); sync(); refresh(to); toast("“%.30s” is back", base_name(to)); } }
}
// ---------------------------------------------------------------- names
static bool goodname(char *b) { int l = strlen(b); while (l && b[l - 1] == ' ') b[--l] = 0; char *s = b; while (*s == ' ') s++; memmove(b, s, strlen(s) + 1); l = strlen(b); if (!l || !strcmp(b, ".") || !strcmp(b, "..")) return false; if (strpbrk(b, "\\/:*?\"<>|")) { toast("These are not allowed:  \\ / : * ? \" < > |"); return false; } if (b[l - 1] == '.') { toast("A name cannot end with a dot"); return false; } return true; }
static void rename_(void) { if (!ne) return; Ent *e = &en[cur]; int g = guard(e->path); if (g == 3) { toast("“%.30s” is needed by the console", e->name); return; } if (g && !ui_confirm(g == 2 ? "This belongs to the system!" : "This belongs to a game or app!", "With another name it may stop working. Go on?", draw)) return; char b[256], d[1100], q[1400]; snprintf(b, sizeof b, "%s", e->name); if (!ui_keyboard("New name", b, sizeof b, draw) || !strcmp(b, e->name)) return; if (!goodname(b)) return; parent(e->path, d, sizeof d); join(q, sizeof q, d, b); struct stat x, y; lstat(e->path, &x);
	if (there(q, &y) && !(x.st_ino == y.st_ino && x.st_dev == y.st_dev)) { toast("This name already exists here"); return; } if (!strcasecmp(b, e->name)) { char m[1500]; snprintf(m, sizeof m, "%s/.ren-%08x.tmp", d, hash32(q)); if (rename(e->path, m) || rename(m, q)) { int k = errno; rename(m, e->path); toast("%s", why(k)); return; } } else if (rename(e->path, q)) { toast("%s", why(errno)); return; } sync(); refresh(q); toast("Renamed"); }
static void newfolder(void) { if (query[0]) return; char b[200] = "New folder", q[1300]; if (!ui_keyboard("Name of the new folder", b, sizeof b, draw) || !goodname(b)) return; join(q, sizeof q, cwd, b); if (there(q, 0)) { toast("This name already exists here"); return; } if (mkdir(q, 0755)) { toast("%s", why(errno)); return; } sync(); refresh(q); toast("Folder made"); }
static void info(void) { if (!ne) return; int n = nsel(); static Menu m; char c[40], t[100]; begin(""); note("Counting the files…"); for (int i = 0; i < ne; i++) if (n ? en[i].sel : i == cur) count(en[i].path); int k = n ? n : 1; Ent *e = &en[cur]; if (n == 1) for (int i = 0; i < ne; i++) if (en[i].sel) e = &en[i]; if (k == 1) snprintf(t, sizeof t, "%.90s", e->name); else snprintf(t, sizeof t, "%d items", k); m_reset(&m, t); m.sel = 0; if (k == 1) m_add(&m, 0, "Kind", "%s%s%s", kindn[kind(e)], *extof(e->name) && !e->dir ? ", " : "", e->dir ? "" : extof(e->name)); m_add(&m, 0, "Size", "%s", fsz(op.total, c)); if (k > 1 || e->dir) m_add(&m, 0, "Files and folders inside", "%d", op.nfiles - (k == 1)); if (k == 1) { struct tm *d = localtime(&e->t); if (d) { strftime(t, sizeof t, "%d.%m.%Y %H:%M", d); m_add(&m, 0, "Changed", "%s", t); } char q[1100]; parent(e->path, q, sizeof q); int l = strlen(q); m_add(&m, 0, "Place", "%s%s", l > 50 ? "…" : "", l > 50 ? q + l - 48 : q); int g = guard(e->path); if (g) m_add(&m, 0, g == 1 ? "Belongs to a game or app" : "Belongs to the system", 0); } struct statvfs v; if (!statvfs(cwd, &v)) { char a[40]; m_add(&m, 0, "Free on the card", "%s of %s", fsz((int64_t)v.f_bavail * v.f_frsize, c), fsz((int64_t)v.f_blocks * v.f_frsize, a)); } m_run(&m, draw, 0); }
// ---------------------------------------------------------------- zip and tar
static void unpack(const char *zip) {
	char to[1300]; snprintf(to, sizeof to, "%s", zip); char *d = strrchr(to, '.'); if (d) *d = 0; if (there(to, 0)) both(to, to, sizeof to, true); begin("Unpacking"); fz_archive *ar = 0; fz_stream *st = 0; int bad = 0; fz_var(ar); fz_var(st); fz_var(bad); if (!cbuf) cbuf = malloc(CB); if (mkdir(to, 0755)) { toast("%s", why(errno)); return; }
	fz_try(ctx) { ar = fz_open_archive(ctx, zip); int n = fz_count_archive_entries(ctx, ar); op.nfiles = n; for (int i = 0; i < n && !op.stop; i++) { const char *nm = fz_list_archive_entry(ctx, ar, i); char f[1500], p[1500]; op.files++; if (!nm || !*nm) continue; snprintf(f, sizeof f, "%s", nm); for (char *c = f; *c; c++) if (*c == '\\') *c = '/'; bool evil = f[0] == '/' || strchr(f, ':'); for (char *c = f; c; c = strchr(c, '/')) { if (*c == '/') c++; if (!strncmp(c, "..", 2) && (!c[2] || c[2] == '/')) evil = true; } if (evil) { op.skipped++; continue; }
			snprintf(p, sizeof p, "%s/%s", to, f); int l = strlen(p); if (p[l - 1] == '/') { p[l - 1] = 0; mkdirs(p); continue; } char q[1500]; parent(p, q, sizeof q); mkdirs(q); snprintf(op.name, sizeof op.name, "%s", base_name(f)); int o = -1; bool ok = true; fz_var(o); fz_var(ok);
			fz_try(ctx) { st = fz_open_archive_entry(ctx, ar, nm); o = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0755); if (o < 0) { opfail(p); ok = false; } while (ok) { size_t r = fz_read(ctx, st, cbuf, CB); if (!r) break; if (write(o, cbuf, r) != (ssize_t)r) { if (errno == 0) errno = ENOSPC; opfail(p); ok = false; } step(); if (op.stop) ok = false; } } fz_always(ctx) { fz_drop_stream(ctx, st); st = 0; if (o >= 0) close(o); if (!ok) unlink(p); } fz_catch(ctx) { errno = EIO; op.errs++; if (!op.err[0]) snprintf(op.err, sizeof op.err, "%.80s: this packed file is damaged or has a password", op.name); unlink(p); } } }
	fz_always(ctx) fz_drop_archive(ctx, ar); fz_catch(ctx) { bad = 1; } if (bad) { rmdir(to); toast("This file cannot be unpacked"); return; } refresh(to); finish("Unpacked"); refresh(to);
}
// ---------------------------------------------------------------- opening with the other apps
static void saveall(void) { char p[400]; static char b[400]; snprintf(p, sizeof p, "%s/settings.txt", data); int n = sprintf(b, "%d %d %d %d %d\n", S.accent, S.sort, S.hidden, S.check, S.seen); file_write(p, b, n); }
static void loadall(void) { char p[400]; snprintf(p, sizeof p, "%s/settings.txt", data); char *b = file_read(p, 400, 0); if (b) sscanf(b, "%d %d %d %d %d", &S.accent, &S.sort, &S.hidden, &S.check, &S.seen); free(b); S.sort = (S.sort % 4 + 4) % 4; if (S.accent < 0) S.accent = 0; }
static void openwith(const char *app, const char *file) { // the console has little memory: this app ends, and starts again afterwards at the same place
	char run[500]; snprintf(run, sizeof run, "%s/../%s/run.sh", home_, app); if (access(run, R_OK)) { toast("Install the %s app to open this", strstr(app, "pdf") ? "PDF Reader" : strstr(app, "text") ? "Text Editor" : "Movies and Music"); return; } saveall(); char c[500]; snprintf(c, sizeof c, "%s/clip.txt", data); if (nclip) { FILE *f = fopen(c, "w"); if (f) { fprintf(f, "%d\n", cut); for (int i = 0; i < nclip; i++) fprintf(f, "%s\n", clip_[i]); fclose(f); } }
	ui_close(); setenv("FM_RUN", run, 1); setenv("FM_FILE", file, 1); setenv("FM_SELF", self_, 1); execl("/bin/sh", "sh", "-c", "sh \"$FM_RUN\" \"$FM_FILE\"; exec \"$FM_SELF\" \"$FM_FILE\"", (char *)0); _exit(1);
}
static bool editor(void) { char r[500]; snprintf(r, sizeof r, "%s/../text-editor/run.sh", home_); return !access(r, R_OK); }
static void open_(void) { if (!ne) return; Ent *e = &en[cur]; if (e->dir) { snprintf(cwd, sizeof cwd, "%s", e->path); query[0] = 0; cur = top_ = 0; refresh(""); cur = 0; return; } char p[1200]; snprintf(p, sizeof p, "%s", e->path); switch (kind(e)) { case T_TEXT: openwith(editor() ? "text-editor" : "pdf-reader", p); break; case T_BOOK: case T_PIC: openwith("pdf-reader", p); break; case T_SONG: case T_FILM: openwith("media-player", p); break; case T_ZIP: if (!query[0] && ui_confirm("Unpack this file?", "The files go to a new folder next to it.", draw)) unpack(p); break; default: info(); } }
static void up(void) { if (query[0]) { query[0] = 0; char k[1200] = ""; if (ne) { snprintf(k, sizeof k, "%s", en[cur].path); parent(k, cwd, sizeof cwd); } refresh(k); return; } if (!strcmp(cwd, root) || !strcmp(cwd, "/")) return; char o[1100]; snprintf(o, sizeof o, "%s", cwd); parent(cwd, cwd, sizeof cwd); refresh(o); }
static void places(void) { static Menu m; static char pl[24][300]; int n = 0; m_reset(&m, "Go to"); m.sel = 0; static const char *nm[] = {"SD card", "Games and all media (roms)", "Films", "Music", "Books", "Games in Ports", "Saved games", "Photos", 0}, *pa[] = {"", "roms", "roms/videos", "roms/music", "roms/Ebook", "roms/ports", "cubegm/saves", "Photo"}; for (int i = 0; nm[i]; i++) { if (*pa[i]) join(pl[n], 300, root, pa[i]); else strcpy(pl[n], root); if (there(pl[n], 0)) { m_add(&m, n, nm[i], "%s", pa[i]); n++; } }
	char *b = file_read("/proc/mounts", 16000, 0); for (char *l = b ? strtok(b, "\n") : 0; l && n < 22; l = strtok(0, "\n")) { char d[200], t[200], f[40]; if (sscanf(l, "%199s %199s %39s", d, t, f) == 3 && strcmp(t, root) && (!strncmp(t, "/mnt/", 5) || !strncmp(t, "/media/", 7)) && strstr("vfat exfat ntfs ntfs3 fuseblk msdos ext4", f)) { snprintf(pl[n], 300, "%s", t); m_add(&m, n, "Other card or USB stick", "%s", t); n++; } } free(b); int r = m_run(&m, draw, 0); if (r >= 0) { snprintf(cwd, sizeof cwd, "%s", pl[r]); query[0] = 0; cur = top_ = 0; refresh(""); cur = 0; } }
static void help(void) { static Menu h; h.sel = 0; m_reset(&h, "File manager: buttons"); m_add(&h, 1, "Open a folder or a file", "A"); m_add(&h, 1, "One folder up", "B"); m_add(&h, 1, "Select, one or many", "X"); m_add(&h, 1, "Select all or none", "L2"); m_add(&h, 1, "Copy, cut, delete, rename…", "Y"); m_add(&h, 1, "Paste here", "R2"); m_add(&h, 1, "Page up / down", "L1 / R1"); m_add(&h, 1, "Places: films, music, books…", "START"); m_add(&h, 1, "Size and details", "SELECT"); while (m_run(&h, draw, 0) >= 0); }
static bool menu(void) { static Menu m; m.sel = 0; for (;;) { int n = nsel(); char t[96]; if (n) snprintf(t, sizeof t, "%d selected", n); else snprintf(t, sizeof t, "%.90s", ne ? en[cur].name : "This folder"); m_reset(&m, t); if (ne) { m_add(&m, 1, "Copy", 0); m_add(&m, 2, "Cut (move)", 0); } if (!query[0]) m_add(&m, 3, "Paste here", nclip ? "%d" : "", nclip); if (ne) { m_add(&m, 4, "Delete", 0); if (n < 2) m_add(&m, 5, "Rename…", 0); } if (!query[0]) m_add(&m, 6, "New folder…", 0); if (ne && !n && kind(&en[cur]) == T_ZIP && !query[0]) m_add(&m, 7, "Unpack here", 0); if (ne && !n && !en[cur].dir) m_add(&m, 17, editor() ? "Edit as text" : "Open as text", 0); if (ne) m_add(&m, 8, "Size and details", 0); m_add(&m, 9, "Search by name…", 0); m_add(&m, 10, "Trash…", "%d", ntrash()); m_add(&m, -1, "", 0); if (ne) m_add(&m, 11, "Delete for good (no trash)", 0); m_add(&m, 12, "Sort by", "%s", sorts[S.sort]); m_add(&m, 13, "Hidden files", "%s", S.hidden ? "Shown" : "Not shown"); m_add(&m, 14, "Check copies (slower)", "%s", S.check ? "On" : "Off"); m_add(&m, 15, "Colour", "%s", ui_accents[S.accent % ui_naccents]); m_add(&m, 19, "Screen, sound and version…", 0); m_add(&m, 16, "Buttons", 0); m_add(&m, 18, "Close the file manager", 0);
		int d = 0, r = m_run(&m, draw, &d), dd = d ? d : 1; if (r < 0) return false; if (d && !(r >= 12 && r <= 15)) continue; switch (r) { case 1: take(false); return false; case 2: take(true); return false; case 3: paste(); return false; case 4: delete_(false); return false; case 5: if (n) for (int i = 0; i < ne; i++) if (en[i].sel) { cur = i; break; } rename_(); return false; case 6: newfolder(); return false; case 7: { char p[1200]; snprintf(p, sizeof p, "%s", en[cur].path); unpack(p); return false; } case 8: info(); return false; case 9: { char q[100] = ""; if (ui_keyboard("Search in this folder and all inside it", q, sizeof q, draw) && q[0]) { strcpy(query, q); cur = top_ = 0; refresh(""); cur = 0; if (ne >= 500) toast("Only the first 500 are shown"); } return false; } case 10: trash(); return false; case 11: delete_(true); return false; case 12: S.sort = (S.sort + dd + 4) % 4; refresh(0); break; case 13: S.hidden = !S.hidden; refresh(0); break; case 14: S.check = !S.check; break; case 15: S.accent = (S.accent + dd + ui_naccents) % ui_naccents; ui_theme(S.accent); break; case 16: help(); break; case 19: ui_system(draw); break; case 17: { char p[1200]; snprintf(p, sizeof p, "%s", en[cur].path); openwith(editor() ? "text-editor" : "pdf-reader", p); return false; } case 18: return true; } saveall(); } }
int main(int argc, char **argv) {
	setbuf(stdout, 0); char f[400], d[300] = "/mnt/sdcard/apps/file-manager"; if (getenv("TFM_DIR")) snprintf(d, sizeof d, "%s", getenv("TFM_DIR")); if (getenv("TFM_ROOT")) snprintf(root, sizeof root, "%s", getenv("TFM_ROOT")); snprintf(home_, sizeof home_, "%s", d); snprintf(data, sizeof data, "%s/data", d); snprintf(f, sizeof f, "%s/fonts", d); int k = readlink("/proc/self/exe", self_, sizeof self_ - 1); if (k < 0) k = 0; self_[k] = 0;
	if (!ui_init(d, f)) { ui_close(); return 77; } mkdirs(data); loadall(); ui_theme(S.accent); snprintf(cwd, sizeof cwd, "%s", root); struct stat s; if (argc > 1 && !stat(argv[1], &s)) { if (S_ISDIR(s.st_mode)) snprintf(cwd, sizeof cwd, "%s", argv[1]); else parent(argv[1], cwd, sizeof cwd); refresh(argv[1]); } else { refresh(""); cur = 0; }
	snprintf(f, sizeof f, "%s/clip.txt", data); char *b = file_read(f, 200000, 0); if (b) { char *l = strtok(b, "\n"); cut = l && atoi(l); while ((l = strtok(0, "\n"))) if (there(l, 0)) { clip_ = realloc(clip_, (nclip + 1) * sizeof *clip_); clip_[nclip++] = strdup(l); } free(b); unlink(f); }
	if (!S.seen) { S.seen = 1; help(); saveall(); }
	bool dr = true; int64_t ls = 0; while (!ui_quit) { unsigned q = ui_poll(); if (ui_quit) break; int64_t n = now_ms(); if (q) dr = true; if (q & KB(K_UP) && ne) cur = cur ? cur - 1 : ui_heldms > 300 ? 0 : ne - 1; if (q & KB(K_DOWN) && ne) cur = cur < ne - 1 ? cur + 1 : ui_heldms > 300 ? cur : 0; if (q & (KB(K_L1) | KB(K_LEFT))) { cur -= ROWS; if (cur < 0) cur = 0; } if (q & (KB(K_R1) | KB(K_RIGHT))) { cur += ROWS; if (cur >= ne) cur = ne ? ne - 1 : 0; } if (q & KB(K_A)) open_(); if (q & KB(K_B)) { if (nsel()) for (int i = 0; i < ne; i++) en[i].sel = false; else if (!query[0] && (!strcmp(cwd, root) || !strcmp(cwd, "/"))) { if (ui_confirm("Close the file manager?", "", draw)) break; } else up(); } if (q & KB(K_X) && ne) { en[cur].sel = !en[cur].sel; if (cur < ne - 1) cur++; } if (q & KB(K_L2)) { bool a = nsel() < ne; for (int i = 0; i < ne; i++) en[i].sel = a; } if (q & KB(K_R2)) paste(); if (q & KB(K_START)) places(); if (q & KB(K_SELECT)) info(); if (q & KB(K_Y) && menu()) break; if (ne && txtw(18, en[cur].name, 0) > W - 200) dr = true; if (toast_until + 100 > n || n - ls > 20000) dr = true; if (dr) { dr = false; ls = n; draw(); ui_present(); } }
	saveall(); sync(); ui_close(); return 0;
}
