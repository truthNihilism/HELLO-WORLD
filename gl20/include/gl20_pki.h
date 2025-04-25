#ifndef __GL20_PKI_H__
#define __GL20_PKI_H__


#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "pb_encode.h"
#include "pb_decode.h"
#include "gl20_pb_codec.h"
#include "file.h"
#include "dir.h"
#include "pkiinterface.h"
#include "gl20_data.h"
#include "gl20_prot.h"
#include "emmc.h"


#define CERTFILES_CONFIRM_LOST_TIMES (3)
#define PKI_REQ_CERT_TIMES_DELAY  (5*1000)

#define PKI_REQ_CERT_TIMES_INTV  (10*1000)

#define REQ_CERT_MAX_KEY_NAME 64 
#define PKI_P10_DATA_LEN_MAX  (63*1024) 
#define PKI_DATA_LEN_MAX      (64*1024 -1) 

#define VIN_LEN 17
#define CERT_FILE_SAVEFAILED_MAX 5


#define DFL_SUBJECT_NAME    "CN=Cert,O=JitIOT,C=CN"
#define PIN                 "jitiot123456"




#define RDPRE_FILE_PATH   "/oemapp/current/data/cert"  /*取只读分区*/

#define PRE_FILE_PATH      "/usrdata/current/data/image"
#define PKI_FILE_PATH      "/usrdata/current/data/cert"
#define PKI_FILE_PATH_BK   "/mnt/sdcard/cert"


/*初始化填充路径*/
#define KEYPATH             PKI_FILE_PATH 
#define CERTPATH            PKI_FILE_PATH 
#define ROOTPEMFILE         PKI_FILE_PATH "/ca.pem"


/*只读预置文件路径*/
#define COM_RDPRE_CLICA_FILE    RDPRE_FILE_PATH "/PRE/ca.pem"
#define COM_RDPRE_CLIENT_FILE   RDPRE_FILE_PATH "/PRE/client.pem"
#define COM_RDPRE_CLIKEY_FILE   RDPRE_FILE_PATH "/PRE/clikey.pem"

/*只读测试平台预置文件路径*/
#define COM_RDPRE_CLICA_FILE_UAT    RDPRE_FILE_PATH "/UAT/ca.pem"
#define COM_RDPRE_CLIENT_FILE_UAT   RDPRE_FILE_PATH "/UAT/client.pem"
#define COM_RDPRE_CLIKEY_FILE_UAT   RDPRE_FILE_PATH "/UAT/clikey.pem"

/*预置文件路径*/
#define COM_PRE_CLICA_FILE      PRE_FILE_PATH "/ca.pem"
#define COM_PRE_CLIENT_FILE     PRE_FILE_PATH "/client.pem"
#define COM_PRE_CLIKEY_FILE     PRE_FILE_PATH "/clikey.pem"


/*灌装路径*/
#define COM_APP_CLICA_FILE      PKI_FILE_PATH "/ca.pem"
#define COM_APP_CLIENT_FILE     PKI_FILE_PATH "/client.pem"
#define COM_APP_CLIKEY_FILE     PKI_FILE_PATH "/clikey.pem"


/*备份路径*/
#define COM_APP_CLICA_FILE_BK   PKI_FILE_PATH_BK "/ca.pem"
#define COM_APP_CLIENT_FILE_BK  PKI_FILE_PATH_BK "/client.pem"
#define COM_APP_CLIKEY_FILE_BK  PKI_FILE_PATH_BK "/clikey.pem"



/*灌装证书路径*/
#define CERT_FILE_PATH      "/usrdata/current/data/cert/"
#define CERT_FILE_PATH_BK   "/mnt/sdcard/cert/"




typedef enum
{
    NO_PKI_CONN = 0,            //no pki
    DOUBLE_PKI_CONN,            //双向链路
    SINGLE_PKI_CONN,            //单向链路
}PKI_FALG;

typedef enum
{
    JITIOT_NOINIT = 0,          //吉大初始化
    JITIOT_INITSTART,
    JITIOT_INITING,
    JITIOT_INITOK,
}JITIOT_STAT;


typedef struct _pki_state_t
{
    unsigned char  init_ok;                   //初始化配置
    unsigned char  plat_type;                 //平台类型
    unsigned char  link_type;                 //链路类型
    unsigned char  jitiot_stat;               //吉大初始化状态
    unsigned char  req_auth_rpt_flag;         //原文标记
    unsigned char  authentication_rpt_flag;   //身份认证标记
    unsigned char  req_cert_rpt_flag;         //证书申请标记  
    uint64_t       req_cert_rpt_times;        //证书申请时间 
    unsigned char  req_cert_ack_flag;         //证书下发后回复ack标记
    unsigned char  authentication_res;        //身份认证结果
    unsigned char  cert_setstatus;            //证书设定状态
    unsigned char  cert_ValidSt;              //证书有效状态 
    unsigned char  cert_cannres;              //证书罐装结果
    unsigned char  req_p10_flag;              //P10数据请求
    char           vin[VIN_LEN+1];		      //VIN参数
    unsigned char  certsn[64];                //certSN号
    unsigned char  md5sum[64];                //md5sum
    unsigned char  vinSt;                     //VIN状态
    unsigned char  pkisavefailed;             //保存失败
    unsigned char  plat_FileSt;               //平台文件状态
}pki_state_t;

typedef enum
{
    CERT_VAILD = 0,          //证书有效      
    CERT_THRESHOLD,          //证书阈值期 
    CERT_EXPIRE,             //证书过期 
    CERT_LOST,               //证书丢失
    CERT_CANCELLA,           //证书注销
    CERT_BROKEN,             //证书损坏
    CERT_UNKOWN,
}CERT_STATUS;


typedef enum 
{
    TSP_THRESHOLD    = 0, /* 在阈值范围内 */
    TSP_NOTVALID     = 1, /* 过期 */
    TSP_LOST         = 2, /* 丢失 */
    TSP_BROKEN       = 3, /* 损坏 */
    TSP_CANCELLA     = 4, /* 注销 */
}TSP_CERT_ST;


typedef enum
{
    CERT_NOCANN = 0,      //证书未罐装
    CERT_CANNOK,          //证书罐装成功
    CERT_CANNFAIL ,       //证书罐装失败  
}CERTCANN_ST;

typedef enum 
{
    VIN_NONE    = 0,	 /* 无VIN */
    VIN_WRITE,    
    VIN_CHANGE, 
    VIN_FILECHK, 
}CERTVIN_ST;

typedef enum 
{
    PLAT_DEVELOP    = 0, /* 生产环境 */
	PLAT_TEST	= 1,	 /* 生产环境 */
}PLAT_TYPE_T;

typedef enum 
{
    PLAT_NONE  = 0,	 	 /* 无更新 */
	PLAT_FILE_DEL  = 1,  /* 文件删除 */
    PLAT_FILE_UPDATE,    /* 文件更新 */
}PLAT_FILE_ST;

/**
 * \brief 密钥及证书状态。
 */
typedef enum _jitiot_cert_status {
    CSTATUS_NOKEY_NOCERT          = 0, /**< 密钥及证书都不存在 */
    //CSTATUS_WITHKEY_NOCERT      = 1, /**< 密钥存在，证书不存在 */
    //CSTATUS_NOKEY_WITHCERT      = 2, /**< 密钥不存在，证书存在 */
    CSTATUS_WITHKEY_WITHCERT      = 1, /**< 密钥存在，证书存在 */
    CSTATUS_WITHKEY_WITHCERT_PRE  = 2, /**< 预置密钥，预置证书存在*/
    CSTATUS_NO_CAPEM              = 3,  /**< 根证书不存在*/
} jitiot_cert_status;

int gl20_gen_csr_der_p10(unsigned char *data, unsigned int *len);
int gl20_req_cert_report(gl20_t *gl20);
int gl20_req_cert_ack_report(gl20_t *gl20);
int  gl20_req_auth_report(gl20_t *gl20);
int  gl20_authentication_report(gl20_t *gl20);
int gl20_req_cert_parse(VehicleParam *p_msg_VehicleParam);
int gl20_authentication_parse(VehicleParam *p_msg_VehicleParam);
void gl20_set_req_auth(uint8_t flag);
int inst_gl20_set_req_cert(uint8_t flag);
int gl20_pki_init();
uint8_t  pki_certfile_valid_proc(void);
CERT_STATUS pki_certfile_valid_check(void);
void inst_gl20_set_authenres(uint8_t ret);
uint8_t inst_gl20_get_authenres(void);
int inst_pki_file_backup(char *srcpath, char *bakpath);
int gl20_set_req_p10_flag(uint8_t flag);
uint8_t gl20_get_req_p10_flag(void);
void inst_get_p10_data(void);
uint8_t gl20_get_cert_VaildSt(void);
uint8_t pki_check_vin_exists(void);
JITIOT_STAT gl20_get_p10_stat(void);
int init_jitiot_path(void);  
void init_p10_handle(void);
uint8_t gl20_set_pkivin(char *vin);
uint8_t pki_get_vin_change(void);
int  gl20_pkicert_check_proc(void);
uint8_t get_pki_vinst(void);
uint8_t set_pki_vinst(uint8_t vinst);
CERT_STATUS get_cert_validity(void);
int Sign_verification(VehicleParam *msg_vehicle);
uint8_t gl20_set_certplat(uint8_t plat);
int pki_check_cert_update(void);
uint8_t pki_get_cert_change(void);
int check_capem_file_md5sum(const char *filepath);
int check_certfile_status(void);

#endif

