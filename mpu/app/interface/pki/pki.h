#ifndef __PKI__
#define __PKI__
//mpu/app/interface/pki/pki.h
//mpu/app/interface/foton/foton.h

#define CERTS_PATH         "/usrdata/current/data/cert/"
/* 证书备案路径 */
#define CERTS_BACKUPS_PATH "/mnt/sdcard/cert/"

/* 客户端的证书(需经CA签名)，微服务申请证书时设置的路径 */
#define CLIENT_CERT_PATH		"/usrdata/current/data/cert/clientCert.crt"
/*客户端的私钥(建议加密存储)，微服务申请证书时设置的路径*/
#define CLIENT_CER_KEY_PATH		"/usrdata/current/data/cert/clientCert.key"
/*CA 的证书*/
#define CA_CERT_PATH			"/usrdata/current/data/cert/CA.crt"
/*客户端的证书(需经CA签名)，微服务申请证书时设置的路径增加—_enc后的路径名称*/
#define CLIENT_CER_ENC_PATH		"/usrdata/current/data/cert/clientCert_enc.crt"
/*客户端的私钥(建议加密存储)，微服务申请证书时设置的路径—_enc后的路径名称*/
#define CLIENT_CERKEY_ENC_PATH	"/usrdata/current/data/cert/clientCert_enc.key"


// #include "../foton//foton.h"
// /* 客户端的证书(需经CA签名)，微服务申请证书时设置的路径 */
// #define CLIENT_CERT_PATH		"/usrdata/pki/clientCert.crt"
// /*客户端的私钥(建议加密存储)，微服务申请证书时设置的路径*/
// #define CLIENT_CER_KEY_PATH		"/usrdata/pki/clientCert.key"
// /*CA 的证�*/
// #define CA_CERT_PATH			"/usrdata/pki/CA.crt"
// /*客户端的证书(需经CA签名)，微服务申请证书时设置的路径增加—_enc后的路径名称*/
// #define CLIENT_CER_ENC_PATH		"/usrdata/pki/clientCert_enc.crt"
// /*客户端的私钥(建议加密存储)，微服务申请证书时设置的路径—_enc后的路径名称*/
// #define CLIENT_CERKEY_ENC_PATH	"/usrdata/pki/clientCert_enc.key"

// #define SYNC_PATH           "/mnt/sdcard/usrdata/pki"
// #define SYNC_CLIENT_CERT_PATH           "/mnt/sdcard/usrdata/pki/clientCert.crt"
// #define SYNC_CLIENT_CER_KEY_PATH        "/mnt/sdcard/usrdata/pki/clientCert.key"
// #define SYNC_CA_CERT_PATH			    "/mnt/sdcard/usrdata/pki/CA.crt"
// #define SYNC_CLIENT_CER_ENC_PATH		"/mnt/sdcard/usrdata/pki/clientCert_enc.crt"
// #define SYNC_CLIENT_CERKEY_ENC_PATH	    "/mnt/sdcard/usrdata/pki/clientCert_enc.key"
// //10s
// #define SYNC_TIME (10*1000)
// //30 min
// #define CompareTime (30*60*1000)



/*用于解密PKCS12 或者私钥的口令密码 */
#define PRIVATE_PrePasswd 	"1234567890!@#"


/* DEVICE parameter   only test */
#define DEV_SN_TBOX_ID		"TEST_SN_RW157"
#define DEV_VIN				"TTTT0T0T0TT030157"
#define DEV_UIN				"UINVG3071HTEST000001"
#define DEV_IMEI			"869939060068656"
#define CLIENT_CERT_PATH_TEST		"/mnt/sdcard/clientCert.crt"
#define CLIENT_CER_KEY_PATH_TEST	"/mnt/sdcard/clientCert.key"
#define CA_CERT_PATH_TEST			"/mnt/sdcard/CA.crt"
#define CLIENT_CER_ENC_PATH_TEST	"/mnt/sdcard/clientCert_enc.crt"
#define CLIENT_CERKEY_ENC_PATH_TEST	"/mnt/sdcard/clientCert_enc.key"

#define ioTSecuSrv_TYPE		"L5_T106_6o2wls"

/* 证书有效期检测周�?*/
#define cert_set_check_period(cyc)	(cyc.cycleDay=7,cyc.cycleHour=9,cyc.cycleMin=0)

/* 证书管理平台 */
#define CMS_NET_ADDRESS		"pkicmstest.foton.com.cn"
#define CMS_NET_PORT		4443
/* 业务平台 */
#define TSP_PORT   			19101     /*服务端的端口*/
#define TSP_ADDRESS 		"49.4.86.35"  /*具体服务器ip*/

// 证书错误�?
//0x5D 可调用szitus_sync同步配置文件数据
//0x4F 0x5C 0x60 0x61 0x62 0x63 ，可调用szitrus_did进行维护
#define ERRRO_CERT_DEVICE_CKECH 0x4F // 证书与设备不匹配
#define ERROR_INSTALL_PATCH     0x5c // 证书未激�?
#define ERROR_CERT_GEN_CONFIG   0x5D // 配置文件信息异常
#define ERROR_CERT_EXIST 		0x60 // 证书文件不存�?
#define ERROR_CERT_INCOMPLETE 	0x61 // 证书不完�?
#define ERROR_CERT_KEY_COMP 	0x62 // 公钥证书与私钥不匹配
#define ERROR_KEY_INCOMPLETE 	0x63 // 私钥文件损坏
#define ERROR_CERT_GENER_SOCKET 0x65 // 申请证书网络问题 TBOX本地网络和CMS连接失败 需要检测本地网络是否可�?
#define ERROR_CERT_GENER_CLIENT 0x66 // 申请证书本地环境问题（产生密钥对，构�?CSR，安装证书）
#define ERROR_CERT_GENER_SERVER 0x67 // 服务器异�?
#define ERROR_CERT_GENER_CMS 	0x68 // 应用服务器拒绝下发证�?
extern void ioTSecuSrv_free(void* buf);

extern int ioTSecuSrv_Is_start(void);

extern int ioTSecuSrv_version(char* ver);

extern int ioTSecuSrv_certStatus(void);

extern int ioTSecuSrv_certPass(const char* pre,int len,char** buf,int* plen);

extern int ioTSecuSrv_set_cert_tsp_addr(char *CMS_tsp_addr, unsigned short CMS_port);

extern int ioTSecuSrv_sync_device(char *tbox_id, char *vin, char *uin, char *imei);

extern int ioTSecuSrv_sync_para(char *tbox_id, char *vin, char *uin, char *imei,
							 char *CMS_tsp_addr, unsigned short CMS_port,
							 char *private_prePasswd);

extern int ioTSecuSrv_update_cert(void);

extern int ioTsecuSrv_signature(char *pkcs_type, char *charset,
						 char *input, int ilen,
						 char *output, int *olen);
						 
extern int ioTsecuSrv_verify(char *pkcs_type, char *charset,
						 char *signData, int signlen,
						 char *rawdata, int *rawdatalen);
						 
extern int ioTSecuSrv_get_cert_info(char* info);

extern int pki_file_backup(char *srcpath, char *bakpath);

#if 0
int ioTsecuSrv_file_backup(ft_stat_t *state);
#endif

#endif