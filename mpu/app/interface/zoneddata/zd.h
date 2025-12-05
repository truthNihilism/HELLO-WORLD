
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>

#define HUNDRED_MS (100)
#define ONE_SEC (1000 / HUNDRED_MS)
#define FIELD_OFFSET(struc, e)    (int)&(((struc*)0)->e)
#define ABS1(d)              ((d) < 0 ? -(d) : (d))
#define TIMES (1000)



#define SPEED_ZONES (14)
#define OUTPUTPOWER_ZONES (21)    //zyf  
#define ACCEL_ZONES (14)          //zyf
#define ACCELPEAK_ZONES (14)      //zyf
#define DECEL_ZONES (18)          //zyf
#define DECELPEAK_ZONES (18)      //zyf
#define TURNANGLE_ZONES (18)      //zyf
#define TURNANGLEPEAK_ZONES (18)   //zyf
#define GEAR_ZONE  (8)            //zyf

#define TEMP_ZONES  (9)
#define MOTOR_TEMP_ZONES  (14)

#define ZD_STATISTIC_PATH "/mnt/sdcard/zd/statistic/"
#define ZD_EVENT_PATH     "/mnt/sdcard/zd/event/"

typedef enum VEHIWORK_STATE
{
    VEHICLE_IDLE,
    VEHICLE_READY,   /* car key switched to ON position */
    VEHICLE_HEATING,
    VEHICLE_CHARGING
}VEHIWORK_STATE;

typedef enum CHECK_RET
{
    RET_SUCC,     /* SUCCESS */
    RET_FAILURE,
    RET_CONDMEET,
    RET_CONDNOTMEET,
}CHECK_RET;

typedef enum _ZD_PARA
{
    ZD_PARA_DISSUM,
    ZD_PARA_DISCAP,
    ZD_PARA_TRIPTIME,
    ZD_PARA_IDLETIME,
    ZD_PARA_LASTDAY,
    ZD_PARA_TRIPTIMEBC,

    // params of last charge
    ZD_PARA_LASTCHG_ENDTIME,
    ZD_PARA_LASTCHG_ENDSOC,
    ZD_PARA_LASTCHG_MILEAGE,
    ZD_PARA_LASTCHG_LAT,
    ZD_PARA_LASTCHG_LON,

    // report mode
    ZD_PARA_REPORT_MODE,
    ZD_PARA_REPORT_SETTIME,
    ZD_PARA_REPORT_LASTTIME,

    ZD_PARA_STARTMIL,
    ZD_PARA_ENDMIL,

    ZD_PARA_CRITICAL_CNT
}ZD_PARA;

typedef enum _AGGR_EVT
{
    AGGR_CLEAR,
    AGGR_LINE,
    AGGR_RESULT
}AGGR_EVT;

typedef void (*ZD_START)(void *, int);

typedef unsigned int (*ZD_STOP)(void *, int);

typedef void (*ZD_TICK)(void *, int, unsigned int);

typedef void (*ZD_SPLIT)(void *, int);

typedef void (*ZD_SAVE)(unsigned char *, unsigned int);

typedef unsigned int (*ZD_AGGR)(void *, AGGR_EVT, char *, unsigned int *);

typedef VEHIWORK_STATE (*ZD_GETNEXT)(void);

typedef unsigned int FB_ITERATOR;

typedef struct ZONEDDATA
{
    /* common part */
    char * name;
    
    ZD_START start;
    ZD_STOP  stop;
    ZD_TICK  tick;
    ZD_SAVE  save;
    ZD_SAVE  saveevt;
    ZD_SAVE  append;
    ZD_SPLIT split;
    ZD_AGGR  aggr;
    ZD_GETNEXT getNextState;
    
    int inited;
    
    /* specific part */
    void * part;
}ZONEDDATA;

typedef struct _SP_MILEAGE
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    /* zone definitions */
    unsigned int thresholds[SPEED_ZONES + 1];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;

    /* integral data */
    float mileage[SPEED_ZONES];
    float powerConsume[SPEED_ZONES];

    /* integral data of one period */
    float powerUsed;
    float distTravelled;
}SP_MILEAGE;

typedef struct _SP_BATTERY
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    /* zone definitions */
    unsigned int thresholds2[SPEED_ZONES];
    unsigned int thresholds12[OUTPUTPOWER_ZONES];
 
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;

    /* integral data */
    float mileage2[SPEED_ZONES][OUTPUTPOWER_ZONES];

    /* integral data of one period */
    float powerUsed;
    float distTravelled;
}SP_BATTERY;

typedef struct _ACCEL
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    
    /* zone definitions */
    unsigned int thresholds3[SPEED_ZONES + 1];
    float thresholds13[ACCEL_ZONES + 1];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;
    
    /* integral data */
    float mileage3[SPEED_ZONES][ACCEL_ZONES];
    unsigned int times3[SPEED_ZONES][ACCEL_ZONES];
    float timeLen3[SPEED_ZONES][ACCEL_ZONES];

    /* integral data of one period */
    float powerUsed;
    float distTravelled;
}ACCEL;

typedef struct _ACCEL_PEAK
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    /* zone definitions */
    unsigned int thresholds4[SPEED_ZONES + 1];
    float thresholds14[ACCELPEAK_ZONES + 1];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;
    

    /* integral data */
    float mileage4[SPEED_ZONES][ACCELPEAK_ZONES];
    unsigned int times4[SPEED_ZONES][ACCELPEAK_ZONES];
    float timeLen4[SPEED_ZONES][ACCELPEAK_ZONES];

    /* integral data of one period */
    float powerUsed;
    float distTravelled;
}ACCEL_PEAK;

typedef struct _DECEL
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    /* zone definitions */
    unsigned int thresholds5[SPEED_ZONES + 1];
    float thresholds15[DECEL_ZONES + 1];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;

    /* integral data */
    float mileage5[SPEED_ZONES][DECEL_ZONES];
    unsigned int times5[SPEED_ZONES][DECEL_ZONES];
    float timeLen5[SPEED_ZONES][DECEL_ZONES];

    /* integral data of one period */
    float powerUsed;
    float distTravelled;
}DECEL;

typedef struct _DECEL_PEAK
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    
    /* zone definitions */
    unsigned int thresholds6[SPEED_ZONES + 1];
    float thresholds16[DECELPEAK_ZONES + 1];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;
    
    /* integral data */
    float mileage6[SPEED_ZONES][DECELPEAK_ZONES];
    unsigned int times6[SPEED_ZONES][DECELPEAK_ZONES];
    float timeLen6[SPEED_ZONES][DECEL_ZONES];

    /* integral data of one period */
    float powerUsed;
    float distTravelled;
}DECEL_PEAK;

typedef struct _TURN
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    /* zone definitions */
    unsigned int thresholds7[SPEED_ZONES + 1];
    int thresholds17[TURNANGLE_ZONES + 1];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;
    

    /* integral data */
    float mileage7[SPEED_ZONES][TURNANGLE_ZONES];
    unsigned int times7[SPEED_ZONES][TURNANGLE_ZONES];
    float timeLen7[SPEED_ZONES][TURNANGLE_ZONES];

    /* integral data of one period */
    float powerUsed;
    float distTravelled;
}TURN;

typedef struct _TURN_PEAK
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    /* zone definitions */
    unsigned int thresholds8[SPEED_ZONES + 1];
    int thresholds18[TURNANGLEPEAK_ZONES + 1];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;
    
    /* integral data */
    float mileage8[SPEED_ZONES][TURNANGLEPEAK_ZONES];
    unsigned int times8[SPEED_ZONES][TURNANGLEPEAK_ZONES];
    float timeLen8[SPEED_ZONES][TURNANGLEPEAK_ZONES];

    /* integral data of one period */
    float powerUsed;
    float distTravelled;
}TURN_PEAK;

typedef struct _AIR_COMPRESS
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;

    /* integral data */
    char startTime[TIMES][32];
    char endTime[TIMES][32];
}AIR_COMPRESS;

typedef struct _AC_RUN
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;

    /* integral data */
    char startTime[TIMES][32];
    char endTime[TIMES][32];
}AC_RUN;


typedef struct _AIR_GEAR
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    /* zone definitions */
    unsigned int thresholds9[GEAR_ZONE];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;
    
    /* integral data */
    unsigned int timeLen9[GEAR_ZONE];
}AIR_GEAR;

typedef struct _PTC         //PTC制热
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;

    /* integral data */
    char startTime[TIMES][32];
    char endTime[TIMES][32];
    float powerSum[TIMES];
}PTC;

typedef struct _TEMP_CHARGE
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    /* zone definitions */
    int thresholds[TEMP_ZONES + 1];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;

    /* integral data */
    unsigned int timeConsume[TEMP_ZONES];
}TEMP_CHARGE;

typedef struct _TEMP_MOTOR
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    /* zone definitions */
    int thresholds[MOTOR_TEMP_ZONES + 1];
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;

    /* integral data */
    float mileage[MOTOR_TEMP_ZONES];
    unsigned int timeConsume[MOTOR_TEMP_ZONES];
}TEMP_MOTOR;

typedef struct _DISSUM_DISCAP
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */

    double startMil;
    double curMil;
    double endMil;
    double dissum;   /* total energy used when car is in operation */
    double discap;   /* total electric capacity used when car is in operation */
    double tripTime;
    double idleTime;
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;
}DISSUM_DISCAP;

typedef struct _CHARGE_BEHAVIOR
{
    /* control */
    int started;

    /* attrs */
    unsigned int samplePeriod;   /* unit: 100ms */
    unsigned int leftTolerance;  /* unit: 10ms */
    unsigned int rightTolerance; /* unit: 10ms */
    
    /* dynamic */
    unsigned int stopUpTime;
    unsigned int startUpTime;
    unsigned int curUpTime;
    unsigned int curUpTime1;

    unsigned int waitmore;
    unsigned int waittick;
    unsigned int delaycnt;
    unsigned int dropcnt;

    unsigned int heating;
    unsigned int postpone;
    unsigned int cntdown;
    
    unsigned int chgMode;
    double       startSOC;
    double       startMileage;
    
    unsigned int heatStartTime;
    unsigned int heatStopTime;
    double       heatStartTemp;
    double       heatStopTemp;
    double       heatTemp[120];
    unsigned int curHead;
    unsigned int curSum;
    unsigned int tempSampled;
    
    unsigned int chgStartTime;
    unsigned int chgStopTime;
    double       chgsum;
    double       chgStartTemp;
    double       chgMaxTemp;

    double       chgTime;      /* tick time elasped */
    double       heatTime;     /* tick time elasped in heat state */
    
}CHARGE_BEHAVIOR;

typedef struct _FILE_BLOB
{
    unsigned int time;
    unsigned int cnt;
    unsigned int day;
    char filename[64];
}FILE_BLOB;

/* zoned data implementation */
extern ZONEDDATA * zd_get_sp_mileage(void);

extern ZONEDDATA * zd_get_temp_charge(void);

extern ZONEDDATA * zd_get_sp_battery(void);

extern ZONEDDATA * zd_get_accel(void);

extern ZONEDDATA * zd_get_accel_peak(void);

extern ZONEDDATA * zd_get_decel(void);

extern ZONEDDATA * zd_get_decel_peak(void);

extern ZONEDDATA * zd_get_turn(void);

extern ZONEDDATA * zd_get_turn_peak(void);

extern ZONEDDATA * zd_get_air_compress(void);

extern ZONEDDATA * zd_get_ac_run(void);

extern ZONEDDATA * zd_get_air_gear(void);

extern ZONEDDATA * zd_get_ptc(void);

extern ZONEDDATA * zd_get_dissum_discap(void);

extern ZONEDDATA * zd_get_charge_behavior(void);

extern ZONEDDATA * zd_get_temp_motor(void);
unsigned int zd_get_uptime(void);

/* ctl layer */
void zd_aggr_clear(void);

int zd_aggr_line(char * line, unsigned int len);

void zd_aggr_result(char * result, unsigned int * len);

/* adaption layer */
double zd_get_speed(unsigned int * pTime);

double zd_get_current(unsigned int * pTime);

double zd_get_voltage(unsigned int * pTime);

double zd_get_temp(unsigned int * pTime);

double zd_get_braking(unsigned int * pTime);

double zd_get_steeAngle(unsigned int * pTime);

double zd_get_coolState(unsigned int * pTime);

double zd_get_heatState(unsigned int * pTime);

double zd_get_dcacSta(unsigned int * pTime);

//double zd_get_airRunSta(unsigned int * pTime);

double zd_get_fanGear(unsigned int * pTime);

double zd_get_turnDirection(unsigned int * pTime);

double zd_get_acRunSta(unsigned int * pTime);


double zd_get_readySig(unsigned int * pTime);

double zd_get_chgState(unsigned int * pTime);

double zd_get_chgDemand(unsigned int * pTime);

double zd_get_heatDemand(unsigned int * pTime);

double zd_get_chgMode(unsigned int * pTime);

double zd_get_soc(unsigned int * pTime);

double zd_get_odo(unsigned int * pTime);

CHECK_RET zd_get_fixState(void);

int zd_get_longitude(void);

int zd_get_latitude(void);

/* storage */
CHECK_RET zd_save_para(void * val, ZD_PARA para);

CHECK_RET zd_load_para(void * val, ZD_PARA para);

void zd_sync_para(void);

CHECK_RET zd_check_emmc(void);

CHECK_RET zd_sync_reportfile(int force);

void zd_print_all_fbs(void);

unsigned int zd_get_curCnt(void);

unsigned int zd_get_curDay(void);

FB_ITERATOR zd_get_iterator(void);

FILE_BLOB * zd_get_next(FB_ITERATOR iter);

char * zd_get_next_fname(FB_ITERATOR iter);

unsigned int zd_get_cnt_of_iter(FB_ITERATOR iter);

unsigned int zd_get_lastfile(char * name);

void zd_sending_confirmed(FB_ITERATOR iter);

void zd_set_working_evtfile(char * fname);

char * zd_get_next_evtfname(void);

void zd_evtsend_confirmed(char * pname);

void zd_del_all(void);

/* tools */
unsigned int zd_get_timesec(void);

char * zd_get_timestr(unsigned int sec);

void zd_time2name(char * time, char * name);

unsigned int zd_mk_time(char * timestr);

unsigned int zd_mk_day(char * timestr);

unsigned int zd_mk_cnt(char * timestr);

int get_cur_day(int offset);

/* network */

void zd_net_get_str(char * pBuf, unsigned int * pLen);

void zd_net_confirm_str(void);

void zd_net_get_evtstr(char * pBuf, unsigned int * pLen);

void zd_net_confirm_evtstr(void);

int zd_http_json_post(char * str, unsigned int slen, unsigned int server);

unsigned int zd_turn_car_type(void);

void zd_init(void);
void zd_state_shift(void);
double zd_get_motor_temp(unsigned int * pTime);
double zd_get_motor_speed(unsigned int * pTime);