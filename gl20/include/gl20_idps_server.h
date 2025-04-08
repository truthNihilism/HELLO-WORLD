#ifndef __GL20_IDPS_SERVER_H__
#define __GL20_IDPS_SERVER_H__

#include "ModuleIDPSServiceImpl.h"
#include "ModuleGNSSClientImpl.h"

#define PACK_IDPS_DATA_LEN_MAX 		(3072)		/*数据长度最大值*/
#define PACK_IDPS_FUNC_EN		1	

#define IDPS_CANMSG_ID	(0x6E7)
/*gl20 idps struct*/
typedef struct
{
    uint8_t  data[PACK_IDPS_DATA_LEN_MAX];		/*存放idps请求*/
    uint32_t len;								/*请求的长度*/
    uint64_t timestamp;							/*时间戳*/
    list_t *list;								/*链表节点指针*/
    list_t  link;								/*链表节点*/
} gl20_idps_pack_t;


typedef enum
{ 
    IDPS_STATE_IDLE  = 0, 
	IDPS_STATE_VSOC_SENDING,
	IDPS_STATE_SCH_SENDING,
    IDPS_STATE_STATUSINF_SENDING,
    IDPS_STATE_ACK,
    IDPS_STATE_TIMEOUT,
    IDPS_STATE_BUSY,
    IDPS_STATE_MAX ,
} IDPS_STATUS_REQ;

typedef enum
{ 
    IDPS_STATE_REPORT_IDLE  = 0, 
	IDPS_STATE_REPORT_SENDING,
    IDPS_STATE_REPORT_TIMEOUT,
    IDPS_STATE_REPORT_FAILED,
    IDPS_STATE_REPORT_SUCCESS,
    IDPS_STATE_REPORTMAX ,
} IDPS_STATUS_REPORT;

typedef struct{
    uint8_t usb_status;         /* USB连接状态 */
    uint8_t ble_status;         /* 蓝牙连接状态 */
    uint8_t wifi_status;        /* wifi连接状态 */
    uint8_t wifi_apstaus;       /* wifi AP连接状态 */
    uint8_t net_connect;        /* 4G/5G连接状态 */
    uint8_t tsp_connect;        /* TSP状态 */
    uint8_t adb_status;         /* ADB连接状态 */
    uint8_t uart_status;        /* 串口连接状态,暂无实现，保留 */
    uint8_t gps_valid;          /* gps定位有效性 0:无效 1:有效 */
    double gps_longitude;       /* gps 经度 */
    double gps_latitude;        /* gps 纬度 */
}idps_status_info_t;
	 
typedef struct{
    uint32_t msid;
    struct {
        uint8_t port;
        uint8_t size;
        uint8_t invalid;
        uint8_t state;
    };
    uint64_t time;
    union {
        uint8_t  da08[64];
        uint32_t da32[16];
        uint64_t da64[8];
    };
}idps_canmsg_info_t;


typedef struct
{
	uint16_t len;
	uint8_t  data[PACK_IDPS_DATA_LEN_MAX];
}idps_req_info_t;


typedef enum 
{
    IDPS_IDLE    	 = 0, /* 空闲 */
    IDPS_HANLDING    = 1, /* 正在处理请求 */
		
}IDPS_REQ_STATUS;

typedef enum 
{
    NET_NOT_OK    	 = 0, /* 空闲 */
    NET_OK    		 = 1, /* 正在处理请求 */
		
}GL20_NET_STATUS;

typedef enum 
{
    MQTT_DISCONNETCT    	 = 0, /* 空闲 */
    MQTT_CONNECT    		 = 1, /* 正在处理请求 */
		
}GL20_MQTT_STATUS;

#if PACK_IDPS_FUNC_EN
extern int gl20_idps_rec_handle(gl20_t *gl20);
extern int idps_server_init(void);
extern int idps_search_response(void);
extern int gl20_idps_vsoc_report(gl20_t *gl20);
extern int gl20_idps_recv_vsoc_response_parse(MainParam *p_msg_MainParam,uint8_t *buf, uint32_t length);
extern int INST_SEND_MSG_idps(idps_response_t *resp);
extern int gl20_idps_data_init(void);
extern void idps_report_status_set(uint32_t status);
extern uint32_t idps_report_status_get(void);
extern void idps_gpsstatus_update(GNSS_DATA *gpsdata);
extern void idps_tspstatus_update(gl20_t *stat);
extern void idps_netstatus_update(gl20_state_t *stat);
extern void idps_status_update(unsigned int paramid, paramer_struct *arg1);

#endif
#endif


