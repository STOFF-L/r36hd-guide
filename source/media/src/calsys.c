#include "calsys.h"
int cal_shift;
const char *const cal_mon[3][12]={{"January","February","March","April","May","June","July","August","September","October","November","December"},{"Farvardin","Ordibehesht","Khordad","Tir","Mordad","Shahrivar","Mehr","Aban","Azar","Dey","Bahman","Esfand"},{"Muharram","Safar","Rabi al-Awwal","Rabi al-Thani","Jumada al-Ula","Jumada al-Akhira","Rajab","Shaban","Ramadan","Shawwal","Dhu al-Qadah","Dhu al-Hijjah"}};
const char *const cal_own[3][12]={{"January","February","March","April","May","June","July","August","September","October","November","December"},{"فروردین","اردیبهشت","خرداد","تیر","مرداد","شهریور","مهر","آبان","آذر","دی","بهمن","اسفند"},{"محرم","صفر","ربيع الأول","ربيع الآخر","جمادى الأولى","جمادى الآخرة","رجب","شعبان","رمضان","شوال","ذو القعدة","ذو الحجة"}};
#define P0 1270
#define PDN (-28775) // 1 Farvardin 1270
static const short pleap[]={1271,1276,1280,1284,1288,1292,1296,1300,1304,1309,1313,1317,1321,1325,1329,1333,1337,1342,1346,1350,1354,1358,1362,1366,1370,1375,1379,1383,1387,1391,1395,1399,1403,1408,1412,1416,1420,1424,1428,1432,1436,1441,1445,1449,1453,1457,1461,1465,1469,1474,1478,1482};
#define H0 1318
#define HDN (-25448) // 1 Muharram 1318
static const uint16_t hbits[]={746,1769,3794,3748,3402,2710,1334,2741,3498,2980,2889,2707,1323,2647,1206,2741,1450,3413,3370,2646,1198,2397,748,1749,1706,1365,1195,2395,698,1397,2994,1892,1865,1621,683,1371,2778,1748,3785,3474,3365,2637,685,1389,2922,2898,2725,2635,1175,2359,694,1397,3434,3410,2710,2349,605,1245,2778,1492,3497,3410,2730,1238,2486,884,1897,1874,1701,1355,2731,1370,2773,3538,3492,3401,2709,1325,2653,1370,2773,1706,1685,1323,2647,1198,2422,1388,2901,2730,2645,1197,2397,730,1497,3506,2980,2890,2645,693,1397,2922,3026,3012,2953,2709,1325,1453,2922,1748,3529,3474,2726,2390,686,1389,874,2901,2730,2381,1181,2397,698,1461,1450,3413,2714,2350,622,1373,2778,1748,1701,1355,2711,1358,2734,1452,2985,3474,2853,1611,3243,1370,2901,1746,3749,3658,2709,1325,2733,876,1881,1746,1685,1325,2651,1210,2490,948,2921,2898,2726,1206,2413,748,1753,3762,3412,3370,2646,1198,2413,3434,2900,2857,2707,1323,2647,1334,2741,1706,3731}; // a set bit: this month has 30 days
#define NH ((int)(sizeof hbits/2))
static int hstart[NH+1];
static void hinit(void){ if(hstart[0]) return; int d=HDN; for(int i=0;i<NH;i++){ hstart[i]=d; d+=12*29+__builtin_popcount(hbits[i]); } hstart[NH]=d; }
static int leaps(int y){ int n=0; for(int i=0;i<(int)(sizeof pleap/2)&&pleap[i]<y;i++) n++; return n; } // Persian leap years before y
static int pstart(int y){ return PDN+(y-P0)*365+leaps(y); }
static int gdn(int y,int m,int d){ y-=m<3; int e=(y>=0?y:y-399)/400,q=y-e*400,o=(153*(m+(m>2?-3:9))+2)/5+d-1; return e*146097+q*365+q/4-q/100+o-719468; }
static void gof(int z,int *y,int *m,int *d){ z+=719468; int e=(z>=0?z:z-146096)/146097,a=z-e*146097,q=(a-a/1460+a/36524-a/146096)/365,o=a-(365*q+q/4-q/100),p=(5*o+2)/153; *d=o-(153*p+2)/5+1; *m=p<10?p+3:p-9; *y=q+e*400+(*m<3); }
int cal_mlen(int c,int y,int m){ if(c==PERS) return m<7?31:m<12?30:pstart(y+1)-pstart(y)-336; if(c==HIJR){ int i=y-H0; return i<0||i>=NH?30:29+(hbits[i]>>(m-1)&1); } return m==2?28+(y%4==0&&(y%100||y%400==0)):30+((m+(m>7))&1); }
int cal_dn(int c,int y,int m,int d){ if(c==GREG) return gdn(y,m,d); if(c==PERS) return pstart(y)+(m<8?(m-1)*31:186+(m-7)*30)+d-1; hinit(); int i=y-H0; if(i<0) i=0; if(i>=NH) i=NH-1; int n=hstart[i]; for(int k=1;k<m;k++) n+=29+(hbits[i]>>(k-1)&1); return n+d-1-cal_shift; }
void cal_of(int c,int dn,int *y,int *m,int *d){ if(c==GREG){ gof(dn,y,m,d); return; } if(c==PERS){ int k=P0+(dn-PDN)/366; while(pstart(k+1)<=dn) k++; int r=dn-pstart(k); *y=k; if(r<186){ *m=r/31+1; *d=r%31+1; } else { r-=186; *m=r/30+7; *d=r%30+1; } return; }
	hinit(); dn+=cal_shift; int i=(dn-HDN)/355; if(i<0) i=0; while(i<NH-1&&hstart[i+1]<=dn) i++; int r=dn-hstart[i],k=1; while(k<12&&r>=29+(hbits[i]>>(k-1)&1)){ r-=29+(hbits[i]>>(k-1)&1); k++; } *y=H0+i; *m=k; *d=r+1; }
int iso_week(int dn){ int w=(dn_wday(dn)+6)%7,t=dn-w+3,y,m,d; gof(t,&y,&m,&d); return (t-gdn(y,1,1))/7+1; }
#ifdef CALTEST // prints every day, to compare with other programs
#include <stdio.h>
int main(void){ for(int n=gdn(1900,5,1);n<gdn(2077,11,16);n++){ int g[3],p[3],h[3]; cal_of(0,n,g,g+1,g+2); cal_of(1,n,p,p+1,p+2); cal_of(2,n,h,h+1,h+2); if(cal_dn(0,g[0],g[1],g[2])!=n||cal_dn(1,p[0],p[1],p[2])!=n||cal_dn(2,h[0],h[1],h[2])!=n||g[2]>cal_mlen(0,g[0],g[1])||p[2]>cal_mlen(1,p[0],p[1])||h[2]>cal_mlen(2,h[0],h[1])) printf("BAD "); printf("%04d-%02d-%02d %d-%d-%d %d-%d-%d\n",g[0],g[1],g[2],p[0],p[1],p[2],h[0],h[1],h[2]); } return 0; }
#endif
