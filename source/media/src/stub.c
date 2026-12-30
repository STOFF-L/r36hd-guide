// Stands in for libffplayer.so in the emulator: keeps the time, plays nothing
#include "hcp.h"
#include <sys/msg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static int bad,q,paused,ended; static double pos,last,rate; static long dur=5400000; static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec*1e3+t.tv_nsec*1e-6; }
static void say(int t){ HMsg m={t}; msgsnd(q,&m,sizeof m-sizeof(long),IPC_NOWAIT); }
static int isf; static void run(void){ if(isf) return; double n=now(); if(!paused) pos+=(n-last)*rate; last=n; if(pos>=dur){ pos=dur; if(!ended) say(M_EOS); ended=1; } }
int hcplayer_init(int l){ return 0; } int hcplayer_deinit(void){ return 0; }
#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>
#include <math.h>
static pthread_t ft; static volatile int fq,fon; static char fp[200]; static volatile double fpos; static int full(int f,void *b,int n){ int g=0; while(g<n){ int r=read(f,(char*)b+g,n-g); if(r<=0) break; g+=r; } return g; }
static void *frd(void *z){ int f=open(fp,O_RDONLY); unsigned char h[44]; if(getenv("STUB_TWICE")){ full(f,h,44); char t[30000]; full(f,t,30000); close(f); usleep(100000); f=open(fp,O_RDONLY); } if(full(f,h,44)<44||memcmp(h,"RIFF",4)){ puts("FIFO no header"); close(f); if(!fq){ say(M_OPENFAIL); } return 0; } int rate=*(int*)(h+24); long n=0,zc=0; double e=0; int pv=0; short b[4096]; int g; double fast=getenv("STUB_FAST")?atof(getenv("STUB_FAST")):1; while(!fq&&(g=full(f,b,sizeof b))>0){ for(int i=0;i<g/4;i++){ int v=b[i*2]; e+=(double)v*v; if(v>=0&&pv<0) zc++; pv=v; } n+=g/4; fpos=n*1000.0/rate; pos=fpos; while(paused&&!fq) usleep(20000); usleep((int)(g/4*1e6/rate/fast)); } printf("FIFO rate %d seconds %.2f tone %.0f Hz level %.0f\n",rate,(double)n/rate,n?zc*(double)rate/n:0,n?sqrt(e/n):0); close(f); if(!fq) say(M_EOS); return 0; }
static void *ftk(void *z){ int f=open(fp,O_RDONLY); FILE *o=fopen("/tmp/film.mkv","wb"); char b[8192]; long n=0; int g; while(!fq&&(g=read(f,b,sizeof b))>0){ n+=g; fwrite(b,1,g,o); usleep(8000); while(paused&&!fq) usleep(20000); } fclose(o); printf("FILM FIFO %ld bytes\n",n); close(f); if(!fq) say(n<100?M_OPENFAIL:M_EOS); return 0; }
void *hcplayer_create(void *a){ fon=0; unsigned char *p=a; q=*(int*)(p+0x14); printf("HC create %s sync %d rot %d/%d bg %d snd %d\n",*(char**)a,*(int*)(p+0x18),p[0x48],*(int*)(p+0x4c),p[0x60],*(int*)(p+0xa8)); if(getenv("STUB_DUR")&&atol(getenv("STUB_DUR"))) dur=atol(getenv("STUB_DUR")); extern int bad_(int); if(bad_(strstr(*(char**)a,"broken")!=0||strstr(*(char**)a,"refuse")!=0)){ say(M_OPENFAIL); } pos=0; rate=1; ended=0; paused=1; last=now(); isf=strstr(*(char**)a,"tfm_sound")!=0; if(isf){ fq=0; snprintf(fp,200,"%s",*(char**)a); pthread_create(&ft,0,frd,0); fon=1; } if(strstr(*(char**)a,"tfm_film")){ fq=0; snprintf(fp,200,"%s",*(char**)a); pthread_create(&ft,0,ftk,0); fon=2; } return malloc(16); }
void hcplayer_play(void*p){ run(); if(bad) return; paused=0; say(M_READY); say(M_PLAYING); say(M_FIRST); } void hcplayer_pause(void*p){ run(); paused=1; puts("HC pause"); } void hcplayer_resume(void*p){ run(); paused=0; puts("HC resume"); }
void hcplayer_stop2(void*p,bool a,bool b){ printf("HC stop at %ld\n",(long)pos); if(fon){ fq=1; pthread_join(ft,0); fon=0; } isf=0; free(p); } int hcplayer_seek(void*p,int64_t ms){ run(); printf("HC seek %ld\n",(long)ms); pos=ms; ended=0; return 0; }
int64_t hcplayer_get_position(void*p){ run(); return pos; } int64_t hcplayer_get_duration(void*p){ return dur; } int hcplayer_set_speed_rate(void*p,float r){ run(); printf("HC speed %.2f\n",r); rate=r; return 0; }
int hcplayer_change_audio_track(void*p,int i){ printf("HC audio %d\n",i); return 0; } int hcplayer_get_audio_streams_count(void*p){ return 2; } int hcplayer_set_display_rect(void*p,struct drect*r){ printf("HC rect %d %d %d %d > %d %d %d %d\n",r->sx,r->sy,r->sw,r->sh,r->dx,r->dy,r->dw,r->dh); return 0; }

int bad_(int v){ return bad=v; }
