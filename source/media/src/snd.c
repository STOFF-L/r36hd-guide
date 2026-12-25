#include "av.h"
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <pthread.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
volatile int snd_err; volatile int64_t snd_bytes; volatile int64_t snd_dur; int snd_rate; static volatile int quit; static pthread_t th; static bool on; static char src[1024],pipe_[100]; static int from,fd=-1;
static int intr(void *o){ return quit; }
static int popen_(void){ while(!quit){ fd=open(pipe_,O_WRONLY|O_NONBLOCK); if(fd>=0) return 0; if(errno!=ENXIO&&errno!=EINTR) return -1; usleep(5000); } return -1; }
static int put(const uint8_t *b,int n){ while(n>0){ if(quit) return -1; int r=write(fd,b,n); if(r>0){ b+=r; n-=r; snd_bytes+=r; continue; } if(r<0&&errno==EPIPE) return -2; if(r<0&&errno!=EAGAIN&&errno!=EINTR) return -1; struct pollfd p={fd,POLLOUT,0}; poll(&p,1,50); } return 0; }
static void le(uint8_t *p,unsigned v,int n){ while(n--){ *p++=v; v>>=8; } }
static int head(int rate){ uint8_t h[44]; memcpy(h,"RIFF",4); le(h+4,0x7FFFFF24,4); memcpy(h+8,"WAVEfmt ",8); le(h+16,16,4); le(h+20,1,2); le(h+22,2,2); le(h+24,rate,4); le(h+28,rate*4,4); le(h+32,4,2); le(h+34,16,2); memcpy(h+36,"data",4); le(h+40,0x7FFFFF00,4); return put(h,44); }
static int decode(void){ int rc=1; AVFormatContext *f=avformat_alloc_context(); AVCodecContext *c=0; SwrContext *w=0; AVPacket *pk=av_packet_alloc(); AVFrame *fr=av_frame_alloc(); uint8_t *o=0; int ocap=0; f->interrupt_callback.callback=intr;
	if(avformat_open_input(&f,src,0,0)<0){ f=0; goto end; } avformat_find_stream_info(f,0); const AVCodec *d=0; int si=av_find_best_stream(f,AVMEDIA_TYPE_AUDIO,-1,-1,(void*)&d,0); if(si<0||!d) goto end; AVStream *s=f->streams[si]; for(unsigned i=0;i<f->nb_streams;i++) if((int)i!=si) f->streams[i]->discard=AVDISCARD_ALL;
	c=avcodec_alloc_context3(d); avcodec_parameters_to_context(c,s->codecpar); c->pkt_timebase=s->time_base; if(avcodec_open2(c,d,0)<0) goto end;
	int64_t t0=s->start_time!=AV_NOPTS_VALUE?s->start_time:0; double tb=av_q2d(s->time_base); if(from>0) if(av_seek_frame(f,si,t0+(int64_t)(from/1000.0/tb),AVSEEK_FLAG_BACKWARD)<0) avformat_seek_file(f,-1,INT64_MIN,(int64_t)from*1000,INT64_MAX,0);
	if(s->duration!=AV_NOPTS_VALUE&&s->duration>0) snd_dur=(int64_t)(s->duration*tb*1000); else if(f->duration>0) snd_dur=f->duration/1000; if(from>0) rc=2; int in=0; int64_t inl=0; enum AVSampleFormat inf=-1; int bad=0; bool eof=false,skip=from>0,started=false; int64_t frames=0; if(snd_rate) {} 
	while(!quit){ int r=eof?AVERROR_EOF:av_read_frame(f,pk); if(r<0){ if(eof) break; eof=true; avcodec_send_packet(c,0); } else { if(pk->stream_index!=si){ av_packet_unref(pk); continue; } r=avcodec_send_packet(c,pk); av_packet_unref(pk); if(r<0&&r!=AVERROR(EAGAIN)){ if(++bad>200&&!started) break; continue; } }
		while(!quit&&(r=avcodec_receive_frame(c,fr))>=0){ if(skip){ int64_t p=fr->best_effort_timestamp; if(p!=AV_NOPTS_VALUE&&(p-t0)*tb*1000+fr->nb_samples*1000.0/(fr->sample_rate?fr->sample_rate:44100)<from){ av_frame_unref(fr); continue; } skip=false; }
			int64_t l=fr->channel_layout?(int64_t)fr->channel_layout:av_get_default_channel_layout(fr->channels); if(!w||in!=fr->sample_rate||inl!=l||inf!=fr->format){ in=fr->sample_rate; inl=l; inf=fr->format; if(!started){ snd_rate=in>48000?(in%44100?48000:44100):in<8000?8000:in; } swr_free(&w); w=swr_alloc_set_opts(0,AV_CH_LAYOUT_STEREO,AV_SAMPLE_FMT_S16,snd_rate,l,inf,in,0,0); if(!w||swr_init(w)<0) goto end; if(!started){ r=head(snd_rate); if(r<0){ rc=r; goto end; } started=true; } }
			int n=swr_get_out_samples(w,fr->nb_samples); if(n*4>ocap){ ocap=n*4+4096; o=av_realloc(o,ocap); } n=swr_convert(w,&o,n,(const uint8_t**)fr->extended_data,fr->nb_samples); av_frame_unref(fr); if(n>0){ frames+=n; r=put(o,n*4); if(r<0){ rc=r; goto end; } } } }
	if(started) rc=0;
end: av_free(o); swr_free(&w); avcodec_free_context(&c); av_frame_free(&fr); av_packet_free(&pk); if(f) avformat_close_input(&f); return rc; }
static void *run(void *z){ for(int t=0;t<4&&!quit;t++){ if(popen_()<0) break; snd_bytes=0; int r=decode(); if(r>0) snd_err=r; if(fd>=0) close(fd); fd=-1; if(r>0) break; if(r==-2&&snd_bytes<3000000&&!quit) continue; break; } return 0; } // the console may open the stream twice: once to look at it, once to play it
void snd_stop(void){ if(!on) return; quit=1; pthread_join(th,0); on=false; int r=open(pipe_,O_RDWR|O_NONBLOCK); unlink(pipe_); if(r>=0) close(r); /* wakes a reader that still waits for the stream */ }
bool snd_start(const char *p,int ms,const char *fifo){ snd_stop(); signal(SIGPIPE,SIG_IGN); snprintf(src,sizeof src,"%s",p); snprintf(pipe_,sizeof pipe_,"%s",fifo); unlink(pipe_); if(mkfifo(pipe_,0600)) return false; from=ms; quit=0; snd_err=0; snd_bytes=0; snd_dur=0; snd_rate=0; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a,2<<20); on=!pthread_create(&th,&a,run,0); return on; }
bool snd_codec(const char *p,bool video,char *o,int n){ o[0]=0; AVFormatContext *f=0; if(avformat_open_input(&f,p,0,0)<0) return false; avformat_find_stream_info(f,0); for(unsigned i=0;i<f->nb_streams;i++){ AVCodecParameters *c=f->streams[i]->codecpar; if(c->codec_type==(video?AVMEDIA_TYPE_VIDEO:AVMEDIA_TYPE_AUDIO)&&!(f->streams[i]->disposition&AV_DISPOSITION_ATTACHED_PIC)){ const AVCodecDescriptor *d=avcodec_descriptor_get(c->codec_id); snprintf(o,n,"%s",d?d->name:"unknown"); break; } } avformat_close_input(&f); for(char *c=o;*c;c++) if(*c>='a'&&*c<='z') *c-=32; return o[0]; }
