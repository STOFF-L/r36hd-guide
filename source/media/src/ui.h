#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <mupdf/fitz.h>
enum { K_LEFT,K_RIGHT,K_UP,K_DOWN,K_A,K_B,K_X,K_Y,K_L1,K_R1,K_L2,K_R2,K_START,K_SELECT,K_N };
#define KB(k) (1u<<(k))
#define RGB(c) (0xFF000000u|(c))
#define ARGB(a,c) (((uint32_t)(a)<<24)|((c)&0xFFFFFF))
extern int W,H; extern uint32_t *cv;            // the picture being drawn, 0xAARRGGBB
extern uint32_t C_BG,C_CARD,C_CARD2,C_TEXT,C_DIM,C_ACC,C_ONACC; // colours
extern fz_context *ctx; extern volatile int ui_quit; extern char ui_dir[256];
bool ui_init(const char *appdir,const char *fontdir);
void ui_close(void);
void ui_theme(int accent); extern const char *ui_accents[]; extern int ui_naccents;
void ui_black(bool on);                         // screen black, nothing is drawn
int64_t now_ms(void);
unsigned ui_poll(void);                         // waits for the next tick; buttons pressed now (held D-pad repeats)
unsigned ui_raw(void); extern unsigned ui_held; extern int ui_heldms;  // buttons down, and for how long
void ui_present(void); void ui_dirty(void);
void clr(uint32_t c); void box(int x,int y,int w,int h,uint32_t c); void rbox(int x,int y,int w,int h,int r,uint32_t c);
void rframe(int x,int y,int w,int h,int r,int t,uint32_t c); void vgrad(int x,int y,int w,int h,uint32_t a,uint32_t b);
void img565(int x,int y,int w,int h,int r,const uint16_t *p,int pw,int ph); // scaled to fill, corners round
void clip(int x,int y,int w,int h); void noclip(void);
enum { T_CENTER=1,T_RIGHT=2,T_BOLD=4,T_NOCUT=8,T_OUTLINE=16,T_SCROLL=32,T_AUTO=64 }; // AUTO: Arabic starts at the right
int txt(int x,int y,int size,uint32_t c,const char *s,int maxw,int flags); int txtw(int size,const char *s,int flags); // y = top
int txt_wrap(int x,int y,int size,uint32_t c,const char *s,int maxw,int maxlines,int flags); // returns the height; colour 0 only measures
int txt_rtl(const char *s);
enum { I_PLAY,I_PAUSE,I_NEXT,I_PREV,I_SHUFFLE,I_REPEAT,I_REPEAT1,I_HEART,I_FILM,I_NOTE,I_LIST,I_FOLDER,I_CLOCK,I_LOCK,I_CHECK,I_BOOK,I_MARK,I_SUB,I_SEARCH,I_BACK };
void icon(int id,int x,int y,int s,uint32_t c);
void toast(const char *fmt,...); extern int toast_y; void toast_draw(void); extern int64_t toast_until;
void header(const char *const *tabs,int n,int sel); void hints(const char *s); // "A Open   B Back"
void bar(int x,int y,int w,int h,double f,uint32_t back,uint32_t c);
char *fmt_time(int64_t ms,char *o); int fmt_clock(char *o); int battery(void);
// menus: bg draws what is behind
typedef struct { char label[72]; char val[56]; int id; bool head; } MItem;
typedef struct { MItem it[96]; int n,sel; char title[96]; } Menu;
void m_reset(Menu *m,const char *title); MItem *m_add(Menu *m,int id,const char *label,const char *fmt,...);
int m_run(Menu *m,void (*bg)(void),int *dir);   // id chosen, -1 = back; dir -1/+1 for left/right, 0 for A
bool ui_keyboard(const char *title,char *buf,size_t n,void (*bg)(void));
extern int kb_page; // keyboard starts with: 0 letters, 3 numbers and signs
bool ui_confirm(const char *title,const char *text,void (*bg)(void));
int64_t ui_time(const char *title,int64_t ms,int64_t max,void (*bg)(void)); // -1 = cancelled
extern void (*ui_tick)(void);                   // called at each tick, also in menus
// files
char *file_read(const char *p,size_t max,size_t *n); bool file_write(const char *p,const char *d,size_t n);
void mkdirs(const char *p); const char *base_name(const char *p); uint32_t hash32(const char *s); int natcmp(const char *a,const char *b);
