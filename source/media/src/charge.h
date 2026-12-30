// Charging: per cent and time left, worked out from the voltage. Shared by the apps and by charge_watch
#pragma once
#include <stdbool.h>
enum { CH_NONE,CH_START,CH_FILL,CH_TOP,CH_FULL,CH_SLOW };
typedef struct {
	int magic; double now;            // seconds since the console started, at the last step
	int plug,raw,phase,full;          // full: voltage of a full battery at rest
	double t0,base,baset,avg;         // cable in since; average before the cable (0 = unknown) and how long it was measured
	double sum; int cnt;              // first minute with the cable: how much the charger lifts the voltage
	double off,pct,p0,vhi,tflat,tcv,pcv,rt,rp;
	double ltop,lcc;                  // learned: highest voltage while charging, minutes for one per cent
	int sess,left,guess;              // number of this charging; minutes left, -1 = unknown; guess: nothing measured yet
	int lastpct,lastfull; double tend;
} Chg;
typedef struct { int autoopen,sound; double ltop,lcc; } ChgSet;
int chg_scale(int mv,int full);
void chg_step(Chg *c,double now,double mv,bool plug,int full);  // the calculation alone, no files
bool chg_update(Chg *c,double mv,bool plug,int full,const char *cardfile); // with the shared state in /tmp
void chg_loadset(ChgSet *s,const char *cardfile); void chg_saveset(const ChgSet *s,const char *cardfile);
void chg_text(const Chg *c,char *o);                            // "Full in about 1 h 40 min"
double chg_now(void);
void chg_forget(Chg *c);
