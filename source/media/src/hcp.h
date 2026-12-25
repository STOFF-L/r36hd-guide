#pragma once
// The hardware player of the console (libffplayer.so): only what is used here
#include <stdint.h>
#include <stdbool.h>
typedef struct { long type; void *user; int val; void *player; } HMsg;
enum { M_PLAYING=1,M_PAUSED,M_READY,M_BUFFERING,M_EOS,M_TRICK_EOS,M_TRICK_BOS,M_TIMEOUT,M_OPENFAIL,M_BADFORMAT,M_BADVIDEO,M_VIDEOERR,M_NOVIDEO,M_BADAUDIO,M_AUDIOERR,M_NOAUDIO,M_BADSUB,M_SUBERR,M_NOSUB,M_INVALIDEND,M_ERR,M_FIRST,M_SHOWED };
struct drect { uint16_t sx,sy,sw,sh,dx,dy,dw,dh; };
int hcplayer_init(int level); int hcplayer_deinit(void); void *hcplayer_create(void *args); void hcplayer_play(void*); void hcplayer_pause(void*); void hcplayer_resume(void*);
void hcplayer_stop2(void*,bool closevp,bool fillblack); int hcplayer_seek(void*,int64_t ms); int64_t hcplayer_get_position(void*); int64_t hcplayer_get_duration(void*);
int hcplayer_set_speed_rate(void*,float); int hcplayer_change_audio_track(void*,int); int hcplayer_get_audio_streams_count(void*); int hcplayer_set_display_rect(void*,struct drect*);
