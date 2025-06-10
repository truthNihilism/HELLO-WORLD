#ifndef ModuleUDSClient_CLIENTIMPL_HPP_
#define ModuleUDSClient_CLIENTIMPL_HPP_

#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>

#define PID_NAME_SIZE   32
#define NETN_NAME_SIZE  32
#define ECU_NAME_SIZE   32
#define IP_ADDR_SIZE    16
#define REQUEST_MAX_LEN 4096

#define UDS_NODE_NAME_TBOX "TBOX"

enum {
    ERROR_OK,
    ERROR_CLIENT_OPEN,
    ERROR_CLIENT_NETID_NOFIND,
    ERROR_CLIENT_DIAG_PROGING,
    ERROR_DIAG_TIMEOUT,
    ERROR_DIAG_PARAM_FAIL,
};


enum {
    UDSCLIENT_REQ_NETN_NAME,
    UDSCLIENT_REQ_OPEN,
    UDSCLIENT_REQ_DATA,
    UDSCLIENT_REQ_CLOSE,
    UDSCLIENT_REQ_ALL_ECU_NAME,
    UDSCLIENT_P10_DATA,
};

enum{
    UDS_NODE_TYPE_CAN = 0,
    UDS_NODE_TYPE_IP,
};

enum{
    UDS_DIAG_MODE_PHY = 0,
    UDS_DIAG_MODE_FUN,
};

typedef struct {
    unsigned char type;
    char pid_name[PID_NAME_SIZE];
    char net_name[NETN_NAME_SIZE];
    char ecu_name[ECU_NAME_SIZE];
    char ip_addr[IP_ADDR_SIZE];
    int netid;
    unsigned char nodetype;
    unsigned char req_mode;
    unsigned physid;
    unsigned respid;
    int res;
    unsigned data_size;
} UDSClient_request_hdr_t;

#define REQ_DATA_SIZE    REQUEST_MAX_LEN  // 0 or REQUEST_MAX_LEN  
typedef struct {
    UDSClient_request_hdr_t hdr;
#if REQ_DATA_SIZE
    unsigned char data[REQ_DATA_SIZE];    
#else
    unsigned char* data;
#endif
} UDSClient_request_t;


typedef void (*moduleUDSClient_Response_subscribe_cb_f)(const uint8_t *res, uint32_t *res_len);

int32_t ModuleUDSClient_register_client(char *client_name);
int32_t moduleUDSClient_RequestDiag_Block_Call(const uint8_t *req, uint32_t req_len,uint32_t res_max_len,uint8_t *res, uint32_t *res_len);
int32_t moduleUDSClient_RequestDiag_Async_Call(const uint8_t *req, uint32_t req_len);
int32_t moduleUDSClient_ResponseDiag_Async_Call(const uint8_t *req, uint32_t req_len,uint8_t *res, uint32_t *res_len);
int32_t moduleUDSClient_Response_subscribe(moduleUDSClient_Response_subscribe_cb_f cb);

#ifdef __cplusplus
}
#endif

#endif // ModuleUDSClient_CLIENTIMPL_HPP_





