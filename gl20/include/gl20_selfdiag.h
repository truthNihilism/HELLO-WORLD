#ifndef __GL20_SELFDIAG_H__
#define __GL20_SELFDIAG_H__

#include "gl20_prot.h"
#include "gl20_data.h"
#include "global.h"
#include "emmc.h"

#define GL20_MAX_SELFDIAG_INFO     50
#define GL20_SELFDIAG_DATA_INFO    0x01
#define PACK_SELFDIAG_DATA_LEN_MAX 512

#define BATT_VOL_LOWWAR_VALUE  3800 //mv


/* Type definition function message */
typedef struct
{
    union
    {
        uint16_t ErrorMsg;
        struct  
        {
            unsigned char lowVoltage         : 1;      /* 供电电压电量过低 bit0*/ 
            unsigned char highVoltage        : 1;      /* 供电电压电量过高 bit1*/
            unsigned char canNetErr          : 1;      /* canbusoff  bit2*/
            unsigned char gpsantErr          : 1;      /* 定位天线故障 bit3*/
            unsigned char posModuleErr       : 1;      /* 模块(定位模组)故障bit4*/
            unsigned char remoteComErr       : 1;      /* 远程通讯故障 bit5*/
            unsigned char emmcErr            : 1;      /* EMMC 故障（内部存储器）bit6*/  
            unsigned char innerBatErr        : 1;      /* TBOX内置备用电池故障 bit7*/  
            unsigned char simErr             : 1;      /* SIM卡故障 bit8*/  
            unsigned char lostMainBat        : 1;      /* 主电脱离bit9*/  
            unsigned char tboxLowErr         : 1;      /* TBOX 电量低报警(备用电池) bit10*/  
            unsigned char sdOrFlashErr       : 1;      /* SD/FLASH 故障（TBOX 缓存故障） bit11*/  
            unsigned char canBusComErr       : 1;      /* 车内通讯故障（ CAN 总线通讯故障） bit12*/  
            unsigned char reserve            : 3;      /* 保留bit13 ~ bit15*/ 
        };
    };
} selfdiag_msg_t;



typedef struct _selfdiag_info_t
{
    int info[GL20_MAX_SELFDIAG_INFO];
    struct _selfdiag_info_t *next;
} selfdiag_info_t;


extern  int gl20_selfdiag_report(gl20_t *gl20);
extern  int gl20_selfdiag_data_init(void);
extern  uint16_t gl20_get_selfdiag_msg(void);

#endif

