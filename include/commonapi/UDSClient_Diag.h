#ifndef __UDSCLIENT_DIAG_H__
#define __UDSCLIENT_DIAG_H__

#include <inttypes.h>

#define PID_NAME_SIZE  32
#define NETN_NAME_SIZE  32
#define ECU_NAME_SIZE   32
#define IP_SIZE   16
#define REQUEST_MAX_LEN 1024*4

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

typedef struct {
    unsigned char type;
    char pid_name[PID_NAME_SIZE]; 
    char net_name[NETN_NAME_SIZE]; 
    char ecu_name[ECU_NAME_SIZE]; 
    char ip_addr[IP_SIZE];
    int netid;
    unsigned char nodetype;
    unsigned char req_mode;
    unsigned physid; 
    unsigned respid; 
    int res;
    unsigned data_size; 
}UDSClient_request_hdr_t;

typedef struct {
    UDSClient_request_hdr_t hdr;
    unsigned char* data;
}UDSClient_request_t;

#endif 
