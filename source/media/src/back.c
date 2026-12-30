// After one of these apps closes, the menu of TreeFrogUI starts anew. This opens Apps > My Apps again, with the last app selected.
// It is loaded only for that one start (see menu.sh). TreeFrogUI itself is not changed. If anything looks different from what is expected, it does nothing.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <elf.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
typedef struct { char name[256]; int is_dir; } Entry;
enum { SWITCH, SCAN, CUR, ROOT, VAPPS, BROWSE, SEL, TABSEL, SCROLL, COUNT, ENTRIES, TRANS, NS };
static const struct { const char *n; int size; } want[NS] = {{"switch_main_tab", 0}, {"scan_directory", 0}, {"current_path", 512}, {"apps_root_path", 512}, {"viewing_apps", 1}, {"apps_browsing", 1}, {"selected_index", 4}, {"apps_tab_selected", 4}, {"scroll_offset", 4}, {"entry_count", 4}, {"entries", 4}, {"view_transition_frame", 4}};
static void *at[NS];
static bool symbols(void *fn) {
	Dl_info di; if (!dladdr(fn, &di) || !di.dli_fname) return false; FILE *f = fopen(di.dli_fname, "rb"); if (!f) return false; bool ok = false; Elf32_Ehdr h; Elf32_Shdr *s = 0; Elf32_Sym *y = 0; char *t = 0;
	if (fread(&h, sizeof h, 1, f) != 1 || memcmp(h.e_ident, ELFMAG, 4) || h.e_shentsize != sizeof *s || !h.e_shnum) goto end;
	s = malloc(h.e_shnum * sizeof *s); if (!s || fseek(f, h.e_shoff, SEEK_SET) || fread(s, sizeof *s, h.e_shnum, f) != h.e_shnum) goto end;
	for (int i = 0; i < h.e_shnum; i++) if (s[i].sh_type == SHT_SYMTAB && s[i].sh_link < h.e_shnum) {
		uint32_t n = s[i].sh_size, l = s[s[i].sh_link].sh_size; if (n > 4000000 || l > 4000000) goto end; y = malloc(n); t = malloc(l + 1); if (!y || !t) goto end; t[l] = 0;
		if (fseek(f, s[i].sh_offset, SEEK_SET) || fread(y, 1, n, f) != n || fseek(f, s[s[i].sh_link].sh_offset, SEEK_SET) || fread(t, 1, l, f) != l) goto end;
		for (uint32_t k = 0; k < n / sizeof *y; k++) if (y[k].st_value && y[k].st_name < l) for (int j = 0; j < NS; j++) if (!strcmp(t + y[k].st_name, want[j].n)) {
			if (at[j]) goto end; int ty = ELF32_ST_TYPE(y[k].st_info); if (want[j].size ? ty != STT_OBJECT || y[k].st_size != want[j].size : ty != STT_FUNC) goto end; at[j] = (char *)di.dli_fbase + y[k].st_value; }
		ok = true; for (int j = 0; j < NS; j++) if (!at[j] && j != TRANS) ok = false; break; }
end: free(s); free(y); free(t); fclose(f); return ok; }
static bool line(const char *p, char *b, int n) { FILE *f = fopen(p, "r"); b[0] = 0; if (!f) return false; bool ok = fgets(b, n, f) != 0; fclose(f); b[strcspn(b, "\r\n")] = 0; return ok && b[0]; }
#define INT(x) (*(int *)at[x])
#define BYTE(x) (*(unsigned char *)at[x])
#define E (*(Entry **)at[ENTRIES])
static void (*menu_init)(void);
static void init(void) {
	menu_init(); char id[64], p[1200], b[64]; struct stat st; bool have = line("/tmp/tfm_back_now", id, sizeof id); unlink("/tmp/tfm_back_now"); if (!have || !symbols((void *)menu_init)) return;
	((void (*)(int))at[SWITCH])(2); if (!BYTE(VAPPS)) return; // the page Apps
	int k = -1; for (int i = 0; i < INT(COUNT) && E; i++) if (!strcmp(E[i].name, "rockbox")) k = i; char *cur = at[CUR]; if (at[TRANS]) INT(TRANS) = 1000; // no sliding picture
	if (k < 0 || strlen(cur) > 400) return; INT(SEL) = INT(TABSEL) = k; snprintf(p, sizeof p, "%s/rockbox", cur); if (stat(p, &st) || !S_ISDIR(st.st_mode)) return;
	strcpy(cur, p); strcpy(at[ROOT], p); BYTE(VAPPS) = 0; ((void (*)(const char *))at[SCAN])(cur); BYTE(BROWSE) = 1;
	for (int i = 0; i < INT(COUNT) && E; i++) { snprintf(p, sizeof p, "%s/%s", cur, E[i].name); if (!E[i].is_dir && line(p, b, sizeof b) && !strcmp(b, id)) { INT(SEL) = i; int vis = getenv("TFM_ROWS") ? atoi(getenv("TFM_ROWS")) : 5; if (i >= vis) INT(SCROLL) = i - vis + 1; break; } }
}
void *dlsym(void *h, const char *n) {
	static void *(*real)(void *, const char *); if (!real) { static const char *v[] = {"GLIBC_2.0", "GLIBC_2.2", "GLIBC_2.34"}; for (int i = 0; i < 3 && !real; i++) real = dlvsym(RTLD_NEXT, "dlsym", v[i]); if (!real) return 0; }
	void *r = real(h, n); if (r && !menu_init && !strcmp(n, "retro_init")) { menu_init = r; return init; } return r;
}
__attribute__((constructor)) static void start(void) { unsetenv("LD_PRELOAD"); }
