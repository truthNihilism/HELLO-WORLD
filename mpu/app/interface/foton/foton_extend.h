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

#define FT_EXTEND_PROCTOL_VERSION               4     //协议主版本号
#define FT_EXTEND_PROCTOL_SUB_VERSION           10    //协议修订版本号

#define FT_EXTEND_UP                            0x0E
#define FT_EXTEND_DOWN                          0x84

#define FT_MAX_EXTEND_NODE                      500
#define FT_EXTEND_TMOUT                         800  /*0.8s*/
#define FT_EXTEND_PACK_TMOUT                    1500 /*1.5s*/
#define FT_INFOCOLLECT_TMOUT                    1000 /*1s*/

#define STBIT(a,b)                              (a |= (1<<b))
#define CLBIT(a,b)                              (a &= ~(1<<b)) 

#define FT_EXTEND_CACHE_PATH                    COM_SDCARD_DIR"/foton/"
#define FT_EXTEND_CACHE_SIZE                    (1 << 16)
#define FT_EXTEND_CACHE_MASK                    (FT_EXTEND_CACHE_SIZE - 1)
#define FT_EXTEND_CACHE_GRADE                   6

#define TBOX2TSP_POWER_DIAG_RPT                 0x8104//上电诊断
#define TBOX2TSP_SELFCHK_RPT                    0x8109//TBOX故障状态

#define FT_RTC_WAKEUP_SELF_CHECK   				0x0040
#define HREAT_DIFFE             				1000

#define FT_EXTEND_UP                            0x0E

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
    SELF_CHECK_GPS_STATUS,         //定位
    SELF_CHECK_LOGIN_STATUS,       //上报
    SELF_CHECK_IGNON,               //IGN-ON, keep selfcheck report, period 60S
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


void ft_init_self_check(void);
int ft_extend_init(INIT_PHASE phase);
int ft_do_ext_data_send(ft_stat_t *state);
int ft_extend_do_timeout_chk(ft_stat_t *state);
void ft_do_self_check(ft_stat_t *state);
uint32_t ft_power_diag_data_do_pkg(char* buf,int length);

#endif