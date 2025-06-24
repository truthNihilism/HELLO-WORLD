#ifndef __FOTON_LOCKCAR_H__
#define __FOTON_LOCKCAR_H__

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>	
#include <pthread.h>
#include <sys/time.h>
#include <limits.h>        /* for CHAR_BIT */
#include "com_app_def.h"
#include "init_038.h"
#include "log_038.h"
#include "list_038.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "sock_api.h"

#define TIMESTAMP_LENGTH                6
#define PACKAGE_TIMESTAMP_LEN           6
#define FOTON_LC_MAJOR_VER CAN_BUS_DATA_OR_LC_DATA_MAJOR_VER   // 锁车协议 v6.2 
#define FOTON_LC_MINOR_VER CAN_BUS_DATA_OR_LC_DATA_MINOR_VER

#define SCOM_LOCK_MSG_LEN 32

typedef enum
{
    CL_SIG_VALUE_DEFAULT = 0,
    CL_SIG_VALUE_PARA_SYNC,
    CL_SIG_VALUE_GET_RST,
}CL_SIG_VALUE_TYPE;
typedef struct
{
    uint8_t _lc_bind_st;        //绑定状态
    uint8_t _lc_lock_st;        //锁车状态
    uint8_t _lc_bind_from;      //绑定指令来源
    uint8_t _lc_lock_check_st;  //锁车验证状态
    uint8_t _lc_offline_st;//下线状态
    uint8_t _lc_auto_lock_st;//自动锁车状态
    uint8_t _lc_vcu_version; // VCU类型
}_F001_CMD_T;

typedef struct
{
    uint8_t _lc_can_bind;//can 绑定指令
}_F002_CMD_T;

typedef struct
{
    uint8_t _858B_cmd_type;
    uint8_t _858B_test_rl;
    uint8_t _858B_tbox_status;
}_858B_CMD_T;

#pragma pack(1)
typedef struct
{
    uint8_t _8303_time[6];
    uint16_t _8303_eventid;
    uint16_t _8303_length;
    uint8_t _8303_data;
}_8303_CMD_T;
#pragma pack(0)


/*  MPU给MCU下发的变量都是以_0X开头、MCU给MPU上报的变量都是以_Fx开头(x~(1~10))*/
typedef struct
{
    /**
     * msgid:必选
     * usrlen:必选
     * SPI通信时至少4个字节（msgid+usrlen）
     * 根据msgid的不同来填写union中对应结构体的数据
     */
    uint16_t msgid;
    uint16_t usrlen;
    //TODO Lock car state machine data
    union
    {
        uint8_t usrdat[508];
        /*用于mcu回复 绑定 锁车的操作*/
        struct
        {
            //uint8_t  _F1_type_id;     //mpu下发的04和05
            uint8_t  _F1_pfm_type;    //操作类型
            uint8_t  _F1_pfm_rst;     //执行结果
            uint8_t  flowid_time[6];  // 平台下发的流水时间
        } __attribute__((packed));
        
        /* mcu 需要在上电的时候或者状态报文变化的时候上发*/
        struct
        {
            uint8_t  _F2_lock_type;    //操作类型
            uint8_t  _F2_vcu_valid;    //VCU状态是否有效
            uint8_t  _F2_vcu_len;
            uint8_t  _F2_vcu_state[8];
        } __attribute__((packed));

        /*   非平台下发绑定锁车控制状态上报     */
        struct 
        {
            uint8_t  _F4_pfm_type;    //操作类型
            uint8_t  _F4_pfm_rst;     //执行结果
        } __attribute__((packed));

        /*   握手结果上报 绑定之后，每次上电上报*/
        struct 
        {
            uint8_t  _F5_lock_type;    //操作类型
            uint8_t  _F5_hand_rst;    //操作类型
            uint8_t  _F5_lock_ver;     //执行结果
        } __attribute__((packed));

        /*   非平台下发绑定锁车控制状态上报            ,上电上报一次*/
        struct              
        {
            uint8_t  _F6_lock_state;    //锁车支持状态
            uint8_t  _F6_tbox_state;    //操作类型
        } __attribute__((packed));

        /* mpu下发06的应答 */
        struct 
        {
            uint16_t  _F7_limit_max;    //锁车支持状态
            uint8_t  _F7_lock_type;    //操作类型
            uint8_t  _F7_vcu_valid;    //VCU状态是否有效
            uint8_t  _F7_vcu_len;
            uint8_t  _F7_vcu_state[8];	
        }__attribute__((packed));
        
        /*mpu下发07的应答*/
        struct
        {
            uint8_t  _F8_key_len;
            uint8_t  _F8_key[8];
        }__attribute__((packed));

        /*mpu下发08的应答*/
        struct 
        {

            uint8_t  _F9_pfm_rst;     //执行结果
        } __attribute__((packed));
        
        struct
        {
            uint8_t  _01_lock_id[8];
        } __attribute__((packed));
        /*mpu下发绑定命令给mcu*/
        struct                      //用ID=0xF1回mpu
        {
            uint8_t  _04_pfm_type;  /*****0：绑定    1：解绑****/
            uint8_t  _04_flowid_time[6]; // 平台下发的流水时间
        } __attribute__((packed));
        struct  // 83 -> 04 下行数据应答   add 20231013 锁车新需求
        {
            uint8_t  _8304_pfm_type;   // 操作类型
            uint8_t  _8304_pfm_rst;   // 应答结果
            uint8_t  _8304_flowid_time[6]; 
        } __attribute__((packed));
        /*mpu下发锁车命令给mcu*/
        struct              //用ID= 0xF1回mpu
        {
            uint8_t  _05_pfm_type;
            uint16_t _05_limit_max;
            uint8_t  _05_limit_type;
            uint8_t  _05_emergencyunlock_flag;  // 紧急解锁标志
            uint8_t  _05_flowid_time[6]; // 平台下发的流水时间
        } __attribute__((packed));
        struct  // 83 -> 05 下行数据应答   add 20231013 锁车新需求
        {
            uint8_t  _8305_pfm_type;       // 操作类型
            uint8_t  _8305_pfm_rst;       // 应答结果
            uint8_t  _8305_flowid_time[6]; 
        } __attribute__((packed));
        /*mpu下发查询锁车状态*/
        struct        //ID = F7 应答
        {
            uint8_t  _06_pfm_type;
        } __attribute__((packed));
        /*mpu下发查询初始秘钥*/
        struct        //ID = F8 应答 
        {
            uint8_t  _07_pfm_type;
        } __attribute__((packed));
        /*mpu下发初始秘钥*/
        struct        //ID = F9 应答 
        {
            uint8_t  _08_key[8];
        } __attribute__((packed));
        /*sync lock car relevant information ,MCU to MPU*/
        _F001_CMD_T cmd_F001;
        /*can bind infor ,MPU to MCU*/
        _F002_CMD_T cmd_F002;
        /*can lock bind card ,MPU to MCU*/
        _858B_CMD_T cmd_858B;
        /*can instrument ,MPU to MCU*/
        _8303_CMD_T cmd_8303;
    };
}__attribute__ ((packed)) foton_lc_spi_cmd;
typedef struct
{
    uint16_t flowid; //flowid actually occupies 2 bytes
    foton_lc_spi_cmd cmd;
}__attribute__ ((packed)) foton_lc_sync_msg;

typedef struct LC_LOGSTR
{
    unsigned char log_msg[248];
    unsigned short msg_len;
}LC_LOGSTR;

typedef enum 
{
    SCOM_LC_OK = 0,
    SCOM_LC_FAILD_PARAID_NOT_FIND,
    SCOM_LC_FAILD_PARAINF_TOOLONG,
    SCOM_LC_FAILD_PARAINF_TOOSHORT,
    SCOM_LC_FAILD_PARARES_TOOLONG,
    SCOM_LC_FAILD_PARARES_TOOSHORT,
    SCOM_LC_PARA_ERROR,
    SCOM_LC_SEND_FAILD,
    SCOM_LC_BUSY,
    SCOM_LC_TMO,
    SCOM_LC_UNKNOW
}scom_lockmsg_errcode_e;
  
typedef struct 
{
    unsigned char flowid;
    unsigned char usedflag;
    unsigned int result;
    unsigned int msglen;
}__attribute__ ((packed)) scom_tl_lockmsg_header_t; 

typedef struct 
{
    scom_tl_lockmsg_header_t header;
    unsigned char data[SCOM_LOCK_MSG_LEN];
}__attribute__ ((packed)) scom_tl_lock_msg_t; 

typedef struct
{
    unsigned char bind;//终端绑定状态
    unsigned char lock;//终端锁车状态
    unsigned char bind_cmd_from;//绑定指令来源 F107
    unsigned char lock_check_st;//锁车下线检测 F107
    unsigned char auto_lock_st; //自动锁车状态 FE17
    unsigned char offline_st;   //锁车下线状态
}foton_lc_infor;

enum
{
    UNBIND = 0,
    BIND,
    BIND_RESERVE,
    BIND_NOCARE,
};

enum
{
    UNLOCK = 0,
    LOCK,
    LIMIT,
    LOCK_RESERVE,
};

typedef struct
{
    unsigned char bindst;//终端绑定状态
    unsigned char lockst;//终端锁车状态 
    unsigned char reserve[8];
}__attribute__ ((packed)) mcu_lc_para_back_t;

extern int ft_pack_head(int type, int dir, uint8_t *buf);
extern int ft_checksum(uint8_t *data, int len);
extern int foton_msg_data(ft_stat_t *state,foton_lc_spi_cmd *result,unsigned char * timestamp, unsigned int timestamp_len);
extern int foton_msg_data_resp_vcustate(ft_stat_t *state,foton_lc_spi_cmd *result);
extern int foton_msg_data_resp_key(ft_stat_t *state,foton_lc_spi_cmd *result);
extern int ft_hand_resp_query_key(ft_stat_t *state,foton_lc_spi_cmd *result);
extern void foton_engine_msg_check(CAN_MSG * pMsg);
extern void foton_reset_lock_flag(void);
extern void scom_locktypecmd_receive(unsigned char * data,unsigned int len);

extern void ft_lock_car_report(ft_stat_t *state);
void ft_lock_car_event_poll(ft_stat_t *state);
int foton_lc_init(int phase);
#endif
