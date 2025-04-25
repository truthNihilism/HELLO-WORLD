#ifndef __GL20_TRIP_H__
#define __GL20_TRIP_H__

#include "gl20_prot.h"
#include "gl20_data.h"

/* GEELY TRIP data  type */
#define GL20_TRIP_DATA_INFO    0x01
#define GL20_MAX_TRIP_INFO     10


/* trip information index */
#define TRIP_POWERMODE         0x00
#define TRIP_VINF_SPEED        0x01
#define TRIP_VINF_ODO          0x02
#define TRIP_VINF_FUEL         0x03
#define TRIP_VINF_ELECSUMP     0x04 
#define TRIP_VINF_ELECREGEN    0x05
#define TRIP_VINF_FUELPERCENT  0x06
#define TRIP_VINF_TOTALGAS     0x07


typedef enum
{
    TRIP_IDLE   = 0,
    TRIP_START,
    TRIP_END
} TRIP_STS;

typedef enum
{
    IDLE_NO   = 0,
    IDLE_START,
    IDLE_END,
}IDLE_ST;

typedef struct _trip_msg_t
{
    uint8_t trip_sts;
    uint8_t pwr_sts; /*车辆运行状态*/
    uint32_t speed;

    /*idle st*/
    uint8_t  idleSt;
    uint32_t idleSpeed;
    uint64_t idleStartTime;
    uint64_t idleEndTime;
    uint64_t idleCumulaTime;

    int64_t startTime;
    gl20_postion_t startPosition;
    int32_t startODO;
    int32_t startFuel;
    int32_t startElectConsumption;
	int32_t startElectRegenertion;
    int32_t startFuelPercent;
    
    int64_t endTime;
    gl20_postion_t endPosition;
    int32_t endODO;
    int32_t endFuel;
    int32_t endElec;
	int32_t endElectConsumption;
    int32_t endElecRegeneration;
	int32_t endFuelPercent;
	double  totalFuelGas;
}trip_msg_t;


typedef struct _trip_info_t
{
    int info[GL20_MAX_TRIP_INFO];
    struct _trip_info_t *next;
} trip_info_t;


extern  int gl20_trip_report(gl20_t *gl20);
#endif

