// Screen, buttons, text and menus shared by the media player and the PDF reader
#include "ui.h"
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
int W=640,H=480; uint32_t *cv; static uint32_t *shadow; static bool alldirty=true,black;
uint32_t C_BG=0x0D1117,C_CARD=0x1A212C,C_CARD2=0x27313F,C_TEXT=0xF2F5F9,C_DIM=0x9AA7B8,C_ACC=0x2DD4A7,C_ONACC=0x06231B;
fz_context *ctx; volatile int ui_quit; char ui_dir[256]; void (*ui_tick)(void);
static int rot,fbfd=-1,fw,fh,fpitch,fbpp; static uint8_t *fbm; static size_t fbl; static struct fb_var_screeninfo vi;
static FILE *tout; static int tframe,tevery,tnext; static struct{int f,m,l;} tk[256]; static int ntk;
static volatile uint32_t *joy; static int kbit[K_N]={7,5,4,6,13,14,12,15,10,11,8,9,3,0};
static const char *kname[K_N]={"LEFT","RIGHT","UP","DOWN","A","B","X","Y","L1","R1","L2","R2","START","SELECT"};
int64_t now_ms(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000; }
static void onsig(int s){ ui_quit=1; }
const char *ui_accents[]={"Green","Blue","Orange","Pink","Purple","Gold"}; int ui_naccents=6;
void ui_theme(int a){ static const uint32_t c[][2]={{0x2DD4A7,0x06231B},{0x4DA3FF,0x04182E},{0xFF8A3D,0x2B1202},{0xFF6B9D,0x2E0615},{0xA98BFF,0x160A33},{0xF5C542,0x2A1F00}}; if(a<0||a>=ui_naccents) a=0; C_ACC=c[a][0]; C_ONACC=c[a][1]; }
// ---------------------------------------------------------------- files
char *file_read(const char *p,size_t max,size_t *n){ FILE *f=fopen(p,"rb"); if(!f) return 0; size_t cap=65536,l=0,r; char *b=malloc(cap+1);
	while(b&&(r=fread(b+l,1,cap-l,f))>0){ l+=r; if(l>=max) break; if(l==cap){ char *q=realloc(b,(cap*=2)+1); if(!q) break; b=q; } } fclose(f); if(b) b[l]=0; if(n) *n=l; return b; }
bool file_write(const char *p,const char *d,size_t n){ char t[600]; snprintf(t,sizeof t,"%s.new",p); FILE *f=fopen(t,"wb"); if(!f) return false; bool ok=fwrite(d,1,n,f)==n; ok=fflush(f)==0&&ok; fsync(fileno(f)); ok=fclose(f)==0&&ok;
	if(ok&&rename(t,p)==0) return true; unlink(t); return false; }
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
void ui_dirty(void){ alldirty=true; } void ui_black(bool on){ black=on; }
void ui_present(void){
	if(black) for(int i=0;i<W*H;i++) cv[i]=0xFF000000;
	if(tout){ if(tframe>=tnext&&memcmp(shadow,cv,W*H*4)){ memcpy(shadow,cv,W*H*4); tnext=tframe+tevery; static uint16_t *b; if(!b) b=malloc(W*H*2); for(int i=0;i<W*H;i++){ uint32_t p=cv[i],a=p>>24,q=((i%W/16+i/W/16)&1)?0x385878:0x284868; uint32_t r=((p>>16&255)*a+(q>>16&255)*(255-a))/255,g=((p>>8&255)*a+(q>>8&255)*(255-a))/255,l=((p&255)*a+(q&255)*(255-a))/255; b[i]=(r>>3)<<11|(g>>2)<<5|l>>3; } static uint8_t *z; uLongf zl=compressBound(W*H*2); if(!z) z=malloc(zl); compress2(z,&zl,(void*)b,W*H*2,1); fprintf(tout,"FRAME %d %d %d %d\n",tframe,W,H,(int)zl); fwrite(z,1,zl,tout); fflush(tout); } return; }
	if(!fbm) return; bool id=vi.red.offset==16&&vi.green.offset==8&&vi.blue.offset==0&&vi.transp.offset==24&&vi.red.length==8&&vi.transp.length==8;
	int y0=H,y1=-1; for(int y=0;y<H;y++) if(alldirty||memcmp(shadow+y*W,cv+y*W,W*4)){ if(y<y0) y0=y; y1=y; } if(y1<0) return; alldirty=false; memcpy(shadow+y0*W,cv+y0*W,(size_t)(y1-y0+1)*W*4);
	if(rot==90||rot==270){ int c0=0,c1=fw-1; if(rot==90){ c0=(H-1-y1)*fw/H-1; c1=(H-y0)*fw/H+1; } else { c0=y0*fw/H-1; c1=(y1+1)*fw/H+1; } if(c0<0) c0=0; if(c1>fw-1) c1=fw-1;
		for(int fy=0;fy<fh;fy++){ uint8_t *row=fbm+(size_t)(fy+vi.yoffset)*fpitch; int lx=rot==90?fy*W/fh:W-1-fy*W/fh; for(int fx=c0;fx<=c1;fx++){ int ly=rot==90?H-1-fx*H/fw:fx*H/fw; uint32_t p=cv[ly*W+lx]; if(!id) p=pack(p); if(fbpp==4) ((uint32_t*)row)[fx+vi.xoffset]=p; else ((uint16_t*)row)[fx+vi.xoffset]=p; } } return; }
	int f0=y0*fh/H-1,f1=(y1+1)*fh/H+1; if(rot==180){ int t=fh-1-f1; f1=fh-1-f0; f0=t; } if(f0<0) f0=0; if(f1>fh-1) f1=fh-1;
	for(int fy=f0;fy<=f1;fy++){ uint8_t *row=fbm+(size_t)(fy+vi.yoffset)*fpitch+vi.xoffset*fbpp; int ly=rot==180?H-1-fy*H/fh:fy*H/fh; uint32_t *s=cv+ly*W; if(id&&fbpp==4&&fw==W&&!rot){ memcpy(row,s,W*4); continue; }
		for(int fx=0;fx<fw;fx++){ int lx=rot==180?W-1-fx*W/fw:fx*W/fw; uint32_t p=s[lx]; if(!id) p=pack(p); if(fbpp==4) ((uint32_t*)row)[fx]=p; else ((uint16_t*)row)[fx]=p; } }
}
// ---------------------------------------------------------------- buttons
static void keymap(void){ FILE *f=fopen("/mnt/sdcard/frogui/keymap.txt","r"); char l[64],n[32]; int b; if(f){ while(fgets(l,sizeof l,f)) if(sscanf(l,"%31[^=]=%d",n,&b)==2) for(int i=0;i<K_N;i++) if(!strcmp(n,kname[i])&&b>=0&&b<32) kbit[i]=b; fclose(f); }
	key_t k=ftok("/tmp/joy_key",'a'); if(k==(key_t)-1) return; int id=shmget(k,4,0666); if(id<0) return; void *p=shmat(id,0,0); if(p!=(void*)-1) joy=p; }
unsigned ui_held; int ui_heldms; static int64_t downat,repat; static bool first=true;
static unsigned keys(void){ unsigned o=0; if(tout){ for(int i=0;i<ntk;i++) if(tframe>=tk[i].f&&tframe<tk[i].f+tk[i].l) o|=tk[i].m; return o; } if(!joy) return 0; uint32_t in=*joy&0xFFFF; for(int i=0;i<K_N;i++) if(kbit[i]>=0&&(in>>kbit[i]&1)) o|=KB(i); return o; }
unsigned ui_raw(void){ return keys(); }
unsigned ui_poll(void){ static int64_t next; int64_t t=now_ms(); if(next>t&&next-t<100) usleep((next-t)*1000); t=now_ms(); next=(next+33>t?next:t)+33; tframe++;
	if(ui_tick) ui_tick(); unsigned k=keys(); if(first){ ui_held=k; first=false; downat=t; repat=t+100000000; return 0; } unsigned p=k&~ui_held; if(k!=ui_held){ if(p||!k){ downat=t; repat=t+380; } } ui_held=k; ui_heldms=k?(int)(t-downat):0;
	unsigned d=k&(KB(K_UP)|KB(K_DOWN)|KB(K_LEFT)|KB(K_RIGHT)|KB(K_L1)|KB(K_R1)); if(!p&&d&&t>=repat){ p=d; repat=t+(ui_heldms>1500?50:95); }
	if((k&(KB(K_START)|KB(K_SELECT)))==(KB(K_START)|KB(K_SELECT))) ui_quit=1; return p; }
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
#define NF 5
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
void header(const char *const *t,int n,int sel){ box(0,0,W,46,RGB(C_BG)); int x=14; txt(x,13,15,C_DIM,"L1",0,0); x+=26; for(int i=0;i<n;i++){ int w=txtw(19,t[i],0); if(i==sel){ rbox(x,8,w+24,30,15,RGB(C_ACC)); txt(x+12,11,19,C_ONACC,t[i],0,T_BOLD); } else txt(x+12,11,19,C_DIM,t[i],0,0); x+=w+28; } txt(x+4,13,15,C_DIM,"R1",0,0); char b[16]; fmt_clock(b); if(x+80<W) txt(W-74,13,16,C_DIM,b,60,T_RIGHT); }
void hints(const char *s){ box(0,H-30,W,30,RGB(0x090C11)); int x=12; char k[16],l[64]; while(*s){ while(*s==' ') s++; int i=0; while(*s&&*s!=' '&&i<15) k[i++]=*s++; k[i]=0; if(*s) s++; i=0; while(*s&&!(s[0]==' '&&s[1]==' ')&&i<63) l[i++]=*s++; l[i]=0; if(!k[0]) break; int w=txtw(14,k,0)+12; if(w<20) w=20; rbox(x,H-25,w,20,10,RGB(C_CARD2)); txt(x,H-25,14,C_ACC,k,w,T_CENTER|T_BOLD); x+=w+5; x+=txt(x,H-26,15,C_DIM,l,0,0)+13; } }
static char tmsg[200]; int64_t toast_until; void toast(const char *f,...){ va_list a; va_start(a,f); vsnprintf(tmsg,sizeof tmsg,f,a); va_end(a); toast_until=now_ms()+2300; }
int toast_y=98; void toast_draw(void){ if(now_ms()>=toast_until) return; int w=txtw(18,tmsg,0); if(w>W-80) w=W-80; int x=(W-w)/2-18; rbox(x,H-toast_y,w+36,40,20,ARGB(245,C_ACC)); txt(x+18,H-toast_y+7,18,C_ONACC,tmsg,w,T_BOLD); }
// ---------------------------------------------------------------- menus
void m_reset(Menu *m,const char *t){ m->n=0; snprintf(m->title,sizeof m->title,"%s",t); }
MItem *m_add(Menu *m,int id,const char *l,const char *f,...){ if(m->n>=96) return &m->it[95]; MItem *i=&m->it[m->n++]; memset(i,0,sizeof *i); i->id=id; i->head=id<0; snprintf(i->label,sizeof i->label,"%s",l); if(f){ va_list a; va_start(a,f); vsnprintf(i->val,sizeof i->val,f,a); va_end(a); } return i; }
static int step(Menu *m,int d){ int s=m->sel,k=0; do{ s=(s+d+m->n)%m->n; }while(m->it[s].head&&++k<m->n); return s; }
static uint32_t *bgc; static void bgkeep(void (*bg)(void),uint32_t dim){ if(!bgc) bgc=malloc(W*H*4); noclip(); if(bg) bg(); else clr(RGB(C_BG)); box(0,0,W,H,dim); memcpy(bgc,cv,W*H*4); } static void bgput(void){ noclip(); memcpy(cv,bgc,W*H*4); }
int m_run(Menu *m,void (*bg)(void),int *dir){ if(!m->n) return -1; bgkeep(bg,0x90000000); bool nd=true; int64_t ld=0; if(m->sel>=m->n) m->sel=m->n-1; if(m->sel<0) m->sel=0; if(m->it[m->sel].head) m->sel=step(m,1); int rh=36,w=W*3/4; if(w<440) w=440; int vis=(H-70-24)/rh; int h=(m->n<vis?m->n:vis)*rh+62,x=(W-w)/2,y=(H-h)/2; int top=m->sel-vis/2;
	for(;;){ unsigned k=ui_poll(); if(ui_quit) return -1; if(k&KB(K_B)) return -1; if(k&KB(K_A)){ if(dir) *dir=0; return m->it[m->sel].id; } if(k&(KB(K_LEFT)|KB(K_RIGHT))){ if(m->it[m->sel].val[0]&&dir){ *dir=k&KB(K_LEFT)?-1:1; return m->it[m->sel].id; } else if(m->n>vis) for(int i=0;i<vis-1;i++) if((k&KB(K_LEFT))?m->sel>0:m->sel<m->n-1) m->sel=step(m,k&KB(K_LEFT)?-1:1); } if(k&KB(K_UP)) m->sel=step(m,-1); if(k&KB(K_DOWN)) m->sel=step(m,1);
		if(m->sel<top+1) top=m->sel-1; if(m->sel>top+vis-2) top=m->sel-vis+2; if(top>m->n-vis) top=m->n-vis; if(top<0) top=0;
		if(!k&&!nd&&now_ms()-ld<400) continue; nd=false; ld=now_ms(); bgput(); rbox(x,y,w,h,18,ARGB(250,C_CARD)); txt(x+22,y+13,21,C_TEXT,m->title,w-44,T_BOLD|T_AUTO); clip(x,y+50,w,h-60);
		for(int i=top;i<m->n&&i<top+vis;i++){ MItem *t=&m->it[i]; int yy=y+50+(i-top)*rh; if(t->head){ txt(x+22,yy+10,15,C_ACC,t->label,w-44,T_BOLD); continue; } bool s=i==m->sel; if(s) rbox(x+8,yy,w-16,rh-2,10,RGB(C_ACC)); uint32_t c=s?C_ONACC:C_TEXT; int vw=0; if(t->val[0]){ char v[80]; snprintf(v,sizeof v,s?"‹ %s ›":"%s",t->val); vw=txtw(18,v,0); if(vw>w/2) vw=w/2; txt(x+w-22-vw,yy+6,18,s?C_ONACC:C_DIM,v,vw,0); vw+=14; } txt(x+22,yy+5,19,c,t->label,w-44-vw,(s?T_BOLD:0)|T_AUTO); }
		noclip(); if(m->n>vis){ int sh=(h-70)*vis/m->n; rbox(x+w-6,y+52+(h-70-sh)*top/(m->n-vis),3,sh,1,RGB(C_DIM)); } toast_draw(); ui_present(); } }
bool ui_confirm(const char *t,const char *b,void (*bg)(void)){ static Menu m; m_reset(&m,t); if(*b) m_add(&m,-2,b,0); m_add(&m,0,"No",0); m_add(&m,1,"Yes",0); m.sel=0; return m_run(&m,bg,0)==1; }
int kb_page; bool ui_keyboard(const char *title,char *buf,size_t n,void (*bg)(void)){ static const char *rows[4][5]={{"1234567890","qwertyuiop","asdfghjkl'","zxcvbnm,.-","⇧ع#␣⌫✓"},{"1234567890","QWERTYUIOP","ASDFGHJKL'","ZXCVBNM,.-","⇧ع#␣⌫✓"},{"١٢٣٤٥٦٧٨٩٠","ضصثقفغعهخح","شسيبلاتنمك","ئءؤرىةوزظط","⇧ع#␣⌫✓"},{"1234567890","+-*/=^().,","xyzeπ√²³!%","_&@#;'~$[]","⇧ع#␣⌫✓"}}; static const char *per="جچدذپگژکیآ"; int sh=kb_page,r=kb_page?0:1,c=0; char p[256]; snprintf(p,sizeof p,"%s",buf); bgkeep(bg,0xA0000000); bool nd=true;
	for(;;){ unsigned k=ui_poll(); if(ui_quit) return false; int nr=sh==2?6:5; const char *rw[6]; for(int i=0;i<4;i++) rw[i]=rows[sh][i]; if(sh==2) rw[4]=per; rw[nr-1]=rows[sh][4]; int len=fz_utflen(rw[r]);
		if(k&KB(K_UP)){ int o=len; r=(r+nr-1)%nr; len=fz_utflen(rw[r]); c=c*len/o; } if(k&KB(K_DOWN)){ int o=len; r=(r+1)%nr; len=fz_utflen(rw[r]); c=c*len/o; } if(k&KB(K_LEFT)) c=(c+len-1)%len; if(k&KB(K_RIGHT)) c=(c+1)%len; size_t l=strlen(p);
		#define DEL { while(l>0&&(p[l-1]&0xC0)==0x80) l--; if(l>0) l--; p[l]=0; }
		if(k&KB(K_B)){ if(!l) return false; DEL } if(k&KB(K_X)) DEL if(k&KB(K_Y)&&l+2<sizeof p){ p[l]=' '; p[l+1]=0; } if(k&KB(K_L1)) sh=sh==1?0:1; if(k&KB(K_R1)){ sh=sh==2?0:2; } if(k&KB(K_L2)) sh=sh==3?0:3; if(k&(KB(K_L1)|KB(K_R1)|KB(K_L2))){ r=1; c=0; nd=true; continue; } if(k&KB(K_START)){ snprintf(buf,n,"%s",p); return true; }
		if(k&KB(K_A)){ if(r==nr-1){ if(c==0) sh=sh==1?0:1,r=1; else if(c==1) sh=sh==2?0:2,r=1,c=0; else if(c==2) sh=sh==3?0:3,r=1,c=0; else if(c==3){ if(l+2<sizeof p){ p[l]=' '; p[l+1]=0; } } else if(c==4) DEL else if(c==5){ snprintf(buf,n,"%s",p); return true; } if(r==1){ nd=true; continue; } } else { const char *s=rw[r]; int u; for(int i=0;i<c;i++) s+=fz_chartorune(&u,s); int m=fz_chartorune(&u,s); if(l+m+1<sizeof p&&l+m+1<n){ memcpy(p+l,s,m); p[l+m]=0; } } }
		if(!k&&!nd) continue; nd=false; bgput(); int kw=54,kh=44,x=(W-10*kw)/2,y=H-nr*kh-44; rbox(x-14,y-112,10*kw+28,nr*kh+122,18,RGB(C_CARD)); txt(x,y-102,18,C_DIM,title,10*kw,T_AUTO); rbox(x,y-68,10*kw,50,12,RGB(C_BG)); char q[260]; snprintf(q,sizeof q,"%s|",p); txt(x+14,y-60,24,C_TEXT,q,10*kw-28,T_AUTO);
		for(int i=0;i<nr;i++){ const char *s=rw[i]; int m=fz_utflen(s),w=10*kw/m; for(int j=0;j<m;j++){ int u; char g[24]; int z=fz_chartorune(&u,s); memcpy(g,s,z); g[z]=0; s+=z; bool on=i==r&&j==c; const char *lab=g; if(i==nr-1){ static const char *nm[]={"Shift","عربي","+ = ( )","Space","Delete","Done"}; lab=nm[j]; } rbox(x+j*w+2,y+i*kh+2,w-4,kh-4,9,RGB(on?C_ACC:C_CARD2)); txt(x+j*w+2,y+i*kh+(i==nr-1?11:7),i==nr-1?17:23,on?C_ONACC:C_TEXT,lab,w-4,T_CENTER); } } hints("A Type  X Delete  Y Space  L1 Shift  L2 + = ( )  R1 Arabic  START Done"); ui_present(); } }
int64_t ui_time(const char *title,int64_t ms,int64_t max,void (*bg)(void)){ int s=ms/1000,f=1; static const int st[4]={3600,60,10,1}; bgkeep(bg,0x90000000); bool nd=true; for(;;){ unsigned k=ui_poll(); if(ui_quit||k&KB(K_B)) return -1; if(k&KB(K_A)) return (int64_t)s*1000; if(k&KB(K_LEFT)&&f>0) f--; if(k&KB(K_RIGHT)&&f<3) f++; if(k&KB(K_UP)) s+=st[f]; if(k&KB(K_DOWN)) s-=st[f]; if(s>max/1000) s=max/1000; if(s<0) s=0;
		if(!k&&!nd) continue; nd=false; bgput(); int w=400,h=170,x=(W-w)/2,y=(H-h)/2; rbox(x,y,w,h,18,RGB(C_CARD)); txt(x,y+14,20,C_TEXT,title,w,T_CENTER|T_BOLD); char b[3][8]; sprintf(b[0],"%d",s/3600); sprintf(b[1],"%02d",s/60%60); sprintf(b[2],"%02d",s%60); int xs[3]={x+60,x+160,x+260}; for(int i=0;i<3;i++){ bool on=(i==0&&f==0)||(i==1&&f==1)||(i==2&&f>=2); rbox(xs[i],y+56,80,60,12,RGB(on?C_ACC:C_CARD2)); txt(xs[i],y+64,36,on?C_ONACC:C_TEXT,b[i],80,T_CENTER|T_BOLD); } char t[64],e[24]; sprintf(t,"of %s   step: %s",fmt_time(max,e),f==0?"1 hour":f==1?"1 minute":f==2?"10 seconds":"1 second"); txt(x,y+130,16,C_DIM,t,w,T_CENTER); ui_present(); } }
#include <ucontext.h>
static void onsegv(int s,siginfo_t *i,void *c){ ucontext_t *u=c; char b[400]; int n=sprintf(b,"CRASH sig %d addr %p pc %llx ra %llx stack",s,i->si_addr,(unsigned long long)u->uc_mcontext.pc,(unsigned long long)u->uc_mcontext.gregs[31]); unsigned *sp=(unsigned*)(uintptr_t)u->uc_mcontext.gregs[29]; for(int k=0,m=0;k<400&&m<14;k++) if(sp[k]>0x60000&&sp[k]<0x280000){ n+=sprintf(b+n," %x",sp[k]); m++; } b[n++]='\n'; write(1,b,n); _exit(139); }
bool ui_init(const char *dir,const char *fonts){ snprintf(ui_dir,sizeof ui_dir,"%s",dir); signal(SIGINT,onsig); signal(SIGTERM,onsig); signal(SIGHUP,onsig); signal(SIGPIPE,SIG_IGN); geometry(); char *e=getenv("TFM_TEST"); if(e){ struct sigaction sa={0}; sa.sa_sigaction=onsegv; sa.sa_flags=SA_SIGINFO; sigaction(SIGSEGV,&sa,0); sigaction(SIGBUS,&sa,0); tout=fopen("/dev/ttyS1","wb"); tevery=atoi(e); while((e=strchr(e,' '))){ e++; if(sscanf(e,"%d:%x:%d",&tk[ntk].f,(unsigned*)&tk[ntk].m,&tk[ntk].l)==3&&ntk<255) ntk++; } }
	else { fbopen(); keymap(); } cv=calloc(W*H,4); shadow=calloc(W*H,4); ctx=fz_new_context(0,0,16<<20); if(!cv||!shadow||!ctx) return false; noclip(); FT_Init_FreeType(&ft); static const char *n[]={"NotoSans-Regular.otf","NotoNaskhArabic-Regular.otf","DroidSansFallback.ttf"}; char p[400]; for(int i=0;i<3;i++){ snprintf(p,sizeof p,"%s/%s",fonts,n[i]); addface(p); } if(!nf) addface("/mnt/sdcard/cubegm/Tahoma.ttf"); addface("/mnt/sdcard/frogui/fonts/TreeFrogUnicode.ttf"); return nf>0&&(tout||fbm); }
void ui_close(void){ if(fbm){ memset(fbm,0,fbl); munmap(fbm,fbl); } if(fbfd>=0) close(fbfd); if(tout) fclose(tout); if(joy) shmdt((void*)joy); }
