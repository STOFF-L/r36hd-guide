#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define VTW 196
#define VTH 110
#define CTW 240
typedef struct { int dur,w,h,track,nsub,naud,kbps; char title[160],artist[128],album[128],vc[24],ac[24]; bool pic; } Meta;
typedef struct { int idx; char name[64]; bool text; } Track;
typedef struct { int a,b; char *t; } Cue;
typedef struct { Cue *c; int n,cap; } Cues;
extern volatile int av_stop;                                     // makes a running av_probe give up
bool av_probe(const char *p,bool video,Meta *m,uint16_t *pic);   // pic: VTW*VTH for films, CTW*CTW for music
int av_tracks(const char *p,int kind,Track *t,int max);          // kind 1 sound, 3 subtitles
int av_chapters(const char *p,Track *t,int *ms,int max);
char *av_lyrics(const char *p);
char *to_utf8(char *b,size_t n,int enc);                         // frees b; enc 0 = find out by itself
extern const char *enc_names[]; extern int enc_n;
bool cues_file(Cues *c,const char *path,int enc,float fps);      // srt ass ssa vtt lrc sub
void cues_text(Cues *c,char *text,int kind);                     // kind 0 srt/vtt, 1 ass, 2 lrc
void cues_free(Cues *c); int cues_at(Cues *c,int ms,char *out,int max);
bool sub_open(const char *path,int stream); void sub_seek(int ms); void sub_close(void); int sub_at(int ms,char *out,int max);
// Own sound decoding, for songs the console's player cannot play: decoded here and handed over as a WAV stream
extern volatile int snd_err; extern volatile int64_t snd_bytes,snd_dur; extern int snd_rate; bool snd_start(const char *path,int ms,const char *fifo); void snd_stop(void); bool snd_codec(const char *path,bool video,char *o,int n);
// Night sound of a film: the picture is handed on as it is, the sound is decoded and made quieter here
bool film_start(const char *path,int ms,const char *fifo,int track); extern volatile int64_t snd_base; extern int ui_gain;
