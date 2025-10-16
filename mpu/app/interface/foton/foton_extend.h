#ifndef __FOTON_EXTEND_H_
#define __FOTON_EXTEND_H_

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "list.h"
#include "foton.h"
#include "init.h"
#include "time.h"
#include "com_app_def.h"

#define FT_EXTEND_PROCTOL_VERSION               CUSTOM_EXTENSION_MAJOR_VER     //?????????
#define FT_EXTEND_PROCTOL_SUB_VERSION           CUSTOM_EXTENSION_MINOR_VER    //??????????

#define FT_EXTEND_UP_COMMAND                    0xFE
#define FT_EXTEND_UP_ANSWER                     0x01

#define FT_EXTEND_UP                            0x0E
#define FT_EXTEND_DOWN                          0x84
#define FT_EXTEND_DOWN_ACK_UP                   FT_EXTEND_DOWN

#define FT_MAX_EXTEND_NODE                      500
#define FT_EXTEND_TMOUT                         800  /*0.8s*/
#define FT_EXTEND_PACK_TMOUT                    1500 /*1.5s*/
#define FT_INFOCOLLECT_TMOUT                    1000 /*1s*/

#define STBIT(a,b)                              (a |= (1<<b))
#define CLBIT(a,b)                              (a &= ~(1<<b)) 
#define ISBITSET(a,b)                           (a & (1<<b))   //???? a ?? b ???? 1

#define FT_EXTEND_CACHE_PATH                    COM_SDCARD_DIR"/foton/"
#define FT_EXTEND_CACHE_SIZE                    (1 << 16)
#define FT_EXTEND_CACHE_MASK                    (FT_EXTEND_CACHE_SIZE - 1)
#define FT_EXTEND_CACHE_GRADE                   6

#define TBOX2TSP_POWER_DIAG_RPT                 0x8104//上电诊断
#define TBOX2TSP_SELFCHK_RPT                    0x8109//TBOX故障状态
#define TBOX2TSP_LOCK_OFFLINE_RPT               0x858B//锁车下线结果上报
#define TBOX2TSP_EVENT_UP_REPORT                0x8303//事件上报
#define TBOX2TSP_CANMSG_REPORT                  0x8103//CAN数据采集上传

#define FOTA_CUST_MSGID_VEHI_INFO      0x879F
#define FOTA_CUST_MSGID_TASK_NTFY      0x079E
#define FOTA_CUST_MSGID_UPGST_RPT      0x8788

#define FT_RTC_WAKEUP_SELF_CHECK   				0x0040
#define FT_F_CHARGE_WKUP_SELF_CHECK   		    0x0100
#define FT_S_CHARGE_WKUP_SELF_CHECK   			0x0200

#define HREAT_DIFFE             				1000

#define FT_EXTEND_UP                            0x0E

enum
{
    FTEX_WAKE_SRC_RTC  = 16,
    FTEX_WAKE_F_CHARGE = 20,
    FTEX_WAKE_S_CHARGE = 21,
};

typedef struct
{
    uint8_t  data[1024];
    uint32_t len;
    int     cust_msgid;
    uint32_t seq;
    uint32_t type;
    int ack;
    int dir;
    uint64_t time;
    uint8_t trys;
    int flowid;
    list_t *list;
    list_t  link;
} FT_EXT_DATA_PKG_STRUCT;

enum
{
    node_insert_before,
    node_insert_after,
};

enum
{
    SELF_CHECK_INIT,
    SELF_CHECK_WAKEUP_SRC,
    SELF_CHECK_GPS_STATUS,         //��λ
    SELF_CHECK_LOGIN_STATUS,       //�ϱ�
    SELF_CHECK_IGNON,               //IGN-ON, keep selfcheck report, period 60S
    SELF_CHECK_CHARGE_STATUS,
    SELF_CHCK_MAX,
};

typedef struct
{
	int length;
	unsigned char buff[1024];
}SELF_CHECK_DATA_STRUCT;

extern char     srv_evt_enable;
extern int      ft_allow_sleep;
extern int      ft_is_allow_login;
extern int      ft_self_check_allow_login;
extern uint8_t  logout_flag;

void ft_init_self_check(void);
int ft_extend_init(INIT_PHASE phase);
int ft_do_ext_data_send(ft_stat_t *state);
int ft_extend_do_timeout_chk(ft_stat_t *state);
void ft_do_self_check(ft_stat_t *state);
int ft_do_logout_check(void);
void ft_do_logout_flag(void);
void ft_init_logout_flag(void);
char get_ft_self_check_status(void);
uint32_t ft_power_diag_data_do_pkg(char* buf,int length);
extern uint32_t ft_lc_event_pack_report(unsigned char* buf,int length);

extern int ft_extend_ctrl_do_send(unsigned char* data , int length , unsigned short event_id ,unsigned char dir);
extern int ft_ext_data_cache_save_all(void);

extern void ft_ext_tire_init();
extern uint32_t ft_ext_tire_canmsg_analysis( uint32_t canid , uint8_t* msg);//̥ѹ���Ľ���
extern int ft_ext_tire_info_immly_report(ft_stat_t *state);                 //̥ѹ���������ϱ�
extern int ft_do_ext_data_send(ft_stat_t *state);
extern int ft_ext_tire_press_canevtag( uint64_t cur_time );
extern void ft_ext_set_tire_immly_report_st(char value);
extern char ft_ext_get_tire_immly_report_st();
#endif