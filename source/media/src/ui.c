// Screen, buttons, text, menus, status bar, volume and battery: shared by all the apps
#include "ui.h"
#include "card.h"
void alarm_tick(void); void clock_keep(bool); // alarm.c
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <hb.h>
#include <hb-ft.h>
#include <mupdf/ucdn.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <stdarg.h>
#include <signal.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <zlib.h>
int W=640,H=480,PH=480; uint32_t *cv; static uint32_t *cvb,*shadow; static bool alldirty=true,blackdone; int ui_bar;
uint32_t C_BG=0x0D1117,C_CARD=0x1A212C,C_CARD2=0x27313F,C_TEXT=0xF2F5F9,C_DIM=0x9AA7B8,C_ACC=0x2DD4A7,C_ONACC=0x06231B;
fz_context *ctx; volatile int ui_quit; char ui_dir[256]; void (*ui_tick)(void);
static int rot,fbfd=-1,fw,fh,fpitch,fbpp; static uint8_t *fbm; static size_t fbl; static struct fb_var_screeninfo vi;
static FILE *tout; static int tframe,tevery,tnext; static struct{int f,m,l;} tk[256]; static int ntk;
static volatile uint32_t *joy; static int kbit[K_N]={7,5,4,6,13,14,12,15,10,11,8,9,3,0};
static const char *kname[K_N]={"LEFT","RIGHT","UP","DOWN","A","B","X","Y","L1","R1","L2","R2","START","SELECT"};
bool ui_isoff;
int64_t now_ms(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000; }
static void onsig(int s){ ui_quit=1; }
const char *ui_accents[]={"Green","Blue","Orange","Pink","Purple","Gold"}; int ui_naccents=6;
void ui_theme(int a){ static const uint32_t c[][2]={{0x2DD4A7,0x06231B},{0x4DA3FF,0x04182E},{0xFF8A3D,0x2B1202},{0xFF6B9D,0x2E0615},{0xA98BFF,0x160A33},{0xF5C542,0x2A1F00}}; if(a<0||a>=ui_naccents) a=0; C_ACC=c[a][0]; C_ONACC=c[a][1]; }
// ---------------------------------------------------------------- files
bool card_check(void){ return card_rw(); }
// A damaged file of these apps is put into the folder apps/damaged and never touched again. The app then makes a new one. Files of the user are not moved.
static void aside(const char *p){ card_rw(); if(strncmp(p,CARD_"/apps/",13)||strstr(p,"/Trash/")||strstr(p,"/fonts/")||!strncmp(p,CARD_"/apps/damaged/",21)) return; char o[700]; mkdir(CARD_"/apps/damaged",0777); for(int i=0;i<1000;i++){ snprintf(o,sizeof o,CARD_"/apps/damaged/%03d %s",i,strrchr(p,'/')+1); if(access(o,F_OK)){ if(!rename(p,o)) printf("damaged file put aside: %s\n",p); break; } } card_rw(); }
char *file_read(const char *p,size_t max,size_t *n){ FILE *f=fopen(p,"rb"); if(!f) return 0; size_t cap=65536,l=0,r; char *b=malloc(cap+1);
	while(b&&(r=fread(b+l,1,cap-l,f))>0){ l+=r; if(l>=max) break; if(l==cap){ char *q=realloc(b,(cap*=2)+1); if(!q) break; b=q; } } bool bad=ferror(f)!=0; fclose(f); if(bad) aside(p); if(b) b[l]=0; if(n) *n=l; return b; }
bool file_write(const char *p,const char *d,size_t n){ if(!strncmp(p,CARD_"/",12)){ card_rw(); free(file_read(p,1<<24,0)); /* a damaged old one goes aside first */ } char t[600]; snprintf(t,sizeof t,"%s.new",p); FILE *f=fopen(t,"wb"); if(!f) return false; bool ok=fwrite(d,1,n,f)==n; ok=fflush(f)==0&&ok; fsync(fileno(f)); ok=fclose(f)==0&&ok;
	ok=ok&&rename(t,p)==0; if(!ok) unlink(t); if(!strncmp(p,CARD_"/",12)) card_rw(); return ok; }
void mkdirs(const char *p){ char b[600]; snprintf(b,sizeof b,"%s",p); for(char *q=b+1;*q;q++) if(*q=='/'){ *q=0; mkdir(b,0777); *q='/'; } mkdir(b,0777); }
const char *base_name(const char *p){ const char *s=strrchr(p,'/'); return s?s+1:p; }
uint32_t hash32(const char *s){ uint32_t h=2166136261u; while(*s) h=(h^(uint8_t)*s++)*16777619u; return h; }
int natcmp(const char *a,const char *b){ for(;;){ if(isdigit((uint8_t)*a)&&isdigit((uint8_t)*b)){ while(*a=='0'&&isdigit((uint8_t)a[1])) a++; while(*b=='0'&&isdigit((uint8_t)b[1])) b++; int i=0,j=0; while(isdigit((uint8_t)a[i])) i++; while(isdigit((uint8_t)b[j])) j++; if(i!=j) return i-j; int c=memcmp(a,b,i); if(c) return c; a+=i; b+=j; continue; }
	int x=tolower((uint8_t)*a),y=tolower((uint8_t)*b); if(x!=y) return x-y; if(!x) return 0; a++; b++; } }
// ---------------------------------------------------------------- screen
static void geometry(void){ FILE *f=fopen("/tmp/tfdevice.env","r"); char l[128],k[64],v[64]; if(!f) return; while(fgets(l,sizeof l,f)){ if(sscanf(l,"%63[^=]=%63s",k,v)!=2) continue; int n=atoi(v);
	if(!strcmp(k,"TF_PANEL_W")&&n>=320&&n<=1920) W=n; if(!strcmp(k,"TF_PANEL_H")&&n>=240&&n<=1080) H=n; if(!strcmp(k,"TF_ROTATE")) rot=n; } fclose(f); }
static void fbopen(void){ fbfd=open("/dev/fb1",O_RDWR); if(fbfd<0) return; struct fb_fix_screeninfo fi; if(ioctl(fbfd,FBIOGET_VSCREENINFO,&vi)<0||ioctl(fbfd,FBIOGET_FSCREENINFO,&fi)<0||!fi.smem_len) goto bad;
	fw=vi.xres; fh=vi.yres; fpitch=fi.line_length; fbpp=vi.bits_per_pixel/8; fbl=fi.smem_len; if((fbpp!=4&&fbpp!=2)||!fw||!fh) goto bad; fbm=mmap(0,fbl,PROT_READ|PROT_WRITE,MAP_SHARED,fbfd,0); if(fbm==MAP_FAILED){ fbm=0; goto bad; }
	if(!(fw<fh&&W>H)) rot=0; memset(fbm,0,fbl); return; bad: close(fbfd); fbfd=-1; }
static inline uint32_t ch(uint32_t c,struct fb_bitfield *b){ return b->length?((c*((1u<<b->length)-1)+127)/255)<<b->offset:0; }
static uint32_t pack(uint32_t p){ return ch(p>>16&255,&vi.red)|ch(p>>8&255,&vi.green)|ch(p&255,&vi.blue)|ch(p>>24,&vi.transp); }
void ui_dirty(void){ alldirty=true; }
static void compose(void); static void uncompose(void);
static void flush(void){
	if(tout){ if(tframe>=tnext&&memcmp(shadow,cvb,W*PH*4)){ memcpy(shadow,cvb,W*PH*4); tnext=tframe+tevery; static uint16_t *b; if(!b) b=malloc(W*PH*2); for(int i=0;i<W*PH;i++){ uint32_t p=cvb[i],a=p>>24,q=((i%W/16+i/W/16)&1)?0x385878:0x284868; uint32_t r=((p>>16&255)*a+(q>>16&255)*(255-a))/255,g=((p>>8&255)*a+(q>>8&255)*(255-a))/255,l=((p&255)*a+(q&255)*(255-a))/255; b[i]=(r>>3)<<11|(g>>2)<<5|l>>3; } static uint8_t *z; uLongf zl=compressBound(W*PH*2); if(!z) z=malloc(zl); compress2(z,&zl,(void*)b,W*PH*2,1); fprintf(tout,"FRAME %d %d %d %d\n",tframe,W,PH,(int)zl); fwrite(z,1,zl,tout); fflush(tout); } return; }
	if(!fbm) return; bool id=vi.red.offset==16&&vi.green.offset==8&&vi.blue.offset==0&&vi.transp.offset==24&&vi.red.length==8&&vi.transp.length==8;
	int y0=PH,y1=-1; for(int y=0;y<PH;y++) if(alldirty||memcmp(shadow+y*W,cvb+y*W,W*4)){ if(y<y0) y0=y; y1=y; } if(y1<0) return; alldirty=false; memcpy(shadow+y0*W,cvb+y0*W,(size_t)(y1-y0+1)*W*4);
	if(rot==90||rot==270){ int c0=0,c1=fw-1; if(rot==90){ c0=(PH-1-y1)*fw/PH-1; c1=(PH-y0)*fw/PH+1; } else { c0=y0*fw/PH-1; c1=(y1+1)*fw/PH+1; } if(c0<0) c0=0; if(c1>fw-1) c1=fw-1;
		for(int fy=0;fy<fh;fy++){ uint8_t *row=fbm+(size_t)(fy+vi.yoffset)*fpitch; int lx=rot==90?fy*W/fh:W-1-fy*W/fh; for(int fx=c0;fx<=c1;fx++){ int ly=rot==90?PH-1-fx*PH/fw:fx*PH/fw; uint32_t p=cvb[ly*W+lx]; if(!id) p=pack(p); if(fbpp==4) ((uint32_t*)row)[fx+vi.xoffset]=p; else ((uint16_t*)row)[fx+vi.xoffset]=p; } } return; }
	int f0=y0*fh/PH-1,f1=(y1+1)*fh/PH+1; if(rot==180){ int t=fh-1-f1; f1=fh-1-f0; f0=t; } if(f0<0) f0=0; if(f1>fh-1) f1=fh-1;
	for(int fy=f0;fy<=f1;fy++){ uint8_t *row=fbm+(size_t)(fy+vi.yoffset)*fpitch+vi.xoffset*fbpp; int ly=rot==180?PH-1-fy*PH/fh:fy*PH/fh; uint32_t *s=cvb+ly*W; if(id&&fbpp==4&&fw==W&&!rot){ memcpy(row,s,W*4); continue; }
		for(int fx=0;fx<fw;fx++){ int lx=rot==180?W-1-fx*W/fw:fx*W/fw; uint32_t p=s[lx]; if(!id) p=pack(p); if(fbpp==4) ((uint32_t*)row)[fx]=p; else ((uint16_t*)row)[fx]=p; } }
}
void ui_present(void){ if(ui_isoff){ if(blackdone) return; blackdone=true; uint32_t *o=cvb; static uint32_t *k; if(!k) k=malloc(W*PH*4); for(int i=0;i<W*PH;i++) k[i]=0xFF000000; cvb=k; flush(); cvb=o; return; } compose(); flush(); uncompose(); }
// ---------------------------------------------------------------- buttons
static void keymap(void){ FILE *f=fopen("/mnt/sdcard/frogui/keymap.txt","r"); char l[64],n[32]; int b; if(f){ while(fgets(l,sizeof l,f)) if(sscanf(l,"%31[^=]=%d",n,&b)==2) for(int i=0;i<K_N;i++) if(!strcmp(n,kname[i])&&b>=0&&b<32) kbit[i]=b; fclose(f); }
	key_t k=ftok("/tmp/joy_key",'a'); if(k==(key_t)-1) return; int id=shmget(k,4,0666); if(id<0) return; void *p=shmat(id,0,0); if(p!=(void*)-1) joy=p; }
unsigned ui_held,ui_sel; int ui_heldms; static int64_t downat,repat; static bool first=true;
static unsigned keys(void){ unsigned o=0; if(tout){ for(int i=0;i<ntk;i++) if(tframe>=tk[i].f&&tframe<tk[i].f+tk[i].l) o|=tk[i].m; return o; } if(!joy) return 0; uint32_t in=*joy&0xFFFF; for(int i=0;i<K_N;i++) if(kbit[i]>=0&&(in>>kbit[i]&1)) o|=KB(i); return o; }
unsigned ui_raw(void){ return keys(); }
// ---------------------------------------------------------------- the console: volume, light, battery, power button
#include <sys/ipc.h>
#include <sys/msg.h>
#include <math.h>
struct UiSet uset={1,1,0,1380}; Bat bat; int ui_gain=65536; int (*ui_soft)(void); static bool sysok; static int volfd=-1,pmfd=-1,litfd=-1,litwas=-1,litnow=-1,mq=-1,pq=-1; static volatile uint8_t *gp; static int gdn=-1,gup=-1; static bool isplay;
static int ovk; static int64_t ovt; // the small sign that shows volume (1) or light (2)
static void setpath(char *o,size_t n){ snprintf(o,n,"%s/../settings.txt",ui_dir); }
void ui_saveset(void){ char p[400],b[160]; setpath(p,sizeof p); int n=sprintf(b,"status_bar=%d\nbattery_number=%d\nnight_level=%d\nbattery_full=%d\n",uset.bar,uset.num,uset.night,uset.full); file_write(p,b,n); }
static void loadset(void){ char p[400]; setpath(p,sizeof p); char *b=file_read(p,2000,0),*q; if(!b) return; if((q=strstr(b,"status_bar="))) uset.bar=atoi(q+11)!=0; if((q=strstr(b,"battery_number="))) uset.num=atoi(q+15)!=0; if((q=strstr(b,"night_level="))) uset.night=atoi(q+12); if((q=strstr(b,"battery_full="))) uset.full=atoi(q+13); if(uset.full<1300||uset.full>1500) uset.full=1380; free(b); }
static void say(int type,int val){ if(tout){ printf("MSG %x %d\n",type,val); return; } if(mq<0) return; struct { long t; int type,val; } m={1,type,val}; msgsnd(mq,&m,8,IPC_NOWAIT); } // to the program that watches the buttons
static int queue(const char *p){ FILE *f=fopen(p,"a"); if(f) fclose(f); key_t k=ftok(p,'k'); return k==(key_t)-1?-1:msgget(k,IPC_CREAT|0666); }
static int dtnum(const char *n){ char p[100]; snprintf(p,sizeof p,"/proc/device-tree/panel/%s",n); size_t l; char *b=file_read(p,64,&l); int v=-1; if(b&&l>=4) v=(uint8_t)b[0]<<24|(uint8_t)b[1]<<16|(uint8_t)b[2]<<8|(uint8_t)b[3]; free(b); return v; }
// volume: 0 = silent, then night levels (made quieter by the app, console at 1), then the console's own levels
static const signed char nightdb[]={-44,-38,-32,-26,-21,-16,-11,-6}; static const uint8_t hwl[]={1,2,3,4,5,6,8,10,12,15,18,22,26,30,35,40,45,50,55,60,65,70,75,80,85,90,95,100};
#define NNI 8
#define NVOL (1+NNI+(int)sizeof hwl)
static int vol=-1; static int hwof(int i){ return i<=0?0:i<=NNI?1:hwl[i-1-NNI]; } static bool canbesoft(void){ return ui_soft&&ui_soft(); }
static int hwget(void){ uint8_t v=0; if(volfd<0||ioctl(volfd,0x4001080c,&v)<0) return -1; return v>100?100:v; }
static struct { uint16_t node,off; uint32_t size; void *p; } pmr; static void pmput(uint8_t v){ if(pmfd<0) return; pmr.node=3; pmr.off=0; pmr.size=1; uint8_t o=255; pmr.p=&o; if(ioctl(pmfd,0x400c2602,&pmr)>=0&&o==v) return; pmr.node=3; pmr.off=0; pmr.size=1; pmr.p=&v; ioctl(pmfd,0x800c2603,&pmr); }
static int hwlast=-1,pmdue=-1; static int64_t pmat; static void setvol(int i){ if(i<0) i=0; if(i>=NVOL) i=NVOL-1; vol=i; ui_gain=i>=1&&i<=NNI?(int)(65536*pow(10,nightdb[i-1]/20.0)):65536; int h=hwof(i); if(volfd>=0&&h!=hwlast){ uint8_t b=h; ioctl(volfd,0x8001080b,&b); } if(tout&&h!=hwlast) printf("VOLUME %d gain %d\n",h,ui_gain); hwlast=h; pmdue=h; pmat=now_ms()+1500; int ni=i>=1&&i<=NNI?i:0; if(ni!=uset.night){ uset.night=ni; } }
static int nearest(int h){ if(h<=0) return 0; if(h==1&&uset.night>=1&&uset.night<=NNI) return uset.night; int b=1+NNI; for(int i=1+NNI;i<NVOL;i++) if(abs(hwof(i)-h)<abs(hwof(b)-h)) b=i; return b; }
void ui_volstep(int d){ if(vol<0) return; int i=vol+d; if(i>=1&&i<=NNI&&!canbesoft()) i=d<0?0:NNI+1; setvol(i); ovk=1; ovt=now_ms()+1500; }
const char *ui_volname(void){ static char b[24]; if(vol<0) return "?"; if(!vol) return "Silent"; if(vol<=NNI) sprintf(b,"Night %d",vol); else sprintf(b,"%d",hwof(vol)); return b; }
static const uint8_t lits[]={6,10,16,23,32,43,60,80,105,135,170,210,255}; static void litset(int v){ if(litfd>=0){ write(litfd,&v,4); } if(tout) printf("LIGHT %d\n",v); }
void ui_brightstep(int d){ if(litnow<0) return; int k=0; for(int i=0;i<13;i++) if(abs(lits[i]-litnow)<abs(lits[k]-litnow)) k=i; k+=d; if(k<0) k=0; if(k>12) k=12; litnow=lits[k]; litset(litnow); ovk=2; ovt=now_ms()+1500; }
static bool offwait; static int offseen; // after "screen off" the button must be let go first, and one wrong reading must not wake the screen
void ui_screen(bool on){ if(on==!ui_isoff) return; if(!on){ offwait=true; offseen=0; if(litnow<=0&&litfd>=0) litnow=litwas=100; } if(on){ ui_isoff=false; blackdone=false; alldirty=true; ui_present(); if(litnow>=0) litset(litnow); unlink("/tmp/tfm_light"); } else { if(litnow>0){ char b[16]; int n=sprintf(b,"%d",litwas); file_write("/tmp/tfm_light",b,n); } ui_isoff=true; blackdone=false; ui_present(); if(litnow>0) litset(0); } if(tout) printf("SCREEN %s\n",on?"on":"off"); }
static bool want,hold; static void playset(void); void ui_playing(bool on){ want=on; playset(); } void ui_awake(bool on){ hold=on; playset(); } bool ui_isplaying(void){ return want; }
static void playset(void){ bool on=want||hold; if(on==isplay||!sysok) return; isplay=on; say(on?0x102:0x103,0); say(on?0x10b:0x10c,0); }
static bool isdim; void ui_dim(bool on){ if(on==isdim||litnow<=0) return; isdim=on; if(on){ char b[16]; int n=sprintf(b,"%d",litwas); file_write("/tmp/tfm_light",b,n); } else if(!ui_isoff) unlink("/tmp/tfm_light"); if(!ui_isoff) litset(on&&litnow>lits[0]?lits[0]:litnow); }
Chg chg; bool ui_nocard; const char *ui_chgfile(void){ static char p[400]; if(!p[0]) snprintf(p,sizeof p,"%s/../charge.txt",ui_dir); return p; }
// battery: the console only knows a voltage, the per cent are worked out from it
int bat_scale(int mv){ return chg_scale(mv,uset.full); }
static int bfd=-1,cfd=-1; static char bpath[64]="/dev/check_adc1",cpath[64]="/dev/check_adc5"; static double bavg; static void dtstr(const char *n,char *o){ char p[100]; snprintf(p,sizeof p,"/proc/device-tree/panel/%s",n); size_t l; char *b=file_read(p,60,&l); if(b&&l>5&&!strncmp(b,"/dev/",5)) snprintf(o,64,"%s",b); free(b); }
static int adc(int fd){ uint8_t v=0; if(fd<0) return -1; lseek(fd,0,SEEK_SET); return read(fd,&v,1)==1?v:-1; }
static bool batread(void){ static int fake[2]={-1,-1}; static bool f; if(tout&&!f){ f=true; char *e=getenv("TFM_BAT"); if(e) sscanf(e,"%d %d",fake,fake+1); else fake[0]=158,fake[1]=0; } if(tout){ static char *ff; static bool g; if(!g){ g=true; ff=getenv("TFM_BATF"); } char *b=ff?file_read(ff,40,0):0; if(b) sscanf(b,"%d %d",fake,fake+1); free(b); } int r=tout?fake[0]:adc(bfd),c=tout?fake[1]:adc(cfd); if(r<=0){ bat.ok=false; return false; } double mv=r*1890/241.0; bool pl=c*1890/241>=400; if(!bat.ok||pl!=bat.plug) bavg=mv; else bavg+=(mv-bavg)*.12; int p=bat_scale((int)(bavg+.5)); Bat o=bat; bat.ok=true; bat.raw=r; bat.chg=c; bat.mv=(int)(bavg+.5); bat.plug=pl; int ph=chg.phase; chg_update(&chg,mv,pl,uset.full,ui_chgfile()); if(pl) bat.pct=(int)(chg.pct+.5); else if(!o.ok||pl!=o.plug||abs(p-o.pct)>=2||p==0||p==100) bat.pct=p; if(o.ok&&!ui_nocard){ int e=pl&&!o.plug?3:!pl&&o.plug?5:pl&&chg.phase==CH_FULL&&ph!=CH_FULL?4:0; if(e) ovk=e,ovt=now_ms()+(e==5?4000:8000); } if(o.ok&&!pl&&bat.pct<o.pct&&((bat.pct<=10&&o.pct>10)||(bat.pct<=5&&o.pct>5))) toast("The battery is low: about %d%%",bat.pct); return !o.ok||o.pct!=bat.pct||o.plug!=pl; }
static void sys_init(void){ loadset(); if(tout){ vol=nearest(30); hwlast=30; litnow=litwas=100; sysok=true; batread(); ui_full(false); return; }
	volfd=open("/dev/sndC0i2so",O_WRONLY); pmfd=open("/dev/persistentmem",O_RDWR); litfd=open("/dev/backlight",O_RDWR); if(litfd>=0){ int v=0; if(read(litfd,&v,4)==4&&v>0&&v<=255) litnow=litwas=v; else { char *b=file_read("/tmp/tfm_light",16,0); if(b&&atoi(b)>0) litnow=litwas=atoi(b); free(b); if(litnow>0) litset(litnow); } unlink("/tmp/tfm_light"); }
	dtstr("adc-bat-level",bpath); dtstr("adc-bat-charging",cpath); bfd=open(bpath,O_RDWR); if(bfd<0) bfd=open(bpath,O_RDONLY); cfd=open(cpath,O_RDWR); if(cfd<0) cfd=open(cpath,O_RDONLY);
	int h=hwget(); if(h>=0){ vol=nearest(h); hwlast=h; if(vol>=1&&vol<=NNI) ui_gain=(int)(65536*pow(10,nightdb[vol-1]/20.0)); } if(!access("/usr/bin/cubevol",F_OK)){ mq=queue("/tmp/process_msg"); pq=queue("/tmp/cube_process_msg"); }
	gdn=dtnum("key-volume-down"); gup=dtnum("key-volume-up"); if(gdn>=0&&gdn<128&&gup>=0&&gup<128&&mq>=0&&volfd>=0&&vol>=0){ int m=open("/dev/mem",O_RDONLY|O_SYNC); if(m>=0){ void *p=mmap(0,4096,PROT_READ,MAP_SHARED,m,0x18800000); if(p!=MAP_FAILED) gp=p; close(m); } } sysok=true; if(gp) say(0x100,0); batread(); ui_full(false); }
static void sys_done(void){ if(!sysok) return; clock_keep(true); hold=false; ui_dim(false); ui_playing(false); if(ui_isoff) ui_screen(true); if(gp) say(0x101,0); if(pmdue>=0) pmput(pmdue); if(litwas>=0&&litnow!=litwas) litset(litwas); ui_saveset(); sysok=false; }
__attribute__((constructor)) static void onrestore(int c,char **v){ if(c<2||strcmp(v[1],"--restore")) return; mq=queue("/tmp/process_msg"); say(0x101,0); say(0x103,0); say(0x10c,0); char *b=file_read("/tmp/tfm_light",16,0); if(b&&atoi(b)>0){ litfd=open("/dev/backlight",O_RDWR); litset(atoi(b)); unlink("/tmp/tfm_light"); } card_rw(); _exit(0); } // run.sh calls this in case the app was stopped the hard way
static bool gpio(int n){ static const short b[]={0x44,0xc4,0xe4,0x344}; return !(*(volatile uint32_t*)(gp+b[n/32]+12)>>(n%32)&1); }
static void batlog(int64_t t){ static int64_t at; static unsigned boot; if(t<at||!bat.ok) return; at=t+600000; if(!boot){ char *b=file_read("/proc/sys/kernel/random/boot_id",64,0); boot=b?hash32(b)|1:1; free(b); } char p[400]; snprintf(p,sizeof p,"%s/../battery.csv",ui_dir); FILE *f=fopen(p,"a"); if(f){ struct timespec u; clock_gettime(CLOCK_MONOTONIC,&u); fprintf(f,"%u,%ld,%ld,%d,%d,%d\n",boot,(long)u.tv_sec,(long)time(0),bat.mv,bat.pct,bat.plug); fclose(f); } } // every 10 minutes, for Battery Care
static void sysrun(int64_t t){ static int64_t bt,vt,ht; static int vk; static char lc[8]; bool draw=false;
	if(gp){ int k=gpio(gdn)?-1:gpio(gup)?1:0; if(gpio(gdn)&&gpio(gup)) k=0; if(k&&k!=vk){ ui_volstep(k); vt=t+420; } else if(k&&t>=vt){ ui_volstep(k); vt=t+130; } vk=k; }
	if(pq>=0){ struct { long t; int type,val,x[14]; } m; while(msgrcv(pq,&m,sizeof m-sizeof(long),0,IPC_NOWAIT|MSG_NOERROR)>=0){ if(m.type==0x10d&&isplay) ui_screen(ui_isoff); if(m.type==0x10a){ ui_screen(true); alldirty=true; draw=true; } } }
	if(pmdue>=0&&t>=pmat){ pmput(pmdue); pmdue=-1; } if(volfd>=0&&vol>=0&&t>=ht){ ht=t+2000; int h=hwget(); if(h>=0&&h!=hwlast&&pmdue<0){ hwlast=h; vol=nearest(h); ui_gain=65536; } } // the headphone plug changes it too
	static int ov; int o=ovk&&t<ovt?ovk*1000+(ovk>2?0:ovk==1?vol:litnow):0; if(o!=ov){ ov=o; draw=true; } if(t>=bt){ bt=t+2000; batlog(t); if(batread()&&ui_bar) draw=true; char c[16]; fmt_clock(c); if(strcmp(c,lc)){ snprintf(lc,8,"%s",c); if(ui_bar) draw=true; } } if(draw&&!ui_isoff) ui_present(); }
void ui_eat(void){ first=true; } 
unsigned ui_poll(void){ alarm_tick(); static int64_t next; int64_t t=now_ms(); int step=ui_isoff?66:33; if(next>t&&next-t<200) usleep((next-t)*1000); t=now_ms(); static int64_t lastt; if(lastt&&t-lastt>150&&repat<t+250) repat=t+250; lastt=t; /* a slow picture must not look like a button held down */ next=(next+step>t?next:t)+step; tframe+=step/33;
	static unsigned eaten,old,sold; static bool son,sused; static int64_t sat,srep; if(ui_tick) ui_tick(); sysrun(t); unsigned k=keys(); ui_sel=0; if(first){ eaten=k; first=false; } eaten&=k; if((k&(KB(K_START)|KB(K_SELECT)))==(KB(K_START)|KB(K_SELECT))&&!(eaten&KB(K_SELECT))){ ui_quit=1; return 0; }
	if(ui_isoff){ static int64_t dark; if(t>=dark||dark>t+2000){ dark=t+2000; if(litnow>0&&litfd>=0) litset(0); } son=false; offseen=offwait?(k?0:offseen+1):(k?offseen+1:0); if(offwait){ if(offseen>=2) offwait=false,offseen=0; } else if(offseen>=2){ offseen=0; eaten=k; ui_screen(true); } old=ui_held=0; ui_heldms=0; return 0; }
	unsigned r=k&~eaten,out=0; const unsigned D=KB(K_UP)|KB(K_DOWN)|KB(K_LEFT)|KB(K_RIGHT);
	if(r&KB(K_SELECT)){ if(!son){ son=true; sused=false; sat=t; sold=(old|KB(K_SELECT))&r; } unsigned n=r&~sold; if(n) srep=t+420; else if((r&D)&&sused&&t>=srep){ n=r&D; srep=t+130; } sold=r; old=ui_held=0; ui_heldms=0; if(n){ sused=true; if(n&KB(K_UP)) ui_volstep(1); if(n&KB(K_DOWN)) ui_volstep(-1); if(n&KB(K_RIGHT)) ui_brightstep(1); if(n&KB(K_LEFT)) ui_brightstep(-1); if(n&KB(K_X)){ ui_screen(false); return 0; } ui_sel=n&~(D|KB(K_X)); } return 0; }
	if(son){ son=false; eaten|=r; r=0; if(!sused&&t-sat<1500) out=KB(K_SELECT); } // SELECT alone counts when it is let go
	unsigned p=r&~old; if(r!=old){ if(p||!r){ downat=t; repat=t+380; } } old=ui_held=r; ui_heldms=r?(int)(t-downat):0;
	unsigned d=r&(D|KB(K_L1)|KB(K_R1)); if(!p&&d&&t>=repat){ p=d; repat=t+(ui_heldms>1500?50:95); } return p|out; }
// ---------------------------------------------------------------- drawing
static int cx0,cy0,cx1,cy1; void clip(int x,int y,int w,int h){ cx0=x<0?0:x; cy0=y<0?0:y; cx1=x+w>W?W:x+w; cy1=y+h>H?H:y+h; } void noclip(void){ clip(0,0,W,H); }
static inline void px(uint32_t *d,uint32_t c,uint32_t a){ if(a>=255){ *d=0xFF000000|(c&0xFFFFFF); return; } if(!a) return; uint32_t p=*d,da=p>>24; if(da==255){ uint32_t ia=255-a,rb=(c&0xFF00FF)*a+(p&0xFF00FF)*ia,g=(c&0xFF00)*a+(p&0xFF00)*ia; rb=(rb+0x800080+((rb>>8)&0xFF00FF))>>8; g=(g+0x8000+((g>>8)&0xFF00))>>8; *d=0xFF000000|(rb&0xFF00FF)|(g&0xFF00); return; }
	uint32_t oa=a+da*(255-a)/255; if(!oa){ *d=0; return; } uint32_t wb=da*(255-a)/255; uint32_t r=((c>>16&255)*a+(p>>16&255)*wb)/oa,g=((c>>8&255)*a+(p>>8&255)*wb)/oa,b=((c&255)*a+(p&255)*wb)/oa; *d=oa<<24|r<<16|g<<8|b; }
void clr(uint32_t c){ for(int i=0;i<W*H;i++) cv[i]=c; }
void box(int x,int y,int w,int h,uint32_t c){ int x1=x+w,y1=y+h; if(x<cx0) x=cx0; if(y<cy0) y=cy0; if(x1>cx1) x1=cx1; if(y1>cy1) y1=cy1; uint32_t a=c>>24; for(;y<y1;y++) for(int i=x;i<x1;i++) px(cv+y*W+i,c,a); }
static int cover(int dx,int dy,int r){ int d=dx*dx+dy*dy; if(d<=(r-1)*(r-1)) return 255; if(d>=(r+1)*(r+1)) return 0; float f=r+.5f-sqrtf(d); return f<=0?0:f>=1?255:(int)(f*255); }
static int corner(int i,int j,int w,int h,int r){ int dx=i<r?r-i:i>=w-r?i-(w-r-1):0,dy=j<r?r-j:j>=h-r?j-(h-r-1):0; return dx&&dy?cover(dx,dy,r):255; }
void rbox(int x,int y,int w,int h,int r,uint32_t c){ if(r>w/2) r=w/2; if(r>h/2) r=h/2; uint32_t a=c>>24; for(int j=0;j<h;j++){ int yy=y+j; if(yy<cy0||yy>=cy1) continue; if(j>=r&&j<h-r){ box(x,yy,w,1,c); continue; } for(int i=0;i<w;i++){ int xx=x+i; if(xx<cx0||xx>=cx1) continue; px(cv+yy*W+xx,c,a*corner(i,j,w,h,r)/255); } } }
void rframe(int x,int y,int w,int h,int r,int t,uint32_t c){ uint32_t a=c>>24; for(int j=0;j<h;j++){ int yy=y+j; if(yy<cy0||yy>=cy1) continue; for(int i=0;i<w;i++){ if(j>=r&&j<h-r&&i==t) i=w-t; int xx=x+i; if(xx<cx0||xx>=cx1) continue; int o=corner(i,j,w,h,r),n=i>=t&&j>=t&&i<w-t&&j<h-t?corner(i-t,j-t,w-2*t,h-2*t,r>t?r-t:0):0; if(o>n) px(cv+yy*W+xx,c,a*(o-n)/255); } } }
void vgrad(int x,int y,int w,int h,uint32_t a,uint32_t b){ for(int j=0;j<h;j++){ uint32_t c=0; for(int s=0;s<32;s+=8) c|=((((a>>s&255)*(h-1-j)+(b>>s&255)*j)/(h>1?h-1:1))&255)<<s; box(x,y+j,w,1,c); } }
void img565(int x,int y,int w,int h,int r,const uint16_t *p,int pw,int ph){ if(!p||pw<1||ph<1) return; if(pw==w&&ph==h){ for(int j=0;j<h;j++){ int yy=y+j; if(yy<cy0||yy>=cy1) continue; for(int i=0;i<w;i++){ int xx=x+i; if(xx<cx0||xx>=cx1) continue; uint32_t q=p[j*pw+i],c=(q>>11)*255/31<<16|(q>>5&63)*255/63<<8|(q&31)*255/31; if((i<r||i>=w-r)&&(j<r||j>=h-r)) px(cv+yy*W+xx,c,corner(i,j,w,h,r)); else cv[yy*W+xx]=0xFF000000|c; } } return; } int sw=pw,sh=ph; if((long)pw*h>(long)ph*w) sw=ph*w/h; else sh=pw*h/w; if(sw<1) sw=1; if(sh<1) sh=1; int ox=(pw-sw)/2,oy=(ph-sh)/2;
	for(int j=0;j<h;j++){ int yy=y+j; if(yy<cy0||yy>=cy1) continue; int v=(int)((int64_t)j*(sh-1)*256/(h>1?h-1:1)),v0=v>>8,fy=v&255; const uint16_t *a=p+(oy+v0)*pw+ox,*b=v0+1<sh?a+pw:a; for(int i=0;i<w;i++){ int xx=x+i; if(xx<cx0||xx>=cx1) continue; int u=(int)((int64_t)i*(sw-1)*256/(w>1?w-1:1)),u0=u>>8,fx=u&255,u1=u0+1<sw?u0+1:u0;
		#define M4(s,m) (((((a[u0]>>s)&m)*(256-fx)+((a[u1]>>s)&m)*fx)*(256-fy)+(((b[u0]>>s)&m)*(256-fx)+((b[u1]>>s)&m)*fx)*fy)*255/m>>16)
		uint32_t c=(uint32_t)M4(11,31)<<16|(uint32_t)M4(5,63)<<8|(uint32_t)M4(0,31); px(cv+yy*W+xx,c,corner(i,j,w,h,r)); } } }
// ---------------------------------------------------------------- text
#define NF 6
static FT_Library ft; static FT_Face face[NF]; static hb_font_t *hbf[NF]; static int nf,fsize[NF];
typedef struct { uint32_t key; int gid; short w,h,l,t; uint8_t *b; } GL; static GL gl[4096]; static size_t glmem;
typedef struct { int f,gid,x,y,adv; } PG; typedef struct { uint32_t h; int size,n,w,rtl; PG *g; char *s; unsigned used; } RUN; static RUN runs[192]; static unsigned runclock;
static void addface(const char *p){ if(nf<NF&&!FT_New_Face(ft,p,0,&face[nf])){ FT_Set_Pixel_Sizes(face[nf],0,20); fsize[nf]=20; fz_hb_lock(ctx); hbf[nf]=hb_ft_font_create(face[nf],0); hb_ft_font_set_load_flags(hbf[nf],FT_LOAD_NO_HINTING); fz_hb_unlock(ctx); nf++; } }
static void setsize(int f,int s){ if(fsize[f]==s) return; FT_Set_Pixel_Sizes(face[f],0,s); fsize[f]=s; fz_hb_lock(ctx); hb_ft_font_changed(hbf[f]); fz_hb_unlock(ctx); }
static int fontfor(uint32_t c,int prev){ if(c<33&&prev>=0) return prev; if((c>=0x300&&c<0x370)||(c>=0x200b&&c<=0x200f)||(c>=0xfe00&&c<=0xfe0f)) if(prev>=0) return prev; for(int i=0;i<nf;i++) if(FT_Get_Char_Index(face[i],c)) return i; return 0; }
typedef struct { RUN *r; int size,x; struct { uint32_t *p; int n,lev; } fr[64]; int nfr; } BD;
static void bidicb(const uint32_t *f,size_t n,int lev,int scr,void *a){ BD *b=a; if(b->nfr<64){ b->fr[b->nfr].p=(uint32_t*)f; b->fr[b->nfr].n=n; b->fr[b->nfr++].lev=lev; } }
static void shape(BD *b,uint32_t *t,int n,int rtl){ // pieces of one direction, split where the font changes
	int st[64],fo[64],k=0; int pf=-1; for(int i=0;i<n;i++){ int f=fontfor(t[i],pf); if(f!=pf&&k<63){ st[k]=i; fo[k++]=f; pf=f; } } if(!k) return; st[k]=n;
	for(int q=0;q<k;q++){ int i=rtl?k-1-q:q,f=fo[i]; setsize(f,b->size); fz_hb_lock(ctx); hb_buffer_t *u=hb_buffer_create(); hb_buffer_add_utf32(u,t+st[i],st[i+1]-st[i],0,-1); hb_buffer_guess_segment_properties(u); hb_buffer_set_direction(u,rtl?HB_DIRECTION_RTL:HB_DIRECTION_LTR); hb_shape(hbf[f],u,0,0);
		unsigned m; hb_glyph_info_t *gi=hb_buffer_get_glyph_infos(u,&m); hb_glyph_position_t *gp=hb_buffer_get_glyph_positions(u,&m); RUN *r=b->r; r->g=realloc(r->g,(r->n+m+1)*sizeof(PG)); for(unsigned j=0;j<m;j++){ PG *g=&r->g[r->n++]; g->f=f; g->gid=gi[j].codepoint; g->x=(b->x+gp[j].x_offset)>>6; g->y=gp[j].y_offset>>6; g->adv=gp[j].x_advance; b->x+=gp[j].x_advance; }
		hb_buffer_destroy(u); fz_hb_unlock(ctx); } }
static int decode(const char *s,uint32_t *o,int max){ int n=0; while(*s&&n<max){ int r; s+=fz_chartorune(&r,s); if(r=='\t'||r=='\n'||r=='\r') r=' '; if(r==0x200e||r==0x200f||r==0x200b||r==0xfeff||(r>=0x202a&&r<=0x202e)||(r>=0x2066&&r<=0x2069)||(r>=0xfe00&&r<=0xfe0f)||r<32) continue; o[n++]=r; } return n; }
int txt_rtl(const char *s){ while(*s){ int r; s+=fz_chartorune(&r,s); int c=ucdn_get_bidi_class(r); if(c==UCDN_BIDI_CLASS_R||c==UCDN_BIDI_CLASS_AL) return 1; if(c==UCDN_BIDI_CLASS_L) return 0; } return 0; }
static RUN *getrun(const char *s,int size){ uint32_t h=hash32(s)*31+size; RUN *o=&runs[0]; runclock++; for(int i=0;i<192;i++){ if(runs[i].s&&runs[i].h==h&&runs[i].size==size&&!strcmp(runs[i].s,s)){ runs[i].used=runclock; return &runs[i]; } if(runs[i].used<o->used) o=&runs[i]; }
	free(o->s); free(o->g); memset(o,0,sizeof *o); o->h=h; o->size=size; o->s=strdup(s); o->used=runclock; static uint32_t t[1024]; int n=decode(s,t,1000); if(!n||!nf) return o; static BD b; memset(&b,0,sizeof b); b.r=o; b.size=size; int rtl=o->rtl=txt_rtl(s); fz_bidi_direction dir=rtl?FZ_BIDI_RTL:FZ_BIDI_LTR;
	fz_try(ctx) fz_bidi_fragment_text(ctx,t,n,&dir,bidicb,&b,0); fz_catch(ctx){ fz_ignore_error(ctx); b.nfr=1; b.fr[0].p=t; b.fr[0].n=n; b.fr[0].lev=0; }
	int ord[64],mx=0; for(int i=0;i<b.nfr;i++){ ord[i]=i; if(b.fr[i].lev>mx) mx=b.fr[i].lev; } for(int l=mx;l>=1;l--) for(int i=0;i<b.nfr;){ if(b.fr[ord[i]].lev<l){ i++; continue; } int j=i; while(j<b.nfr&&b.fr[ord[j]].lev>=l) j++; for(int p=i,q=j-1;p<q;p++,q--){ int z=ord[p]; ord[p]=ord[q]; ord[q]=z; } i=j; }
	for(int i=0;i<b.nfr;i++) shape(&b,b.fr[ord[i]].p,b.fr[ord[i]].n,b.fr[ord[i]].lev&1); o->w=(b.x+63)>>6; return o; }
static GL *glyph(int f,int gid,int size,int bold){ uint32_t key=(f+1)|size<<4|bold<<14; unsigned i=(gid*2654435761u^key*40503u)>>20; for(int k=0;k<8;k++){ GL *g=&gl[(i+k)&4095]; if(g->key==key&&g->gid==gid) return g; if(!g->key){ i=(i+k)&4095; break; } }
	if(glmem>3000000){ for(int k=0;k<4096;k++) free(gl[k].b); memset(gl,0,sizeof gl); glmem=0; } GL *g=&gl[i&4095]; if(g->key){ glmem-=g->w*g->h; free(g->b); } memset(g,0,sizeof *g); g->key=key; g->gid=gid; setsize(f,size);
	if(FT_Load_Glyph(face[f],gid,FT_LOAD_NO_HINTING|FT_LOAD_NO_BITMAP)) return g; if(bold&&face[f]->glyph->format==FT_GLYPH_FORMAT_OUTLINE) FT_Outline_Embolden(&face[f]->glyph->outline,size*64/26); if(FT_Render_Glyph(face[f]->glyph,FT_RENDER_MODE_NORMAL)) return g; FT_GlyphSlot s=face[f]->glyph;
	g->w=s->bitmap.width; g->h=s->bitmap.rows; g->l=s->bitmap_left; g->t=s->bitmap_top; if(g->w*g->h){ g->b=malloc(g->w*g->h); for(int y=0;y<g->h;y++) memcpy(g->b+y*g->w,s->bitmap.buffer+y*s->bitmap.pitch,g->w); glmem+=g->w*g->h; } return g; }
static void blit(GL *g,int x,int y,uint32_t c){ uint32_t a=c>>24; if(!g->b) return; for(int j=0;j<g->h;j++){ int yy=y+j; if(yy<cy0||yy>=cy1) continue; uint8_t *s=g->b+j*g->w; uint32_t *d=cv+yy*W; for(int i=0;i<g->w;i++) if(s[i]&&x+i>=cx0&&x+i<cx1) px(d+x+i,c,a==255?s[i]:s[i]*a/255); } }
static void drawrun(RUN *r,int x,int y,uint32_t c,int fl){ int b=(fl&T_BOLD)!=0,base=y+r->size*27/25; if(fl&T_OUTLINE){ static const signed char o[][2]={{-2,0},{2,0},{0,-2},{0,2},{-1,-2},{1,-2},{-1,2},{1,2},{-2,-1},{-2,1},{2,-1},{2,1},{2,3}}; for(int k=0;k<13;k++) for(int i=0;i<r->n;i++){ GL *g=glyph(r->g[i].f,r->g[i].gid,r->size,b); blit(g,x+r->g[i].x+g->l+o[k][0],base-r->g[i].y-g->t+o[k][1],0xFF000000); } }
	for(int i=0;i<r->n;i++){ GL *g=glyph(r->g[i].f,r->g[i].gid,r->size,b); blit(g,x+r->g[i].x+g->l,base-r->g[i].y-g->t,c); } }
int txtw(int size,const char *s,int fl){ return getrun(s,size)->w; }
int txt(int x,int y,int size,uint32_t c,const char *s,int maxw,int fl){ if(!s||!*s) return 0; if(!(c>>24)) c|=0xFF000000; RUN *r=getrun(s,size); if(maxw<=0) maxw=W; if((fl&T_AUTO)&&r->rtl) fl|=T_RIGHT; int w=r->w;
	if(w>maxw&&(fl&T_SCROLL)){ int gap=60,span=w+gap,o=(int)((now_ms()/22)%(span+90))-90; if(o<0) o=0; int a=cx0,b=cy0,e=cx1,d=cy1; clip(x>a?x:a,cy0,(x+maxw<e?x+maxw:e)-(x>a?x:a),d-b); if(r->rtl){ drawrun(r,x+maxw-w+o,y,c,fl); drawrun(r,x+maxw-w+o-span,y,c,fl); } else { drawrun(r,x-o,y,c,fl); drawrun(r,x-o+span,y,c,fl); } cx0=a; cy0=b; cx1=e; cy1=d; return maxw; }
	if(w>maxw&&!(fl&T_NOCUT)){ char *t=malloc(strlen(s)+8); int lo=0,n=strlen(s),hi=n; while(lo<hi){ int m=(lo+hi+1)/2,k=m; while(k>0&&(s[k]&0xC0)==0x80) k--; memcpy(t,s,k); strcpy(t+k,"…"); if(getrun(t,size)->w<=maxw) lo=m; else hi=m-1; } int k=lo; while(k>0&&(s[k]&0xC0)==0x80) k--; while(k>0&&s[k-1]==' ') k--; memcpy(t,s,k); strcpy(t+k,"…"); r=getrun(t,size); w=r->w; int xx=fl&T_CENTER?x+(maxw-w)/2:fl&T_RIGHT?x+maxw-w:x; drawrun(r,xx,y,c,fl); free(t); return w; }
	drawrun(r,fl&T_CENTER?x+(maxw-w)/2:fl&T_RIGHT?x+maxw-w:x,y,c,fl); return w; }
int txt_wrap(int x,int y,int size,uint32_t c,const char *s,int maxw,int maxl,int fl){ int n=0,lh=size*13/10; char *l=malloc(strlen(s)+2); while(*s&&n<maxl){ int e=0,last=0; while(s[e]&&s[e]!='\n'){ int k=e+1; while((s[k]&0xC0)==0x80) k++; memcpy(l,s,k); l[k]=0; if(getrun(l,size)->w>maxw&&e>0) break; e=k; if(s[e]==' '||!s[e]||s[e]=='\n') last=e; } if(s[e]&&s[e]!='\n'&&last>0) e=last; if(n==maxl-1&&s[e]){ int z=strcspn(s,"\n"); memcpy(l,s,z); l[z]=0; } else { memcpy(l,s,e); l[e]=0; } if(c) txt(x,y+n*lh,size,c,l,maxw,fl); n++; s+=e; while(*s==' ') s++; if(*s=='\n') s++; } free(l); return n*lh; }
// ---------------------------------------------------------------- icons, drawn with simple shapes
static void tri(float x0,float y0,float x1,float y1,float x2,float y2,uint32_t c){ float ax=fminf(x0,fminf(x1,x2)),bx=fmaxf(x0,fmaxf(x1,x2)),ay=fminf(y0,fminf(y1,y2)),by=fmaxf(y0,fmaxf(y1,y2)); float s=(x1-x0)*(y2-y0)-(x2-x0)*(y1-y0); if(s==0) return; uint32_t a=c>>24;
	for(int y=ay;y<=by;y++){ if(y<cy0||y>=cy1) continue; for(int x=ax;x<=bx;x++){ if(x<cx0||x>=cx1) continue; int n=0; for(int k=0;k<9;k++){ float px_=x+(k%3)/3.f+.17f,py=y+(k/3)/3.f+.17f; float w0=((x1-x0)*(py-y0)-(px_-x0)*(y1-y0))/s,w1=((x2-x1)*(py-y1)-(px_-x1)*(y2-y1))/s,w2=((x0-x2)*(py-y2)-(px_-x2)*(y0-y2))/s; if(w0>=0&&w1>=0&&w2>=0) n++; } if(n) px(cv+y*W+x,c,a*n/9); } } }
static void line(float x0,float y0,float x1,float y1,float t,uint32_t c){ float dx=x1-x0,dy=y1-y0,l=sqrtf(dx*dx+dy*dy); if(l<.01f) return; dx=dx/l*t/2; dy=dy/l*t/2; tri(x0-dy,y0+dx,x0+dy,y0-dx,x1+dy,y1-dx,c); tri(x0-dy,y0+dx,x1+dy,y1-dx,x1-dy,y1+dx,c); }
static void ring(int x,int y,int r,int t,uint32_t c){ rframe(x-r,y-r,2*r+1,2*r+1,r,t,c); }
void icon(int id,int x,int y,int s,uint32_t c){ float u=s/24.f; if(!(c>>24)) c|=0xFF000000; 
	#define X(v) (x+(v)*u)
	#define Y(v) (y+(v)*u)
	#define B(a,b,w,h) rbox(X(a),Y(b),(w)*u+.5f,(h)*u+.5f,1,c)
	switch(id){
	case I_PLAY: tri(X(6),Y(3),X(21),Y(12),X(6),Y(21),c); break;
	case I_PAUSE: B(5,3,5,18); B(14,3,5,18); break;
	case I_NEXT: tri(X(4),Y(4),X(16),Y(12),X(4),Y(20),c); B(17,4,3,16); break;
	case I_PREV: tri(X(20),Y(4),X(8),Y(12),X(20),Y(20),c); B(4,4,3,16); break;
	case I_SHUFFLE: line(X(2),Y(6),X(7),Y(6),2*u,c); line(X(7),Y(6),X(15),Y(18),2*u,c); line(X(2),Y(18),X(7),Y(18),2*u,c); line(X(7),Y(18),X(15),Y(6),2*u,c); tri(X(15),Y(2),X(22),Y(6),X(15),Y(10),c); tri(X(15),Y(14),X(22),Y(18),X(15),Y(22),c); break;
	case I_REPEAT: case I_REPEAT1: rframe(X(2),Y(6),20*u,13*u,5*u,2*u+.5f,c); tri(X(11),Y(2),X(18),Y(7),X(11),Y(12),c); if(id==I_REPEAT1) line(X(12),Y(11),X(12),Y(17),2.4f*u,c); break;
	case I_HEART: rbox(X(2),Y(4),11*u,10*u,5*u,c); rbox(X(11),Y(4),11*u,10*u,5*u,c); tri(X(2.8f),Y(11.5f),X(21.2f),Y(11.5f),X(12),Y(21.5f),c); break;
	case I_FILM: rframe(X(2),Y(4),20*u,16*u,2*u,2*u+.5f,c); for(int k=0;k<3;k++){ B(5,7+k*4,2,2); B(17,7+k*4,2,2); } break;
	case I_NOTE: B(8,4,2.4f,14); B(18,2,2.4f,14); tri(X(8),Y(4),X(20.4f),Y(1.5f),X(20.4f),Y(6),c); tri(X(8),Y(4),X(20.4f),Y(6),X(8),Y(8.5f),c); rbox(X(3),Y(15),8*u,6*u,3*u,c); rbox(X(13),Y(13),8*u,6*u,3*u,c); break;
	case I_LIST: for(int k=0;k<3;k++){ B(3,5+k*6,2.5f,2.5f); B(8,5+k*6,13,2.5f); } break;
	case I_FOLDER: rbox(X(2),Y(4),10*u,8*u,2*u,c); rbox(X(2),Y(7),20*u,13*u,2*u,c); break;
	case I_CLOCK: ring(X(12),Y(12),10*u,2*u+.5f,c); line(X(12),Y(6),X(12),Y(12.5f),2*u,c); line(X(12),Y(12),X(16.5f),Y(14.5f),2*u,c); break;
	case I_LOCK: rframe(X(7),Y(2),10*u,14*u,5*u,2.2f*u+.5f,c); rbox(X(4),Y(10),16*u,12*u,2*u,c); break;
	case I_CHECK: line(X(4),Y(12),X(10),Y(18),3*u,c); line(X(9.3f),Y(18),X(20),Y(6),3*u,c); break;
	case I_BOOK: rframe(X(2),Y(4),10.6f*u,16*u,2*u,2*u+.5f,c); rframe(X(11.4f),Y(4),10.6f*u,16*u,2*u,2*u+.5f,c); break;
	case I_MARK: B(6,3,12,12); tri(X(6),Y(14),X(12.5f),Y(14),X(6),Y(21),c); tri(X(18),Y(14),X(11.5f),Y(14),X(18),Y(21),c); break;
	case I_SUB: rframe(X(1),Y(5),22*u,14*u,3*u,2*u+.5f,c); B(5,13,9,2); B(16,13,3,2); B(5,9.5f,4,2); B(11,9.5f,8,2); break;
	case I_SEARCH: ring(X(10),Y(10),7*u,2.4f*u+.5f,c); line(X(15),Y(15),X(21),Y(21),3*u,c); break;
	case I_BACK: line(X(5),Y(12),X(20),Y(12),2.4f*u,c); line(X(5),Y(12),X(11),Y(6),2.4f*u,c); line(X(5),Y(12),X(11),Y(18),2.4f*u,c); break; } }
void bar(int x,int y,int w,int h,double f,uint32_t back,uint32_t c){ if(f<0||f!=f) f=0; if(f>1) f=1; rbox(x,y,w,h,h/2,back); int k=(int)(w*f+.5); if(k>0) rbox(x,y,k<h?h:k,h,h/2,c); }
char *fmt_time(int64_t ms,char *o){ if(ms<0) ms=0; int s=ms/1000; if(s>=3600) sprintf(o,"%d:%02d:%02d",s/3600,s/60%60,s%60); else sprintf(o,"%d:%02d",s/60,s%60); return o; }
int fmt_clock(char *o){ time_t t=time(0); struct tm m; localtime_r(&t,&m); return sprintf(o,"%02d:%02d",m.tm_hour,m.tm_min); }
void header(const char *const *t,int n,int sel){ box(0,0,W,46,RGB(C_BG)); int x=14; txt(x,13,15,C_DIM,"L1",0,0); x+=26; for(int i=0;i<n;i++){ int w=txtw(19,t[i],0); if(i==sel){ rbox(x,8,w+24,30,15,RGB(C_ACC)); txt(x+12,11,19,C_ONACC,t[i],0,T_BOLD); } else txt(x+12,11,19,C_DIM,t[i],0,0); x+=w+28; } txt(x+4,13,15,C_DIM,"R1",0,0); char b[16]; fmt_clock(b); if(x+80<W&&!ui_bar) txt(W-74,13,16,C_DIM,b,60,T_RIGHT); }
void hints(const char *s){ box(0,H-30,W,30,RGB(0x090C11)); int x=12; char k[16],l[64]; while(*s){ while(*s==' ') s++; int i=0; while(*s&&*s!=' '&&i<15) k[i++]=*s++; k[i]=0; if(*s) s++; i=0; while(*s&&!(s[0]==' '&&s[1]==' ')&&i<63) l[i++]=*s++; l[i]=0; if(!k[0]) break; int w=txtw(14,k,0)+12; if(w<20) w=20; rbox(x,H-25,w,20,10,RGB(C_CARD2)); txt(x,H-25,14,C_ACC,k,w,T_CENTER|T_BOLD); x+=w+5; x+=txt(x,H-26,15,C_DIM,l,0,0)+13; } }
static char tmsg[200]; int64_t toast_until; void toast(const char *f,...){ va_list a; va_start(a,f); vsnprintf(tmsg,sizeof tmsg,f,a); va_end(a); toast_until=now_ms()+2300; }
int toast_y=98; void toast_draw(void){ if(now_ms()>=toast_until) return; int w=txtw(18,tmsg,0); if(w>W-80) w=W-80; int x=(W-w)/2-18; rbox(x,H-toast_y,w+36,40,20,ARGB(245,C_ACC)); txt(x+18,H-toast_y+7,18,C_ONACC,tmsg,w,T_BOLD); }
// ---------------------------------------------------------------- status bar
static bool full_; void ui_full(bool on){ full_=on; int b=uset.bar&&!on?(PH/24<20?20:PH/24):0; ui_bar=b; H=PH-b; cv=cvb+b*W; noclip(); }
void bat_icon(int x,int y,int h,uint32_t c){ int w=h*2; c|=0xFF000000; uint32_t f=bat.plug?0x5BD68B:bat.pct<=10?0xFF5C5C:bat.pct<=20?0xFFB13D:c; rframe(x,y,w,h,2,1,c); box(x+w,y+h/3,2,h-2*(h/3),0xFF000000|c); if(!bat.ok) return; int k=(w-4)*bat.pct/100; if(k<1) k=1; box(x+2,y+2,k,h-4,0xFF000000|f); if(bat.plug){ float u=h/10.f; int m=x+w/2; tri(m+1*u,y-1*u,m-3.5f*u,y+6*u,m+.5f*u,y+5.5f*u,0xFFFFFFFF); tri(m-1*u,y+11*u,m+3.5f*u,y+4*u,m-.5f*u,y+4.5f*u,0xFFFFFFFF); } }
static uint32_t *uk; static int ux,uy,uw,uh; static void compose(void){ uint32_t *c=cv; int h=H; cv=cvb; H=PH; int a=cx0,b=cy0,d=cx1,e=cy1; noclip(); if(ui_bar){ int z=ui_bar,s=z*13/20; box(0,0,W,z,RGB(0x07090D)); char t[24]; fmt_clock(t); txt(10,(z-s)/2-2,s,C_TEXT,t,0,0); int x=W-10; if(bat.ok){ x-=s*2; bat_icon(x,(z-s*3/4)/2,s*3/4,0xC8D2DE); if(uset.num){ sprintf(t,"%d%%",bat.pct); x-=txtw(s,t,0)+6; txt(x,(z-s)/2-2,s,C_TEXT,t,0,0); } } if(vol==0||(vol>0&&vol<=NNI)){ const char *n=ui_volname(); x-=txtw(s,n,0)+14; txt(x,(z-s)/2-2,s,C_DIM,n,0,0); } }
	uw=0; if(ovk&&now_ms()<ovt){ uw=300; uh=44; ux=(W-uw)/2; uy=ui_bar+14; if(ovk>2){ uw=420; uh=72; ux=(W-uw)/2; } if(!uk) uk=malloc(420*72*4); for(int y=0;y<uh;y++) memcpy(uk+y*uw,cv+(uy+y)*W+ux,uw*4); rbox(ux,uy,uw,uh,22,RGB(C_CARD)); rframe(ux,uy,uw,uh,22,1,RGB(ovk>2?0x5BD68B:C_CARD2)); if(ovk>2){ char a[80],d[80]; bat_icon(ux+20,uy+22,28,0xC8D2DE); if(ovk==3){ sprintf(a,"Charging: %d%%",bat.pct); chg_text(&chg,d); } else if(ovk==4){ strcpy(a,"The battery is full"); strcpy(d,"You can pull the cable out"); } else { strcpy(a,"The cable is out"); sprintf(d,chg.lastfull?"The battery is full":"Charged to about %d%%",chg.lastpct); } txt(ux+96,uy+10,20,C_TEXT,a,uw-112,T_BOLD); txt(ux+96,uy+38,17,C_DIM,d,uw-112,0); goto carded; } char t[24]; double f; if(ovk==1){ snprintf(t,24,"%s",ui_volname()); f=(double)vol/(NVOL-1); } else { sprintf(t,"%d%%",litnow*100/255); f=litnow/255.0; } txt(ux+18,uy+11,16,C_DIM,ovk==1?"Volume":"Light",0,0); bar(ux+84,uy+18,130,8,f,RGB(C_CARD2),RGB(C_ACC)); txt(ux+uw-78,uy+11,16,C_TEXT,t,64,T_RIGHT|T_BOLD); carded:; } cx0=a; cy0=b; cx1=d; cy1=e; cv=c; H=h; }
static void uncompose(void){ for(int y=0;y<uh&&uw;y++) memcpy(cvb+(uy+y)*W+ux,uk+y*uw,uw*4); uw=0; }
// ---------------------------------------------------------------- menus
void m_reset(Menu *m,const char *t){ m->n=0; snprintf(m->title,sizeof m->title,"%s",t); }
MItem *m_add(Menu *m,int id,const char *l,const char *f,...){ if(m->n>=96) return &m->it[95]; MItem *i=&m->it[m->n++]; memset(i,0,sizeof *i); i->id=id; i->head=id<0; snprintf(i->label,sizeof i->label,"%s",l); if(f){ va_list a; va_start(a,f); vsnprintf(i->val,sizeof i->val,f,a); va_end(a); } return i; }
static int step(Menu *m,int d){ int s=m->sel,k=0; do{ s=(s+d+m->n)%m->n; }while(m->it[s].head&&++k<m->n); return s; }
static uint32_t *bgc; static void bgkeep(void (*bg)(void),uint32_t dim){ if(!bgc) bgc=malloc(W*PH*4); noclip(); if(bg) bg(); else clr(RGB(C_BG)); box(0,0,W,H,dim); memcpy(bgc,cv,W*H*4); } static void bgput(void){ noclip(); memcpy(cv,bgc,W*H*4); }
int m_run(Menu *m,void (*bg)(void),int *dir){ if(!m->n) return -1; bgkeep(bg,0x90000000); bool nd=true; int64_t ld=0; if(m->sel>=m->n) m->sel=m->n-1; if(m->sel<0) m->sel=0; if(m->it[m->sel].head) m->sel=step(m,1); int rh=36,w=W*3/4; if(w<440) w=440; int vis=(H-70-24)/rh; int h=(m->n<vis?m->n:vis)*rh+62,x=(W-w)/2,y=(H-h)/2; int top=m->sel-vis/2;
	for(;;){ unsigned k=ui_poll(); if(ui_quit) return -1; if(k&KB(K_B)) return -1; if(k&KB(K_A)){ if(dir) *dir=0; return m->it[m->sel].id; } if(k&(KB(K_LEFT)|KB(K_RIGHT))){ if(m->it[m->sel].val[0]&&dir){ *dir=k&KB(K_LEFT)?-1:1; return m->it[m->sel].id; } else if(m->n>vis) for(int i=0;i<vis-1;i++) if((k&KB(K_LEFT))?m->sel>0:m->sel<m->n-1) m->sel=step(m,k&KB(K_LEFT)?-1:1); } if(k&KB(K_UP)) m->sel=step(m,-1); if(k&KB(K_DOWN)) m->sel=step(m,1);
		if(m->sel<top+1) top=m->sel-1; if(m->sel>top+vis-2) top=m->sel-vis+2; if(top>m->n-vis) top=m->n-vis; if(top<0) top=0;
		if(!k&&!nd&&now_ms()-ld<400) continue; nd=false; ld=now_ms(); bgput(); rbox(x,y,w,h,18,ARGB(250,C_CARD)); txt(x+22,y+13,21,C_TEXT,m->title,w-44,T_BOLD|T_AUTO); clip(x,y+50,w,h-60);
		for(int i=top;i<m->n&&i<top+vis;i++){ MItem *t=&m->it[i]; int yy=y+50+(i-top)*rh; if(t->head){ txt(x+22,yy+10,15,C_ACC,t->label,w-44,T_BOLD); continue; } bool s=i==m->sel; if(s) rbox(x+8,yy,w-16,rh-2,10,RGB(C_ACC)); uint32_t c=s?C_ONACC:C_TEXT; int vw=0; if(t->val[0]){ char v[80]; bool lo=false,up=false; for(char *z=t->val;*z;z++){ if(*z>='a'&&*z<='z') lo=true; if(*z>='A'&&*z<='Z') up=true; } snprintf(v,sizeof v,s&&dir&&(lo||!up)?"‹ %s ›":"%s",t->val); vw=txtw(18,v,0); if(vw>w/2) vw=w/2; txt(x+w-22-vw,yy+6,18,s?C_ONACC:C_DIM,v,vw,0); vw+=14; } txt(x+22,yy+5,19,c,t->label,w-44-vw,(s?T_BOLD:0)|T_AUTO); }
		noclip(); if(m->n>vis){ int sh=(h-70)*vis/m->n; rbox(x+w-6,y+52+(h-70-sh)*top/(m->n-vis),3,sh,1,RGB(C_DIM)); } toast_draw(); ui_present(); } }
static int textbox(const char *t,const char *b,void (*bg)(void),bool ask){ bgkeep(bg,0x90000000); int w=W*13/16,x=(W-w)/2,tw=w-48,sel=0,off=0; int th=*b?txt_wrap(0,0,17,0,b,tw,99,0):0,mx=H-60-60-(ask?50:36),vh=th<mx?th:mx,h=58+vh+(ask?64:46),y=(H-h)/2; bool nd=true; for(;;){ unsigned k=ui_poll(); if(ui_quit||k&KB(K_B)) return 0; if(k&KB(K_A)) return ask?sel:1; if(ask&&k&(KB(K_LEFT)|KB(K_RIGHT))) sel=k&KB(K_RIGHT)?1:0; if(k&(KB(K_UP)|KB(K_DOWN))){ if(th>vh){ off+=k&KB(K_DOWN)?44:-44; if(off>th-vh) off=th-vh; if(off<0) off=0; } else if(ask) sel=!sel; } if(!k&&!nd&&toast_until+100<now_ms()) continue; nd=false; bgput(); rbox(x,y,w,h,18,RGB(C_CARD)); txt(x+24,y+14,21,C_TEXT,t,w-48,T_BOLD|T_AUTO); clip(x,y+52,w,vh+4); if(th) txt_wrap(x+24,y+52-off,17,C_TEXT,b,tw,99,0); noclip(); if(th>vh){ int sh=vh*vh/th; rbox(x+w-10,y+52+(vh-sh)*off/(th-vh),4,sh,2,RGB(C_DIM)); }
	if(ask) for(int i=0;i<2;i++){ int bw=(w-64)/2,bx=x+24+i*(bw+16); rbox(bx,y+h-50,bw,36,12,RGB(i==sel?C_ACC:C_CARD2)); txt(bx,y+h-46,19,i==sel?C_ONACC:C_TEXT,i?"Yes":"No",bw,T_CENTER|T_BOLD); } else txt(x+24,y+h-32,15,C_DIM,th>vh?"Up / Down: read on      B: back":"B: back",w-48,0); toast_draw(); ui_present(); } }
bool ui_confirm(const char *t,const char *b,void (*bg)(void)){ return textbox(t,b,bg,true)==1; } void ui_info(const char *t,const char *b,void (*bg)(void)){ textbox(t,b,bg,false); }
int kb_page; bool ui_keyboard(const char *title,char *buf,size_t n,void (*bg)(void)){ static const char *rows[4][5]={{"1234567890","qwertyuiop","asdfghjkl'","zxcvbnm,.-","⇧ع#␣⌫✓"},{"1234567890","QWERTYUIOP","ASDFGHJKL'","ZXCVBNM,.-","⇧ع#␣⌫✓"},{"١٢٣٤٥٦٧٨٩٠","ضصثقفغعهخح","شسيبلاتنمك","ئءؤرىةوزظط","⇧ع#␣⌫✓"},{"1234567890","+-*/=^().,","xyzeπ√²³!%","_&@#;'~$[]","⇧ع#␣⌫✓"}}; static const char *per="جچدذپگژکیآ"; int sh=kb_page,r=kb_page?0:1,c=0; char p[256]; snprintf(p,sizeof p,"%s",buf); bgkeep(bg,0xA0000000); bool nd=true;
	for(;;){ unsigned k=ui_poll(); if(ui_quit) return false; int nr=sh==2?6:5; const char *rw[6]; for(int i=0;i<4;i++) rw[i]=rows[sh][i]; if(sh==2) rw[4]=per; rw[nr-1]=rows[sh][4]; int len=fz_utflen(rw[r]);
		if(k&KB(K_UP)){ int o=len; r=(r+nr-1)%nr; len=fz_utflen(rw[r]); c=c*len/o; } if(k&KB(K_DOWN)){ int o=len; r=(r+1)%nr; len=fz_utflen(rw[r]); c=c*len/o; } if(k&KB(K_LEFT)) c=(c+len-1)%len; if(k&KB(K_RIGHT)) c=(c+1)%len; size_t l=strlen(p);
		#define DEL { while(l>0&&(p[l-1]&0xC0)==0x80) l--; if(l>0) l--; p[l]=0; }
		if(k&KB(K_B)){ if(!l) return false; DEL } if(k&KB(K_X)) DEL if(k&KB(K_Y)&&l+2<sizeof p){ p[l]=' '; p[l+1]=0; } if(k&KB(K_L1)) sh=sh==1?0:1; if(k&KB(K_R1)){ sh=sh==2?0:2; } if(k&KB(K_L2)) sh=sh==3?0:3; if(k&(KB(K_L1)|KB(K_R1)|KB(K_L2))){ r=1; c=0; nd=true; continue; } if(k&KB(K_START)){ snprintf(buf,n,"%s",p); return true; }
		if(k&KB(K_A)){ if(r==nr-1){ if(c==0) sh=sh==1?0:1,r=1; else if(c==1) sh=sh==2?0:2,r=1,c=0; else if(c==2) sh=sh==3?0:3,r=1,c=0; else if(c==3){ if(l+2<sizeof p){ p[l]=' '; p[l+1]=0; } } else if(c==4) DEL else if(c==5){ snprintf(buf,n,"%s",p); return true; } if(r==1){ nd=true; continue; } } else { const char *s=rw[r]; int u; for(int i=0;i<c;i++) s+=fz_chartorune(&u,s); int m=fz_chartorune(&u,s); if(l+m+1<sizeof p&&l+m+1<n){ memcpy(p+l,s,m); p[l+m]=0; } } }
		if(!k&&!nd) continue; nd=false; bgput(); int kw=54,kh=44,x=(W-10*kw)/2,y=H-nr*kh-44; rbox(x-14,y-112,10*kw+28,nr*kh+122,18,RGB(C_CARD)); txt(x,y-102,18,C_DIM,title,10*kw,T_AUTO); rbox(x,y-68,10*kw,50,12,RGB(C_BG)); char q[260]; snprintf(q,sizeof q,"%s|",p); txt(x+14,y-60,24,C_TEXT,q,10*kw-28,T_AUTO);
		for(int i=0;i<nr;i++){ const char *s=rw[i]; int m=fz_utflen(s),w=10*kw/m; for(int j=0;j<m;j++){ int u; char g[24]; int z=fz_chartorune(&u,s); memcpy(g,s,z); g[z]=0; s+=z; bool on=i==r&&j==c; const char *lab=g; if(i==nr-1){ static const char *nm[]={"Shift","عربي","+ = ( )","Space","Delete","Done"}; lab=nm[j]; } rbox(x+j*w+2,y+i*kh+2,w-4,kh-4,9,RGB(on?C_ACC:C_CARD2)); txt(x+j*w+2,y+i*kh+(i==nr-1?11:7),i==nr-1?17:23,on?C_ONACC:C_TEXT,lab,w-4,T_CENTER); } } hints("A Type  X Delete  Y Space  L1 Shift  L2 + = ( )  R1 Arabic  START Done"); ui_present(); } }
// letters in columns of the same width, for the editor
static int mono=-1; bool ui_monofont(const char *p){ int k=nf; if(nf==NF) k=--nf; addface(p); if(nf>k) mono=k; return mono>=0; }
int cpcols(uint32_t c){ if((c>=0x300&&c<0x370)||(c>=0x200b&&c<=0x200f)||(c>=0xfe00&&c<=0xfe0f)||c==0xfeff) return 0; return (c>=0x1100&&c<0x1160)||(c>=0x2e80&&c<0xa4d0)||(c>=0xac00&&c<0xd7a4)||(c>=0xf900&&c<0xfb00)||(c>=0xfe30&&c<0xfe70)||(c>=0xff00&&c<0xff61)||c>=0x1f300?2:1; }
void txt_cell(int x,int y,int size,uint32_t c,uint32_t cp,int cw,bool bold){ if(cp<=32) return; int f=mono>=0&&FT_Get_Char_Index(face[mono],cp)?mono:fontfor(cp,-1); GL *g=glyph(f,FT_Get_Char_Index(face[f],cp),size,bold); blit(g,x+(f==mono||!cw?0:0)+g->l,y+size*27/25-g->t,0xFF000000|c); }
int64_t ui_time(const char *title,int64_t ms,int64_t max,void (*bg)(void)){ int s=ms/1000,f=1; static const int st[4]={3600,60,10,1}; bgkeep(bg,0x90000000); bool nd=true; for(;;){ unsigned k=ui_poll(); if(ui_quit||k&KB(K_B)) return -1; if(k&KB(K_A)) return (int64_t)s*1000; if(k&KB(K_LEFT)&&f>0) f--; if(k&KB(K_RIGHT)&&f<3) f++; if(k&KB(K_UP)) s+=st[f]; if(k&KB(K_DOWN)) s-=st[f]; if(s>max/1000) s=max/1000; if(s<0) s=0;
		if(!k&&!nd) continue; nd=false; bgput(); int w=400,h=170,x=(W-w)/2,y=(H-h)/2; rbox(x,y,w,h,18,RGB(C_CARD)); txt(x,y+14,20,C_TEXT,title,w,T_CENTER|T_BOLD); char b[3][8]; sprintf(b[0],"%d",s/3600); sprintf(b[1],"%02d",s/60%60); sprintf(b[2],"%02d",s%60); int xs[3]={x+60,x+160,x+260}; for(int i=0;i<3;i++){ bool on=(i==0&&f==0)||(i==1&&f==1)||(i==2&&f>=2); rbox(xs[i],y+56,80,60,12,RGB(on?C_ACC:C_CARD2)); txt(xs[i],y+64,36,on?C_ONACC:C_TEXT,b[i],80,T_CENTER|T_BOLD); } char t[64],e[24]; sprintf(t,"of %s   step: %s",fmt_time(max,e),f==0?"1 hour":f==1?"1 minute":f==2?"10 seconds":"1 second"); txt(x,y+130,16,C_DIM,t,w,T_CENTER); ui_present(); } }
void ui_system(void (*bg)(void)){ static Menu m,h; m.sel=0; for(;;){ m_reset(&m,"Screen, sound and version"); m_add(&m,1,"Status bar at the top","%s",uset.bar?"On":"Off"); m_add(&m,2,"Battery in per cent","%s",uset.num?"On":"Off"); m_add(&m,3,"Volume","%s",ui_volname()); if(litnow>=0) m_add(&m,4,"Light of the screen","%d%%",litnow*100/255); m_add(&m,5,"Turn the screen off","SELECT + X"); m_add(&m,6,"Buttons for all apps",0); m_add(&m,7,"Version of the apps","%s",APPS_VERSION); int d=0,r=m_run(&m,bg,&d); if(r<0) break; int dd=d?d:1; if(r==1){ uset.bar=!uset.bar; ui_full(full_); } if(r==2) uset.num=!uset.num; if(r==3) ui_volstep(dd); if(r==4) ui_brightstep(dd); if(r==5&&!d){ ui_screen(false); break; } if(r==6){ h.sel=0; m_reset(&h,"In all apps"); m_add(&h,1,"Volume in small steps","SELECT + Up / Down"); m_add(&h,1,"Light of the screen","SELECT + Left / Right"); m_add(&h,1,"Screen off, the sound goes on","SELECT + X"); m_add(&h,1,"Screen on again","any button"); m_add(&h,1,"Close the app","START + SELECT"); m_run(&h,bg,0); } if(r==7) toast("Version %s",APPS_VERSION); } ui_saveset(); }
#include <ucontext.h>
static void onsegv(int s,siginfo_t *i,void *c){ ucontext_t *u=c; char b[400]; int n=sprintf(b,"CRASH sig %d addr %p pc %llx ra %llx stack",s,i->si_addr,(unsigned long long)u->uc_mcontext.pc,(unsigned long long)u->uc_mcontext.gregs[31]); unsigned *sp=(unsigned*)(uintptr_t)u->uc_mcontext.gregs[29]; for(int k=0,m=0;k<400&&m<14;k++) if(sp[k]>0x60000&&sp[k]<0x280000){ n+=sprintf(b+n," %x",sp[k]); m++; } b[n++]='\n'; write(1,b,n); _exit(139); }
bool ui_init(const char *dir,const char *fonts){ snprintf(ui_dir,sizeof ui_dir,"%s",dir); signal(SIGINT,onsig); signal(SIGTERM,onsig); signal(SIGHUP,onsig); signal(SIGPIPE,SIG_IGN); geometry(); char *e=getenv("TFM_TEST"); if(e){ struct sigaction sa={0}; sa.sa_sigaction=onsegv; sa.sa_flags=SA_SIGINFO; sigaction(SIGSEGV,&sa,0); sigaction(SIGBUS,&sa,0); tout=fopen("/dev/ttyS1","wb"); tevery=atoi(e); while((e=strchr(e,' '))){ e++; if(sscanf(e,"%d:%x:%d",&tk[ntk].f,(unsigned*)&tk[ntk].m,&tk[ntk].l)==3&&ntk<255) ntk++; } }
	else { fbopen(); keymap(); } PH=H; cvb=cv=calloc(W*PH,4); shadow=calloc(W*PH,4); ctx=fz_new_context(0,0,16<<20); if(!cv||!shadow||!ctx) return false; noclip(); sys_init(); FT_Init_FreeType(&ft); static const char *n[]={"NotoSans-Regular.otf","NotoNaskhArabic-Regular.otf","DroidSansFallback.ttf"}; char p[400]; for(int i=0;i<3;i++){ snprintf(p,sizeof p,"%s/%s",fonts,n[i]); addface(p); } if(!nf) addface("/mnt/sdcard/cubegm/Tahoma.ttf"); addface("/mnt/sdcard/frogui/fonts/TreeFrogUnicode.ttf"); return nf>0&&(tout||fbm); }
void ui_close(void){ sys_done(); card_rw(); if(fbm){ memset(fbm,0,fbl); munmap(fbm,fbl); } if(fbfd>=0) close(fbfd); if(tout) fclose(tout); if(joy) shmdt((void*)joy); }
