#ifndef __DIAG_COMM_H__
#define __DIAG_COMM_H__

#include <inttypes.h>
#include <semaphore.h>
#include "remote_diag.h"

#define DOIP_SYN_REQ

typedef enum
{
    DOIP_OK = 0,
    DOIP_TIMEOUT,
    DOIP_ERROR,
    DOIP_NEGATIVE_RESPONSE,
    DOIP_CHL_OVERFLOW ,
    DOIP_REG_CALL_FAILD,
    DOIP_DAT_INIT_FAILD,
    DOIP_LINKOPEN_FAILD,
    DOIP_LINKCLOSE_FAILD,
    DOIP_ROUTEACTIVE_FAILD,
    DOIP_RESPONSE_ERROR,
}DOIP_ERR_EM;

/* 接收DOIP响应中user data数组最大长度 */
#define OTA_DOIP_MAX_USRDAT_SZIE                256
/* 接收DOIP响应整个数据包数组的最大长度 */
#define OTA_DOIP_MAX_DATA_SIZE                  (OTA_DOIP_MAX_USRDAT_SZIE+2+2)
/* DoIP每个通道最大支持缓存条数 */
#define OTA_DOIP_MAX_CHL_CACHE_NUMS             8 //60

#define DOIP_REQ_NO_PENDING                     0
#define DOIP_REQ_PENDING                        1

/* doip解析后的响应数据 */
typedef struct
{
    uint32_t pid;                           /* 应答ECU的物理地址 */
    uint32_t rid;                           /* 应答ECU的响应地址 */
    uint8_t dat[OTA_DOIP_MAX_USRDAT_SZIE]; /* 应答数据 */
    uint32_t dlc;                          /* 应答数据长度 */
} doip_usr_dat_t;

/* doip通道参数及缓存信息 */
typedef struct
{
    sem_t *sem;                                        /* doip数据接收通知信号量 */
    uint8_t get;                                       /* doip缓存数据头下标 */
    uint8_t put;                                       /* doip缓存数据尾下标 */
    doip_usr_dat_t cache[OTA_DOIP_MAX_CHL_CACHE_NUMS]; /* doip接收缓存数据 */
    uint8_t ip[16];                                    /* 当前通道连接的ECU件ip地址 */
    uint32_t wait_pid;                                 /* doip等待的ecu物理地址 */
    uint16_t linkst;                                   /* doip链路状态 */
    uint8_t pending;                                   /* 78等待状态 */
} DOIP_CHLCFG_T;

#ifdef DOIP_SYN_REQ
DOIP_ERR_EM ota_doip_send(uint8_t mode, char *net_name, char *ecu_name, uint32_t target_adr, unsigned char *txbuf, uint32_t txlen);
DOIP_ERR_EM ota_doip_recv(uint32_t *target_adr, uint8_t *rxbuf, uint32_t *rxlen, uint32_t tmo);
DOIP_ERR_EM diag_doip_send_recv(uint8_t mode, char *net_name, char *ecu_name, uint32_t target_adr, unsigned char *txbuf, uint32_t txlen, unsigned char *rxbuf, uint32_t *rxlen, uint32_t tmo);
#else
#define diag_doip_send_recv(mode,net_name,ecu_name,target_adr,txbuf,txlen,rxbuf,rxlen,tmo)  0
#endif //end of DOIP_SYN_REQ


void moduleUDSClient_Response(const uint8_t *res, uint32_t *res_len);
int diag_can_get_ecu_name_my(unsigned char index, char *name);
uint8_t diag_can_get_ecu_num(void);
int diag_can_client_req(int netid,char *name,char *net_name,unsigned char *data,unsigned int size ,
                                    unsigned char *res_buf,unsigned int *rsize);                               
int diag_can_get_ecu_netn_my(char *ecu_name,uint8_t ecu_name_len,char *netn_name,unsigned *physID,unsigned *respID);
int diag_can_request_set_client(char *ecu_name);
int diag_can_request_close(char *ecu_name);
void rmtdiag_save_diag_param(void);

int diag_doip_request_open_client(char *net_name, char *ecu_name);
int diag_doip_request_close_client(char *net_name, char *ecu_name);
int diag_doip_client_req(unsigned char reqmode, char *net_name, char *ecu_name, unsigned char *data, unsigned int size);

#endif
