#ifndef __UDS_H__
#define __UDS_H__

#define NCR_GR      0x10
#define NCR_SNS     0x11
#define NCR_SFNS    0x12
#define NCR_IMLOIF  0x13
#define NCR_RTL     0x14
#define NCR_BRR     0x21
#define NCR_CNC     0x22
#define NCR_RSE     0x24
#define NCR_NRFSC   0x25
#define NCR_FPEORA  0x26
#define NCR_ROOR    0x31
#define NCR_SAD     0x33
#define NCR_IK      0x35
#define NCR_ENOA    0x36
#define NCR_RTDNE   0x37
#define NCR_UDNA    0x70
#define NCR_TDS     0x71
#define NCR_GPF     0x72
#define NCR_WBSC    0x73
#define NCR_RCRRP   0x78
#define NCR_SFNSIAS 0x7e
#define NCR_SNSIAS  0x7f

typedef struct {
    const char *file;
    const char *net;
    unsigned char sid;
    unsigned char sfn;
    unsigned short netn;
    unsigned (*proc)(unsigned, const unsigned char*, unsigned);
} udssvc_t;


#define DECLARE_UDSSVC(_net, _sid, _fun) \
static unsigned usvc_ ## _fun(unsigned, const unsigned char*, unsigned);\
LNKTBL_DECLARE_NODE(udssvc_t, _net ##_## _sid) = {\
    .file = __FILE__,\
    .proc = usvc_ ## _fun,\
    .net  = # _net,\
    .sid  = _sid,\
    .sfn  = 0xff,\
}


#define DECLARE_UDSSFN(_net, _sid, _sfn, _fun) \
static unsigned usvc_ ## _fun(unsigned, const unsigned char*, unsigned);\
LNKTBL_DECLARE_NODE(udssvc_t, _net ##_## _sid ##_## _sfn) = {\
    .file = __FILE__,\
    .proc = usvc_ ## _fun,\
    .net  = # _net,\
    .sid  = _sid,\
    .sfn  = _sfn,\
}

typedef struct {
    const char *name;
    unsigned char *data;
    union {
        unsigned errn;
        unsigned size;
    };
} udspdu_t;


extern int uds_open_client(const char *name);
extern int uds_shut_client(int netn);
extern int uds_diag_request(int netn, udspdu_t *updu);
extern int uds_diag_readres(int netn, udspdu_t *updu);

extern int uds_set_session(unsigned netn, unsigned char sess);
extern int uds_get_session(unsigned netn);
extern int uds_set_response(unsigned netn, const void *data, unsigned size);
extern int uds_pend_service(unsigned netn);


//G3ÐÂÔö
extern int uds_diag_readres_by_pid(int netn, udspdu_t *updu,char* pid_name);
extern int uds_client_find_netid_by_pid(const char *net_name,char* pid_name);
extern int uds_diag_request_by_pid(int netn, udspdu_t *updu,char* pid_name);
extern int uds_client_find_netname_by_ecu(unsigned char nodetype,
                                    char * netn_name,unsigned netn_len,
                                    unsigned* physID, 
                                    unsigned* respID,
                                    char *ip,unsigned ip_len,
                                    const char *ecu_name);
extern int uds_open_client_by_pid(const char *net_name,char* pid_name);
extern int uds_client_find_node_by_netname(char * netn_name, unsigned netn_len,
                                    unsigned* physID, 
                                    unsigned* respID,
                                    char *ip,unsigned ip_len,
                                    const char *ecu_name);
extern int uds_shut_client_by_pid(int netn,char *pid_name);
extern int uds_find_conf_ecu_name(unsigned index,char *ecu_name, unsigned outsize);
extern unsigned  uds_conf_all_ecu_number(void);

#endif
