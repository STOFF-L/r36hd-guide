// The console's own program "cubevol" draws a big battery picture (and a USB picture) over everything on the screen.
// This asks that running program, in memory only, not to show them. No file of the console is changed; a restart brings everything back.
// Volume, brightness, the power button and the "battery low" picture stay as they are.
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <unistd.h>
#define F 0xffffffffu
#define H 0xffff0000u
#define BASE 0x400000
#define WORDS (0x40000 / 4)
typedef struct { uint32_t v, m; } Pat;
// "if (!show) remove the picture": the test becomes "always". The place is found by its instructions, and only a single exact match counts.
static const Pat bat[] = {{0x10a0001a, F}, {0, F}, {0x27bdffd8, F}, {0xafb10020, F}, {0x3c110000, H}, {0xafb0001c, F}, {0xafbf0024, F}, {0x8e220000, H}, {0x10440009, F}, {0x00808025, F}, {0x0c000000, 0xfc000000}, {0x02002025, F}};
static const Pat usb[] = {{0x27bdffe0, F}, {0xafb00018, F}, {0x10800009, F}, {0xafbf001c, F}, {0x3c030000, H}, {0x24020001, F}, {0x8c630000, H}, {0x10620014, F}, {0x3c030000, H}, {0x8c630000, H}, {0x10620012, F}};
static uint32_t mem[WORDS];
static uint32_t find(const Pat *p, int n, int at, int words) { int hit = -1; for (int i = 0; i + n <= words; i++) { int j = 0; while (j < n && (mem[i + j] & p[j].m) == p[j].v) j++; if (j == n) { if (hit >= 0) return 0; hit = i; } } return hit < 0 ? 0 : BASE + (hit + at) * 4; }
static bool poke(int pid, uint32_t a, uint32_t old, uint32_t new) { errno = 0; uint32_t w = ptrace(PTRACE_PEEKTEXT, pid, (void *)(uintptr_t)a, 0); return !errno && w == old && ptrace(PTRACE_POKETEXT, pid, (void *)(uintptr_t)a, (void *)(uintptr_t)new) == 0; }
static int patch(int pid) { // 1 = done, 0 = another version (left alone), -1 = try again later
	char p[40]; snprintf(p, sizeof p, "/proc/%d/mem", pid); int f = open(p, O_RDONLY | O_CLOEXEC); if (f < 0) return -1; int l = pread(f, mem, sizeof mem, BASE); close(f); if (l < 0x1000) return -1;
	uint32_t a = find(bat, 12, 0, l / 4), b = find(usb, 11, 2, l / 4); if (!a) return 0;
	if (ptrace(PTRACE_ATTACH, pid, 0, 0) < 0) return -1; int st; pid_t r; while ((r = waitpid(pid, &st, __WALL)) < 0 && errno == EINTR); if (r < 0 || !WIFSTOPPED(st)) { if (r > 0) return -1; ptrace(PTRACE_DETACH, pid, 0, 0); return -1; }
	bool ok = poke(pid, a, 0x10a0001a, 0x1000001a); if (ok && b) poke(pid, b, 0x10800009, 0x10000009); int sig = WSTOPSIG(st); ptrace(PTRACE_DETACH, pid, 0, (void *)(uintptr_t)(sig == 19 || sig == 23 ? 0 : sig)); return ok ? 1 : 0;
}
void icon_check(void) { // called every few seconds: each new "cubevol" is changed once
	static struct { int pid, tries; bool done, seen; } k[16]; DIR *d = opendir("/proc"); struct dirent *e; if (!d) return; for (int i = 0; i < 16; i++) k[i].seen = false;
	while ((e = readdir(d))) {
		if (!isdigit((unsigned char)e->d_name[0])) continue; char p[300], b[20]; snprintf(p, sizeof p, "/proc/%s/comm", e->d_name); int f = open(p, O_RDONLY | O_CLOEXEC); if (f < 0) continue; int l = read(f, b, sizeof b - 1); close(f); if (l < 8 || strncmp(b, "cubevol\n", 8)) continue;
		int pid = atoi(e->d_name), s = -1; for (int i = 0; i < 16; i++) if (k[i].pid == pid) s = i; if (s < 0) for (int i = 0; i < 16; i++) if (!k[i].pid) { s = i; k[i].pid = pid; k[i].tries = 0; k[i].done = false; break; }
		if (s < 0) continue; k[s].seen = true; if (k[s].done) continue; int r = patch(pid); if (r >= 0 || ++k[s].tries >= 5) k[s].done = true;
		FILE *o = fopen("/tmp/tfm_icon", "w"); if (o) { fprintf(o, "%d\n", r); fclose(o); }
	}
	closedir(d); for (int i = 0; i < 16; i++) if (!k[i].seen) k[i].pid = 0;
}
