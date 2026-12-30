#include "alarm.h"
#include "hcp.h"
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#define SAVED "/mnt/sdcard/cubegm/time_save.txt" // TreeFrogUI sets the clock from this file when the console starts
Alarm al[24]; int nal; Ev *ev; int nev; struct CalSet cset={{1,6,0},{0,1,2},0,1,0}; void (*ui_ring)(bool);
const char *const ring_names[]={"Beep","Bell","Gentle","Rooster","No sound"}; int ring_n=5;
static char *apath(const char *f){ static char p[400]; snprintf(p,sizeof p,"%s/../%s",ui_dir,f); return p; }
int today(void){ time_t t=time(0); struct tm m; localtime_r(&t,&m); return cal_dn(GREG,m.tm_year+1900,m.tm_mon+1,m.tm_mday); }
// ---------------------------------------------------------------- files
static void line(char *o,const char *s,size_t n){ size_t i=0; for(;*s&&*s!='\n'&&*s!='\r'&&i+1<n;s++) o[i++]=*s=='\t'?' ':*s; o[i]=0; }
void al_load(void){ char *b=file_read(apath("alarms.txt"),20000,0),*l=b; nal=0; while(l&&*l&&nal<24){ Alarm a={0}; int on,k=0; if(sscanf(l,"%d %d %d %d %d %n",&on,&a.h,&a.m,&a.days,&a.snd,&k)>=5&&k&&a.h>=0&&a.h<24&&a.m>=0&&a.m<60){ a.on=on; a.days&=127; if(a.snd<0||a.snd>=ring_n) a.snd=0; line(a.name,l+k,sizeof a.name); al[nal++]=a; } l=strchr(l,'\n'); if(l) l++; } free(b); }
void al_save(void){ char b[24*90]; int n=0; for(int i=0;i<nal;i++) n+=snprintf(b+n,sizeof b-n,"%d %d %d %d %d %s\n",al[i].on,al[i].h,al[i].m,al[i].days,al[i].snd,al[i].name[0]?al[i].name:"Alarm"); file_write(apath("alarms.txt"),b,n); }
void ev_load(void){ char *b=file_read(apath("calendar.txt"),2000000,0),*l=b; nev=0; while(l&&*l){ Ev e; int k=0; if(!strncmp(l,"set ",4)) sscanf(l,"set %d %d %d %d %d %d %d %d %d %d",&cal_shift,cset.week,cset.week+1,cset.week+2,cset.rest,cset.rest+1,cset.rest+2,&cset.own,&cset.days,&cset.tab);
	else if(sscanf(l,"%d-%d-%d %d %d %d %d %n",&e.y,&e.m,&e.d,&e.min,&e.rep,&e.rem,&e.cal,&k)>=7&&k&&e.m>0&&e.m<13&&e.d>0&&e.d<32&&e.cal>=0&&e.cal<3){ line(e.text,l+k,sizeof e.text); ev_add(&e); } l=strchr(l,'\n'); if(l) l++; } free(b); if(cal_shift<-2||cal_shift>2) cal_shift=0; for(int i=0;i<3;i++){ if(cset.week[i]<0||cset.week[i]>6) cset.week[i]=1; if(cset.rest[i]<0||cset.rest[i]>3) cset.rest[i]=0; } if(cset.tab<0||cset.tab>2) cset.tab=0; }
void ev_save(void){ size_t cap=400+nev*200,n; char *b=malloc(cap); n=sprintf(b,"set %d %d %d %d %d %d %d %d %d %d\n",cal_shift,cset.week[0],cset.week[1],cset.week[2],cset.rest[0],cset.rest[1],cset.rest[2],cset.own,cset.days,cset.tab); for(int i=0;i<nev;i++){ Ev *e=ev+i; n+=snprintf(b+n,cap-n,"%d-%d-%d %d %d %d %d %s\n",e->y,e->m,e->d,e->min,e->rep,e->rem,e->cal,e->text); } file_write(apath("calendar.txt"),b,n); free(b); }
Ev *ev_add(const Ev *e){ Ev c=*e; ev=realloc(ev,(nev+1)*sizeof *ev); ev[nev]=c; return &ev[nev++]; } void ev_del(int i){ if(i<0||i>=nev) return; memmove(ev+i,ev+i+1,(nev-i-1)*sizeof *ev); nev--; }
bool ev_on(const Ev *e,int dn){ int s=cal_dn(e->cal,e->y,e->m,e->d); if(dn<s) return false; if(dn==s||e->rep==1) return true; if(!e->rep) return false; if(e->rep==2) return (dn-s)%7==0; int y,m,d; cal_of(e->cal,dn,&y,&m,&d); if(e->rep==4&&m!=e->m) return false; int l=cal_mlen(e->cal,y,m); return d==(e->d>l?l:e->d); }
// ---------------------------------------------------------------- timer
static int64_t tend=-1,ttot; static void tmread(void){ long long a=0,b=0; char *f=file_read("/tmp/tfm_timer",60,0); if(f) sscanf(f,"%lld %lld",&a,&b); free(f); tend=a; ttot=b; }
int64_t tm_end(void){ if(tend<0) tmread(); return tend; } int64_t tm_total(void){ if(tend<0) tmread(); return ttot; }
void tm_set(int64_t e,int64_t t){ tend=e; ttot=t; char b[60]; int n=sprintf(b,"%lld %lld\n",(long long)e,(long long)t); if(e) file_write("/tmp/tfm_timer",b,n); else unlink("/tmp/tfm_timer"); }
// ---------------------------------------------------------------- the time of the console
time_t clock_lastset; bool clock_sameboot; static char boot[64];
static void setread(void){ char *b=file_read("/proc/sys/kernel/random/boot_id",60,0); if(b) line(boot,b,sizeof boot); free(b); b=file_read(apath("clock-set.txt"),200,0); long long t=0; char id[64]=""; if(b&&sscanf(b,"%lld %63s",&t,id)>=1){ clock_lastset=t; clock_sameboot=!strcmp(id,boot); } free(b); }
void clock_keep(bool force){ static int64_t at; int64_t n=now_ms(); if(!force&&n<at) return; if(!at&&!force){ at=n+60000; return; } at=n+300000; time_t t=time(0); struct tm m; localtime_r(&t,&m); if(m.tm_year<125||access("/mnt/sdcard/cubegm",W_OK)) return; char b[40]; int l=strftime(b,sizeof b,"%Y-%m-%d %H:%M:%S\n",&m); file_write(SAVED,b,l); }
static void seen(time_t t){ char b[40]; int n=sprintf(b,"%lld\n",(long long)t); file_write("/tmp/tfm_alarm",b,n); } static time_t last;
void clock_put(time_t t){ struct timeval v={t,0}; if(settimeofday(&v,0)<0){ toast("The console did not accept the time"); return; } last=t; seen(t); clock_keep(true); clock_lastset=t; clock_sameboot=true; char b[120]; int n=snprintf(b,sizeof b,"%lld %s\n",(long long)t,boot); file_write(apath("clock-set.txt"),b,n); }
// the computer left its time on the card: the true time cannot be earlier than that
static void frompc(void){ char *p=apath("set-time.txt"),*b=file_read(p,60,0); if(!b) return; struct tm m={0}; m.tm_isdst=-1; if(sscanf(b,"%d-%d-%d %d:%d:%d",&m.tm_year,&m.tm_mon,&m.tm_mday,&m.tm_hour,&m.tm_min,&m.tm_sec)==6&&m.tm_year>2025&&m.tm_year<2077){ m.tm_year-=1900; m.tm_mon--; time_t t=mktime(&m); if(t>time(0)+30){ clock_put(t); toast("The clock was set from the computer"); } } free(b); unlink(apath("set-time.txt")); }
// ---------------------------------------------------------------- sound: the console's own player gets a small WAV file made here
static void *lib,*hp; static int mq=-1; static int (*p_init)(int),(*p_deinit)(void); static void *(*p_create)(void*); static void (*p_play)(void*),(*p_stop)(void*,bool,bool); static char uri[]="/tmp/tfm_ring.wav"; static bool tried;
static void wav(int k){ enum { R=22050 }; int n=R*(k==2?6:k==3?3:2); int16_t *b=calloc(n*2,2); for(int i=0;i<n;i++){ double t=(double)i/R,v=0; if(k==0){ double u=fmod(t,1.0); int q=u<.6?(int)(u/.15):9; double w=u-q*.15; if(q<4&&w<.09) v=sin(2*M_PI*1760*t)*.55*fmin(1,fmin(w,.09-w)*200); }
		else if(k==1){ for(int j=0;j<4;j++){ double w=t-j*.45; if(w>0) v+=.32*exp(-w*4)*(sin(2*M_PI*880*w)+.5*sin(2*M_PI*2217*w)+.25*sin(2*M_PI*3520*w))*fmin(1,w*300); } }
		else if(k==2){ static const double f[]={523.25,659.25,783.99,1046.5,783.99,659.25}; for(int j=0;j<6;j++){ double w=t-j*.75; if(w>0) v+=.3*exp(-w*1.6)*(sin(2*M_PI*f[j]*w)+.2*sin(4*M_PI*f[j]*w))*fmin(1,w*60); } }
		else { static const double s[][4]={{0,.16,600,900},{.22,.16,800,950},{.44,.14,850,1000},{.62,.85,1000,620}}; for(int j=0;j<4;j++){ double w=t-s[j][0],L=s[j][1]; if(w>0&&w<L){ double ph=2*M_PI*(s[j][2]*w+(s[j][3]-s[j][2])*w*w/(2*L)); for(int h=1;h<7;h++) v+=.22/h*sin(ph*h+sin(2*M_PI*28*t)*.4); v*=fmin(1,fmin(w,L-w)*50); } } }
		if(v>.95) v=.95; if(v<-.95) v=-.95; b[i*2]=b[i*2+1]=(int16_t)(v*30000*ui_gain/65536); }
	uint8_t h[44]; uint32_t d=n*4,x; memcpy(h,"RIFF",4); x=d+36; memcpy(h+4,&x,4); memcpy(h+8,"WAVEfmt \x10\0\0\0\x01\0\x02\0",16); x=R; memcpy(h+24,&x,4); x=R*4; memcpy(h+28,&x,4); memcpy(h+32,"\x04\0\x10\0data",8); memcpy(h+40,&d,4); FILE *f=fopen(uri,"wb"); if(f){ fwrite(h,1,44,f); fwrite(b,4,n,f); fclose(f); } free(b); }
static void snd_off(void){ if(hp){ p_stop(hp,true,true); hp=0; } if(mq>=0){ msgctl(mq,IPC_RMID,0); mq=-1; } }
static void snd_go(void){ snd_off(); if(!lib) return; mq=msgget(IPC_PRIVATE,0600|IPC_CREAT); static uint8_t a[256]; memset(a,0,sizeof a); *(char**)a=uri; *(int*)(a+0x14)=mq; *(int*)(a+0x18)=2; a[0x60]=1; *(unsigned long*)(a+0xa8)=1; hp=p_create(a); if(hp) p_play(hp); }
static bool snd_on(int k){ if(k>=ring_n-1) return false; wav(k); if(!tried){ tried=true; lib=dlopen("libffplayer.so",RTLD_LAZY|RTLD_GLOBAL); if(lib){ p_init=(int(*)(int))dlsym(lib,"hcplayer_init"); p_deinit=(int(*)(void))dlsym(lib,"hcplayer_deinit"); p_create=(void*(*)(void*))dlsym(lib,"hcplayer_create"); p_play=(void(*)(void*))dlsym(lib,"hcplayer_play"); p_stop=(void(*)(void*,bool,bool))dlsym(lib,"hcplayer_stop2"); if(!p_init||!p_deinit||!p_create||!p_play||!p_stop) lib=0; } else printf("no sound: %s\n",dlerror()); } if(!lib) return false; if(!ui_ring) p_init(3); snd_go(); return true; }
static void snd_end(void){ bool had=hp||mq>=0; snd_off(); if(lib&&had&&!ui_ring) p_deinit(); unlink(uri); }
static bool snd_done(int64_t since){ HMsg m; bool e=false; while(mq>=0&&msgrcv(mq,&m,sizeof m-sizeof(long),0,IPC_NOWAIT)>=0) if(m.type==M_EOS||m.type==M_OPENFAIL||m.type==M_ERR) e=true; return e||now_ms()-since>12000; }
// ---------------------------------------------------------------- ringing. 0 = stopped, 1 = later again, 2 = nobody came
static int ring(const char *head,const char *text,int snd,bool snooze){ uint32_t *keep=malloc(W*H*4); if(!keep) return 0; memcpy(keep,cv,W*H*4); int H0=H; bool wasoff=ui_isoff; if(wasoff) ui_screen(true); if(ui_ring) ui_ring(true); bool was=ui_isplaying(); ui_playing(true); int64_t t0=now_ms(),s0=t0; bool on=snd_on(snd); if(now_ms()-t0>1000) t0=now_ms(); s0=now_ms(); int r=2,f=0; printf("RING %s: %s\n",head,text);
	while(now_ms()-t0<180000){ unsigned k=ui_poll(); if(ui_quit||k&(KB(K_A)|KB(K_B)|KB(K_START))){ r=0; break; } if(snooze&&k&(KB(K_X)|KB(K_Y))){ r=1; break; } if(on&&snd_done(s0)){ snd_go(); s0=now_ms(); } if(f++%8) continue;
		noclip(); if(H==H0) memcpy(cv,keep,W*H*4); box(0,0,W,H,0xA0000000); int w=460,h=250,x=(W-w)/2,y=(H-h)/2; bool lit=f/8&1; rbox(x-4,y-4,w+8,h+8,24,RGB(lit?C_ACC:C_CARD2)); rbox(x,y,w,h,20,RGB(C_CARD)); icon(I_CLOCK,W/2-20,y+16,40,C_ACC); char c[16]; fmt_clock(c); txt(x,y+56,46,C_TEXT,c,w,T_CENTER|T_BOLD); txt(x+20,y+118,17,C_ACC,head,w-40,T_CENTER|T_BOLD); txt(x+20,y+142,21,C_TEXT,text,w-40,T_CENTER|T_AUTO);
		int bw=snooze?200:300; if(snooze){ rbox(x+20,y+h-60,bw,42,14,RGB(C_CARD2)); txt(x+20,y+h-52,18,C_TEXT,"X  5 minutes more",bw,T_CENTER); } rbox(snooze?x+w-20-bw:x+(w-bw)/2,y+h-60,bw,42,14,RGB(C_ACC)); txt(snooze?x+w-20-bw:x+(w-bw)/2,y+h-52,18,C_ONACC,"A  Stop",bw,T_CENTER|T_BOLD);
		if(snd<ring_n-1&&(!on||!strcmp(ui_volname(),"Silent"))) txt(x,y+h-82,14,C_DIM,on?"The volume is at silent: SELECT + Up":"No sound available",w,T_CENTER); ui_present(); }
	snd_end(); ui_playing(was); if(ui_ring) ui_ring(false); if(H==H0) memcpy(cv,keep,W*H*4); free(keep); ui_eat(); ui_dirty(); if(!ui_isoff) ui_present(); if(wasoff&&r==2) ui_screen(false); return r; }
void al_chime(int k){ if(ui_isplaying()||!snd_on(k)) return; int64_t s=now_ms(); while(now_ms()-s<8000&&!snd_done(s)) usleep(50000); snd_end(); }
void al_test(int k){ if(k>=ring_n-1) return; ring("This is how it sounds",ring_names[k],k,false); }
time_t al_next(const Alarm *a,time_t from){ struct tm m; localtime_r(&from,&m); for(int i=0;i<9;i++){ struct tm t=m; t.tm_mday+=i; t.tm_hour=a->h; t.tm_min=a->m; t.tm_sec=0; t.tm_isdst=-1; time_t x=mktime(&t); if(x>from&&(!a->days||a->days>>t.tm_wday&1)) return x; } return 0; }
static struct { time_t at; char text[60]; int snd; } snz; bool al_awake;
static void check(void){ static bool ready; static int64_t next; static time_t fa,fe; int64_t n=now_ms(); if(n<next) return; next=n+400;
	if(!ready){ ready=true; setread(); frompc(); al_load(); ev_load(); char *b=file_read("/tmp/tfm_alarm",40,0); last=b?atoll(b):0; free(b); struct stat s; fa=stat(apath("alarms.txt"),&s)?0:s.st_mtime; fe=stat(apath("calendar.txt"),&s)?0:s.st_mtime; }
	clock_keep(false); ui_awake(al_awake||tm_end()>0||snz.at); time_t t=time(0); if(tm_end()>0&&n>=tm_end()){ bool late=n-tm_end()>60000; char b[80],q[32]; int64_t tot=tm_total(); if(tot%60000==0){ int mi=tot/60000; if(mi%60) sprintf(q,"%d minute%s",mi,mi==1?"":"s"); else sprintf(q,"%d hour%s",mi/60,mi==60?"":"s"); } else fmt_time(tot,q); snprintf(b,sizeof b,late?"%s, over some time ago":"%s: time is up",q); tm_set(0,0); ring("Timer",b,1,false); return; }
	if(t==last) return; if(last<=0||t<last||t-last>86400){ last=t; seen(t); return; } time_t from=last; last=t; if(t/60!=from/60) seen(t);
	if(snz.at&&t>=snz.at){ time_t z=t-snz.at; snz.at=0; if(z<600){ if(ring("Alarm",snz.text,snz.snd,true)==1) snz.at=time(0)+300; return; } }
	for(int i=0;i<nal;i++) if(al[i].on){ time_t x=al_next(al+i,from); if(!x||x>t) continue; Alarm a=al[i]; if(!a.days){ al[i].on=false; al_save(); } const char *nm=a.name[0]?a.name:"Alarm"; if(t-x>300){ char b[100]; snprintf(b,sizeof b,"%s, %02d:%02d",nm,a.h,a.m); ring("Missed alarm",b,ring_n-1,false); } else if(ring("Alarm",nm,a.snd,true)==1){ snz.at=time(0)+300; snz.snd=a.snd; snprintf(snz.text,sizeof snz.text,"%s",nm); } return; }
	if(t/60==from/60) return; int d=today(); for(int k=0;k<2;k++) for(int i=0;i<nev;i++) if(ev[i].rem>=0&&ev_on(ev+i,d+k)){ struct tm m; localtime_r(&t,&m); m.tm_mday+=k; m.tm_hour=0; m.tm_min=ev[i].min<0?540:ev[i].min; m.tm_sec=0; m.tm_isdst=-1; time_t x=mktime(&m)-ev[i].rem*60; if(x>from&&x<=t){ char b[200],h[40]="today"; if(ev[i].min>=0) sprintf(h,"%02d:%02d%s",ev[i].min/60,ev[i].min%60,k?" tomorrow":""); else if(k) strcpy(h,"tomorrow"); snprintf(b,sizeof b,"%s",ev[i].text); char q[60]; snprintf(q,sizeof q,"Calendar, %s",h); ring(q,b,1,false); } } }
void alarm_tick(void){ static bool in; if(in) return; in=true; check(); in=false; }
