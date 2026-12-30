// Alarms, the timer, reminders of the calendar, and keeping the time: works in all apps
#pragma once
#include "ui.h"
#include "calsys.h"
#include <time.h>
typedef struct { bool on; int h,m,days,snd; char name[48]; } Alarm; // days: bit 0 = Sunday; 0 = only once
extern bool al_awake; /* the app wants no sleep */ extern Alarm al[24]; extern int nal; void al_load(void); void al_save(void);
typedef struct { int y,m,d,min,rep,rem,cal; char text[120]; } Ev;   // min: minute of the day, -1 = whole day; rep: 0 once 1 daily 2 weekly 3 monthly 4 yearly, in calendar cal; rem: minutes before, -1 = none
extern Ev *ev; extern int nev; void ev_load(void); void ev_save(void); Ev *ev_add(const Ev *e); void ev_del(int i); bool ev_on(const Ev *e,int dn);
extern struct CalSet { int week[3],rest[3],own,days,tab; } cset;    // settings of the calendar, in the same file
extern const char *const ring_names[]; extern int ring_n;
void al_chime(int snd);                                             // plays a sound once
void al_test(int snd);                                              // plays a sound once, until a button
int64_t tm_end(void); int64_t tm_total(void); void tm_set(int64_t end,int64_t total); // the timer; end in now_ms(), 0 = off. It lives in /tmp, so other apps know it
time_t al_next(const Alarm *a,time_t from);                         // when it rings next
void clock_put(time_t t); void clock_keep(bool now);                // sets the time of the console; stores it on the card
int today(void); extern time_t clock_lastset; extern bool clock_sameboot;
extern void (*ui_ring)(bool on);                                    // for an app that uses the sound itself
