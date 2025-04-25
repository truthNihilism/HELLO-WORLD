#ifndef ModuleModemNetDial_CLIENTIMPL_HPP_
#define ModuleModemNetDial_CLIENTIMPL_HPP_

#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>



typedef enum
{
    NM_DEACTIVE = 0,
    NM_ACTIVE,
    NM_RECALL,
    NM_CFUN,
    NM_REBOOT,
} NM_PLATFORM_STATE;


typedef enum
{
	SIM_NETWORK_TYPE_NULL = 0,
	SIM_NETWORK_TYPE_2G ,
	SIM_NETWORK_TYPE_3G ,
	SIM_NETWORK_TYPE_4G ,
	SIM_NETWORK_TYPE_5G ,
}NETWORK_TYPE;

typedef enum NET_APN_TYPE
{
    NET_APN_1 = 0, 
    NET_APN_2,
    NET_APN_3,
    NET_APN_4,
    NET_APN_MAX ,
} NET_APN_TYPE;

typedef enum
{
    NM_NET_DISCONNECTED = 0,
    NM_NET_CONNECTED,
} NM_NET_STATE;

typedef enum 
{
	NMCOMAPI_MSG_NETINFO_GET = 0,
	NMCOMAPI_MSG_TYPE_SET_ROUTE,
	NMCOMAPI_MSG_TYPE_SET_NWMODE,
	NMCOMAPI_MSG_TYPE_SET_CFUN,
    NMCOMAPI_MSG_TYPE_ADD_AUTO_IPROUTELIST,
  	NMCOMAPI_MSG_TYPE_MAX
}NMCOMAPI_MSG_TYPE;



typedef struct 
{
    unsigned char sender;
    unsigned char msgid;
    unsigned int msglen ;
	unsigned char check ;
	unsigned char checksum;
	int recv;
}nmcomapi_header_t;


/***********NMCOMAPI_MSG_NETINFO_GET*************/
#define IMEI_LEN                  (32)
#define IMSI_LEN                  (32)
#define ICCID_LEN                 (32)
#define SIM_LEN                   (32)
#define SDKVER_LEN                (32)
#define CELLOPERATOR_LEN		  (32)

#define ADDR_LEN    96
#define APN_NAME_MAX_LEN       (62) 
#define INTERFACE_NAME_LEN     ADDR_LEN
typedef struct
{
    NET_APN_TYPE type;
    char ip_type;
	volatile NM_NET_STATE state;
    char apn[APN_NAME_MAX_LEN + 1];
    char interface[INTERFACE_NAME_LEN];
    char ip_addr[ADDR_LEN];
    char gw_addr[ADDR_LEN];
    char pri_dns_addr[ADDR_LEN];
    char sec_dns_addr[ADDR_LEN];
} apn_info_t;

typedef struct
{
    unsigned int state; 
    char iccid[ICCID_LEN];
    char imsi[IMSI_LEN];
	char imei[IMEI_LEN];
	char sim_num[SIM_LEN];
	char sdkver[SDKVER_LEN];
	char cell_operator[CELLOPERATOR_LEN];
    int SimHander;
}sim_t;

typedef struct {
    apn_info_t apn;
    sim_t sim;
}nmcomapi_mob_t;

typedef struct {
    nmcomapi_header_t header;
    NET_APN_TYPE apn;
}comapi_nminfo_get_t;


typedef struct {
    nmcomapi_header_t header;
    nmcomapi_mob_t info;
}comapi_nminfo_t;

/************************/

/***********NMCOMAPI_MSG_TYPE_SET_ROUTE*************/

typedef struct
{
    nmcomapi_header_t header;
	NET_APN_TYPE apnid;
	char ip[256];
} comapi_netrouteset_t;

/************************/
/***********NMCOMAPI_MSG_TYPE_SET_NWMODE*************/

typedef struct
{
    nmcomapi_header_t header;
	unsigned char netmode;
} comapi_netsetmode_t;

/************************/
/***********NMCOMAPI_MSG_TYPE_SET_CFUN*************/

typedef struct
{
    nmcomapi_header_t header;
    unsigned char level;
	unsigned char cfun_on;
} comapi_cfun_t;


/***********NMCOMAPI_MSG_TYPE_ADD_AUTO_IPROUTELIST*************/
typedef enum _NET_ROUTE_TYPE
{
    NET_IP = 0 , 
    NET_URL ,
} NET_ROUTE_TYPE_N;

typedef struct
{
    nmcomapi_header_t header;
    NET_ROUTE_TYPE_N type;
    NET_APN_TYPE apnid;
	char msg[ADDR_LEN];
}comapi_net_add_auto_iproutelist_t;

typedef struct
{
    nmcomapi_header_t header;
	char ip[ADDR_LEN];
}comapi_net_url_to_ip_t;
/************************/



typedef void (*moduleModemNetDial_comdata_broadcast_subscribe_cb_f)(const uint8_t *data, uint32_t data_len);

int32_t moduleModemNetDial_register_client(char *client_name);
int32_t moduleModemNetDial_comdata_sendrecv_call(const uint8_t *in_data, uint32_t in_data_len, uint8_t *out_data, uint32_t *out_data_len);
int32_t moduleModemNetDial_comdata_send_call(const uint8_t *data, uint32_t data_len);
int32_t moduleModemNetDial_comdata_broadcast_subscribe(moduleModemNetDial_comdata_broadcast_subscribe_cb_f cb);

#ifdef __cplusplus
}
#endif

#endif // ModuleModemNetDial_CLIENTIMPL_HPP_





