// Three calendars: English (Gregorian), Persian (solar Hijri), Arabic (lunar Hijri, Umm al-Qura). Days are counted from 1 January 1970. Good for 1901 to 2076.
#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { GREG, PERS, HIJR };
#define DN_MIN (-25202)
#define DN_MAX 39080
extern int cal_shift; // the Arabic calendar moved by some days: it depends on the moon seen in each country
int cal_dn(int c,int y,int m,int d); void cal_of(int c,int dn,int *y,int *m,int *d); int cal_mlen(int c,int y,int m);
extern const char *const cal_mon[3][12],*const cal_own[3][12]; // names in English letters and in the own script
static inline int dn_wday(int dn){ return ((dn+4)%7+7)%7; } // 0 = Sunday
int iso_week(int dn);
