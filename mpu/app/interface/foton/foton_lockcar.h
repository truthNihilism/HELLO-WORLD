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
#include "init.h"
#include "log_038.h"
#include "list.h"
#include "can_api.h"
#include "gps_api.h"
#include "foton.h"
#include "foton_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "../support/protocol.h"
#include "dev_rw.h"
#include "dir.h"
#include "diag.h"
#include "rds.h"
#include "dev_api.h"
#include "foton_data.h"
#include "sock_api.h"

#define TIMESTAMP_LENGTH 6
#define FOTON_LC_MAJOR_VER 0x3
#define FOTON_LC_MINOR_VER 0x1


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
		struct             //用ID= 0xF1回mpu
        {
            uint8_t  _04_pfm_type;  /*****0：绑定    1：解绑****/
        } __attribute__((packed));
		
		/*mpu下发锁车命令给mcu*/
        struct              //用ID= 0xF1回mpu
        {
            uint8_t  _05_pfm_type;
            uint16_t _05_limit_max;
            uint8_t  _05_limit_type;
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
    };
}__attribute__ ((packed)) foton_lc_spi_cmd;
typedef struct
{
    uint16_t flowid; //flowid actually occupies 2 bytes
    foton_lc_spi_cmd cmd;
}__attribute__ ((packed)) foton_lc_sync_msg;

extern int ft_pack_head(int type, int dir, uint8_t *buf);
extern int ft_checksum(uint8_t *data, int len);
extern int foton_msg_data(ft_stat_t *state,foton_lc_spi_cmd *result);
extern int foton_msg_data_resp_vcustate(ft_stat_t *state,foton_lc_spi_cmd *result);
extern int foton_msg_data_resp_key(ft_stat_t *state,foton_lc_spi_cmd *result);
extern int ft_hand_resp_query_key(ft_stat_t *state,foton_lc_spi_cmd *result);
extern void foton_engine_msg_check(CAN_MSG * pMsg);
extern void foton_reset_lock_flag(void);


#endif




