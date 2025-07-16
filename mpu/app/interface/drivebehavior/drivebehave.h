
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include "can_api.h"

#define DRB_STORE_PATH       "/mnt/sdcard/drivebehavior/"
#define DRB_STORE_FILE       "drb.bin"
#define DRB_STORE_ABSPATH    (DRB_STORE_PATH DRB_STORE_FILE)
#define DRB_STORE_NUM        (128)

typedef enum _DRB_RET
{
    RET_SUCCESS,
    RET_FAILED,
    RET_SUFFICE,
    RET_PRE_SUFFICE,
    RET_N_SUFFICE
}DRB_RET;

typedef enum _DRB_FLAG
{
    NO_REPORT = 0,
    ENTRY_REPORT = 1,
    EXIT_REPORT = 2,
    MULTI_REPORTS = 4
}DRB_FLAG;

/* state of the can source */
typedef enum _DRB_STATE
{
    DRB_STATE_IDLE,
    DRB_STATE_ENTERED,
    DRB_STATE_EXITED
}DRB_STATE;

typedef enum _DRB_BLOCK_ID
{
    NULL_ID = 0,
    OVER_SPEED_ID = 1,
    EXT_OVER_SPEED_ID,
    RAPID_BRAKE_ID,
    RAPID_ACC_ID,
    RPM_OVERRUN_ID,
    N_GEAR_GLIDE_ID,
    DRIVE_IN_LOW_BATTEMP_ID,
    BRAKE_FOR_LONGTIME_ID,
    BRAKE_WHEN_STATIONED_ID,
    POUNDING_ON_PEDAL_ID,
    UNTIED_SEATBELT_ID,
    FATIGUE_DRIVE_ID,
    HANDBRAKE_DRIVE_ID,
    MAX_ID
}DRB_BLOCK_ID;

typedef struct _DRB_COMMON
{
    uint32_t startTime;
    uint32_t stopTime;
    uint32_t startLongitude;
    uint32_t startLatitude;
    uint32_t stopLongitude;
    uint32_t stopLatitude;
}DRB_COMMON;

typedef struct _DRB_BLOCK
{
    uint16_t   blkId; /* defaults to NULL_ID that means this block is not occupied */
    uint8_t    dataLen;
    DRB_COMMON common;
    uint8_t    data[10];
    uint32_t   state;
    uint32_t   waitCnt;
}DRB_BLOCK;

/* data block id 1, over speed */
typedef struct _OVER_SPEED
{
    uint32_t   minSpd;
    uint32_t   maxSpd;
    uint16_t   mileage;
}OVER_SPEED;

/* data block id 2, extremely over speed */
typedef struct _EXT_OVER_SPEED
{
    OVER_SPEED data;
}EXT_OVER_SPEED;

/* data block id 3 */
typedef struct _RAPID_BRAKE
{
    uint32_t maxspd;
    uint32_t minspd;
    uint16_t mileage;
}RAPID_BRAKE;

/* data block id 4 */
typedef struct _RAPID_ACC
{
    uint32_t minspd;
    uint32_t maxspd;
    uint16_t mileage;
}RAPID_ACC;

/* data block id 5 */
typedef struct _RPM_OVERRUN
{
    uint32_t minrpm;
    uint32_t maxrpm;
    uint16_t mileage;
}RPM_OVERRUN;

/* data block id 6 */
typedef struct _N_GEAR_GLIDE
{
    uint16_t mileage;
}N_GEAR_GLIDE;

/* data block id 7 */
typedef struct _DRIVE_IN_LOW_BATTEMP
{
    uint16_t mileage;
}DRIVE_IN_LOW_BATTEMP;

/* data block id 8 */
typedef struct _BRAKE_FOR_LONGTIME
{
    uint16_t mileage;
}BRAKE_FOR_LONGTIME;

/* data block id 9 */
/* no data block required */

/* data block id 10 */
typedef struct _POUNDING_ON_PEDAL
{
    uint16_t mileage;
}POUNDING_ON_PEDAL;

/* data block id 11 */
typedef struct _UNTIED_SEATBELT
{
    uint16_t mileage;
}UNTIED_SEATBELT;

/* data block id 12 */
typedef struct _FATIGUE_DRIVE
{
    uint16_t mileage;
}FATIGUE_DRIVE;

/* data block id 13 */
typedef struct _HANDBRAKE_DRIVE
{
    uint16_t mileage;
}HANDBRAKE_DRIVE;

struct DRB_OP;

typedef DRB_RET (*CONDITION)(void * op);
typedef CONDITION ENTRY_CONDITION;
typedef CONDITION EXIT_CONDITION;
typedef void (*TICK)(void * op);
typedef void (*RESET)(void * op);

typedef struct _DRB_OP
{
    /* attributes */
    DRB_BLOCK_ID     id;
    uint32_t         flags;
    uint32_t         len;
    
    /* entry control */
    DRB_STATE        state;
    
    /* resources */
    DRB_BLOCK *      blocks[2];

    /* operations */
    ENTRY_CONDITION  entryCond;
    EXIT_CONDITION   exitCond;
    TICK             tick;
    RESET            reset;

    /* vars */
    double           mileage;
    double           mileageInEntry;
    uint32_t         minspdInEntry;
    uint32_t         maxspdInEntry;
}DRB_OP;

/* Tsp section */
typedef enum _DRB_TSP_FLAG
{
    NOT_OCCUPIED       = 0,
    DATA_READY         = 1,
    RPT_IN_PROGRESS    = 2,
    REPORTED_SUCCESS   = 3
}DRB_TSP_FLAG;

typedef struct _DRB_TSP_ITEM
{
    /* store control */
    uint32_t         magic;
    
    /* tsp control */
    uint32_t         rptCnt;  /* times this item has been tried to be reported */
    uint32_t         flags;   /* 0: not occupied  1: data ready  2: report in progress  3: reported */
    uint32_t         genTime; /* time of when this item was generated */
    uint32_t         dataLen; /* actual len of data[] */
    
    /* data */
    uint8_t          blkCnt;
    uint8_t          data[960]; /* drive behavior data blocks */
}DRB_TSP_ITEM;

/* Storage section */
typedef struct _DRB_STORE_ITEM
{    
    union
    {
        DRB_TSP_ITEM item;
        uint8_t      data[1024]; /* drive behavior data blocks */
    };
}DRB_STORE_ITEM;

void drb_tsp_flush(void);
void drb_tsp_confirm(void);
uint32_t drb_tsp_get_item(uint8_t * buf, uint32_t * len, uint32_t * dataTime);
uint32_t drb_tsp_push_to_buf(DRB_BLOCK * block, uint32_t cnt);
void drb_tsp_dump(void);

double drb_get_speed(unsigned int * pTime);
double drb_get_rpm(unsigned int * pTime);
double drb_get_braking(unsigned int * pTime);
double drb_get_fuelPedal(unsigned int * pTime);
double drb_get_fwd_warning(unsigned int * pTime);
double drb_get_backward_warning(unsigned int * pTime);
uint8_t drb_get_gear(unsigned int * pTime);
double drb_get_bat_temp(unsigned int * pTime);
double drb_get_seatbelt(unsigned int * pTime);
double drb_get_handbrake(unsigned int * pTime);
DRB_RET drb_get_fixState(void);
int drb_get_longitude(void);
int drb_get_latitude(void);

