#ifndef __CAN_DBC_H__
#define __CAN_DBC_H__
#include <stdint.h>

#define CFG_DBC_MAX_MSG 356
#define CFG_DBC_MAX_SIG 3048
#define CFG_DBC_SIGNAME_LEN 64
#define CFG_DBC_SIGUNIT_LEN 32
#define CFG_DBC_SIGSUFX_LEN 32
#define CFG_DBC_ECUNAME_LEN 32
#define CFG_DBC_MSG_USE_FLAG 0x80

enum
{
    DBC_EVENT_RELOAD = 1,   //p1:DBC path(char*)
    DBC_EVENT_SURFIX,       //p1:signal id, p2:surfix(char*), r:surfix length
    DBC_EVENT_DEFINE,       //p1:DBC 'BA_' string(char*)    
    DBC_EVENT_FINISHED,     //p1:0-suceed/1-failed
    DBC_EVENT_CANTAG,       //p1:uptime(uint64_t*)
    DBC_EVENT_UPDATE,       //p1:signal id, p2:uptime(uint64_t*)
    DBC_EVENT_RESET,        //p1:uptime(uint64_t*)
    DBC_EVENT_INVALID,      //p1:signal id, p2:uptime(uint64_t*)
    DBC_EVENT_BATTSIG,      //p1:msg id
};

typedef struct
{
    const char *name;
    const char *file;
    int (*call)(int event, long arg1, long arg2);
} dbccb_t;

typedef struct
{
    const char *name;
    const char *file;
    long value;
} dbcflg_t;

#define MAKE_DBCCB(_name)    {\
    .name = "dbccb_" # _name,\
    .file = __FILE__,\
    .call = dbccb_ ## _name,\
}
#define MAKE_DBCFLAG(_name)  {\
    .name = # _name,\
    .file = __FILE__,\
}
#define DECLARE_DBCCB(_name) \
const dbccb_t dbccb_ ## _name ## tbl[] ={ MAKE_DBCCB(_name), };

#define EX_DECLARE_DBCCB(_name) \
extern  dbccb_t dbccb_ ## _name ## tbl[];

#define DBCCB_NODE(_name)   dbccb_ ## _name ## tbl

extern dbcflg_t *dbcflg_find(const char *name);

#define DECLARE_DBCFLAG(_name) \
 dbcflg_t dbcflg_ ## _name ## tbl[] ={ MAKE_DBCFLAG(_name), };

#define EX_DECLARE_DBCFLAG(_name) \
extern  dbcflg_t dbcflg_ ## _name ## tbl[];

#define DBCFLAG_NODE(_name)   dbcflg_ ## _name ## tbl

#define DBC_FLAG(_name)         dbcflg_find(#_name)->value
//#define DBC_FLAG_HOLD(_name)         LNKTBL_NODE(dbcflg_t, _name)->value

#define DBC_SIGNAME_LEN     CFG_DBC_SIGNAME_LEN
#define DBC_SIGUNIT_LEN     CFG_DBC_SIGUNIT_LEN
#define DBC_ECUNAME_LEN     CFG_DBC_ECUNAME_LEN
#define DBC_SIGSUFX_LEN     CFG_DBC_SIGSUFX_LEN
#define DBC_MSG_SEND_TYPE_OFFSET     0xA0
#define DBC_MSG_HEADER      \
    struct {\
        uint32_t    can_id;\
        union {\
            uint32_t time32;\
            uint64_t time64;\
        };\
        char        ecu_name[DBC_ECUNAME_LEN + 2];\
        uint32_t cycle_time;\
        uint8_t send_type;\
        uint8_t use;\
    }
#define DBC_SIG_HEADER      \
    struct {\
        char      name[DBC_SIGNAME_LEN + 2];\
        char      unit[DBC_SIGUNIT_LEN + 2];\
        int       port;\
        double    last_val;\
        double    curr_val;\
        double    hold_val;\
        double    spec_val;\
        double    ltsp_val;\
        double    init_val;\
        double    bus_val;\
        char      invalid;\
        char      change;\
        dbcmsg_t *message;\
    }

typedef DBC_MSG_HEADER      dbcmsg_t;
typedef DBC_SIG_HEADER      dbcsig_t;

#define CANDBC_GET_VAL_GROUP_NUM_MAX  5

typedef struct
{
    unsigned type; /* can dbc signal get type <0 : signal index> <1: signal surfix type >*/
    unsigned group_number;
    struct signal_id_group_t
    {  /* can dbc signal get type  <0: signal index type >*/
        // unsigned start[CANDBC_GET_VAL_GROUP_NUM_MAX];  
        // int len[CANDBC_GET_VAL_GROUP_NUM_MAX];   /* can dbc signal length*/
        unsigned start;  
        int len;   /* can dbc signal length*/
    }id_t; 
    struct signal_surfix_group_t
    {  /* can dbc signal get type <1: signal surfix type >*/
        char sf_type[CANDBC_GET_VAL_GROUP_NUM_MAX][2];   /* <G1 - GF> <S1 - SF> <C1 - CF> */
        unsigned index_start[CANDBC_GET_VAL_GROUP_NUM_MAX];  /* 0x000 - 0xfff*/
        //int len[CANDBC_GET_VAL_GROUP_NUM_MAX];  /* can dbc signal length*/
        int len;  /* can dbc signal length, The length of each group must be equal */
    }surfix_t; 
    
    char  dbc_md5[16];
} candbc_signal_group_t;

typedef struct __post_signal_info_t
{  /* can dbc signal get type <1: signal surfix type >*/
    double    last_val;
    double    curr_val;
    double    hold_val;
    double    spec_val;
    double    ltsp_val;  //last time special value;
    double    init_val;
    char      invalid;
}_post_signal_info_t; 

extern int init_dbc(char *dbcpath);
extern int reload_dbc(char *dbcpath);
extern void cancb_dbcproc(unsigned event, long arg1, long arg2);
extern int dbc_sigcnt(void);
extern int dbc_tstflag(int id, int flags, int and);
extern void dbc_setflag(int id, int flags);
extern void dbc_clrflag(int id, int flags);
extern const dbcsig_t* dbc_getsig(int id);
extern const char* dbc_md5(void);
extern const char* dbc_path(void);
extern int dbc_load(const char *path);
extern const char*dbc_getsuffix(int id);
extern double dbc_getsigmax(int id);
extern int dbc_msgcnt(void);
extern const dbcmsg_t* dbc_getmsg(int id);
extern const uint8_t dbc_getmsgSendtype(int id);
extern const uint32_t dbc_getmsgCycletime(int id);
extern const char* dbc_getmsgEcuname(int id);
extern const uint32_t dbc_getmsgcan_id(int id);
extern const uint64_t dbc_getmsgUpdatatime64(int id);
extern void dbc_clr_sig_change(int id);
extern int dbc_getsig_val(int id,double *curr_val);
extern int dbc_getsig_change(int id,char *change);
extern int dbc_signal_group_get(candbc_signal_group_t* _get, uint8_t *data, uint32_t *data_len);
extern int canmess_fitter(uint32_t can_id);

extern int shcmd_dbcinf(unsigned argc, const char **argv);
extern int shcmd_dbcsig(unsigned argc, const char **argv);
extern int shcmd_dbcset(unsigned argc, const char **argv);
extern int shcmd_dbcuf(unsigned argc, const char **argv);

extern int dbccb_resigster(dbccb_t *dbccbl, unsigned cbn);
extern int dbcflg_resigster(dbcflg_t *dbcflgl, unsigned flgn);

#endif
