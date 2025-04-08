#ifndef ModuleIDPS_SERVICEIMPL_HPP_
#define ModuleIDPS_SERVICEIMPL_HPP_

#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>

#define     IDPS_REQ_LEN    2048

typedef enum{
    IDPS_TYPE_VSOC = 0,        // 心跳信息
    IDPS_TYPE_PLAT,             // 平台命令
    IDPS_TYPE_VEHINFO,          // 车辆信息
    IDPS_TYPE_STATUSINF,        // 获取状态信息
    IDPS_TYPE_CANMSG,           // CAN转发
}EN_IDPS_TYPE;

typedef enum{
    IDPS_ERR_SUCCESS = 0,       
    IDPS_ERR_NET = -1,          	// 网络异常
    IDPS_ERR_NOCONNECT = -2,    	// 平台未连接
    IDPS_ERR_DATALEN = -3,     		// 数据长度错误
    IDPS_ERR_TSP_ACK = -4,      	// 平台ack超时
    IDPS_ERR_TSP_TIMEOUT = -5,      // 平台上报超时
    IDPS_ERR_SERVER_BUSY = -6,   	// 服务端繁忙
    IDPS_ERR_UNKNOWN = -7,      	// 未知错误
}EN_IDPS_ERR;


typedef struct{
    struct request{
        EN_IDPS_TYPE type;  
        uint16_t len; 
    }header;
    uint8_t data[IDPS_REQ_LEN];
}idps_request_t;

typedef struct{
    struct response
    {
        EN_IDPS_TYPE type;
        EN_IDPS_ERR result;
        uint16_t len;
    }header;
    uint8_t data[IDPS_REQ_LEN];
    
}idps_response_t;



typedef int32_t (*ModuleIDPS_Request_cb_f)(const uint8_t *req, uint32_t req_len);

int32_t ModuleIDPS_register_server(void);
int32_t ModuleIDPS_Request_register(ModuleIDPS_Request_cb_f Request_funptr);
int32_t ModuleIDPS_Response_broadcast(const uint8_t *res, uint32_t res_len);

#ifdef __cplusplus
}
#endif

#endif // ModuleUDSServer_SERVICEIMPL_HPP_
