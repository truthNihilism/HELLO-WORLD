#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <inttypes.h>
#include <time.h>
#include "shell.h"
#include "error.h"
#include "log.h"
#include "sock.h"
#include "shell.h"
#include "systime.h"
#include "rtc.h"
#include "gl20_configpar.h"
#include "gl20_pki.h"


static pthread_mutex_t gl20_pki_p10_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_PKI_P10_LOCK()          pthread_mutex_lock(&gl20_pki_p10_mtx)
#define GL20_PKI_P10_UNLOCK()        pthread_mutex_unlock(&gl20_pki_p10_mtx)


static pki_state_t pki_info;


typedef enum PAPRMETER_DATA_TYPE
{
    REQ_CERT_DATA_INTVAL = 0,
    REQ_CERT_DATA_STRINGVAL,
    REQ_CERT_DATA_BOOLVAL,
    REQ_CERT_DATA_TIMEVAL,
    REQ_CERT_DATA_DATAVAL,
} PAPRMETER_DATA_TYPE;


typedef enum PAPRMETER_KEYTYPE
{
    REQ_CERT_TYPE_1 = 1,/* 双向 */
    REQ_CERT_TYPE_2,/* 单向 */
} PAPRMETER_KEYTYPE;
    
static int get_pki_linktype(unsigned char *val, unsigned int *len, int *intval);
static int get_pki_apply(unsigned char *val, unsigned int *len, int *intval);
static int get_pki_certSn(unsigned char *val, unsigned int *len, int *intval);
static int get_pki_tboxSn(unsigned char *val, unsigned int *len, int *intval);
static int get_pki_original(unsigned char *val, unsigned int *len, int *intval);
static int get_pki_detach(unsigned char *val, unsigned int *len, int *intval);
static int get_pki_certStatus(unsigned char *val, unsigned int *len, int *intval);
static int handle_pki_certificate(char *stringval);
static int handle_pki_certSn(char *stringval);
static int handle_pki_original(char *stringval);
static int handle_pki_mescode(char *stringval);
static int handle_pki_mesdesc(char *stringval);
static int get_pki_base64p10(unsigned char *val, unsigned int *len, int *intval);
static jitiot_cert_status get_cert_status(void);
static void gl20_set_cert_ValidSt(uint8_t status);
static int gl20_certfile_delete(void);
static int gl20_certfile_clean(void);



typedef struct
{
    unsigned char original[128];
    unsigned int  orilen;
} glpb_auth_t;

static glpb_auth_t pki_ori_sign;


typedef int (*PKI_HANDLE)(char *stringval);
typedef int (*PKI_GET)(unsigned char *val, unsigned int *len, int *intval); 

typedef struct
{
    char key[REQ_CERT_MAX_KEY_NAME];
    PAPRMETER_DATA_TYPE      type;
    PKI_HANDLE pki_handle;
    PKI_GET pki_get;
} glpb_req_cert_t;


glpb_req_cert_t dual_req_cert_params[] =
{
    {"type\0", REQ_CERT_DATA_INTVAL, NULL, get_pki_linktype},
    {"base64P10\0", REQ_CERT_DATA_STRINGVAL, NULL, get_pki_base64p10},
    {"certStatus\0", REQ_CERT_DATA_INTVAL, NULL, get_pki_certStatus},
    {"apply\0", REQ_CERT_DATA_BOOLVAL, NULL, get_pki_apply},
    {"certSn\0", REQ_CERT_DATA_STRINGVAL, NULL, get_pki_certSn},
    {"tboxSn\0", REQ_CERT_DATA_STRINGVAL, NULL, get_pki_tboxSn},
};


glpb_req_cert_t dual_authentication_params[] =
{
    {"original\0", REQ_CERT_DATA_STRINGVAL, NULL, get_pki_original},
    {"detach\0", REQ_CERT_DATA_STRINGVAL, NULL, get_pki_detach},
};


glpb_req_cert_t req_cert_response_params[] = 
{
    {"certSn\0", REQ_CERT_DATA_STRINGVAL, handle_pki_certSn, NULL},
    {"certificate\0", REQ_CERT_DATA_STRINGVAL, handle_pki_certificate, NULL},
    {"original\0", REQ_CERT_DATA_STRINGVAL, handle_pki_original, NULL},
    {"messageCode\0", REQ_CERT_DATA_STRINGVAL, handle_pki_mescode, NULL},
    {"messageDesc\0", REQ_CERT_DATA_STRINGVAL, handle_pki_mesdesc, NULL},
};

const int dual_req_cert_param_num = 
    sizeof(dual_req_cert_params)/sizeof(glpb_req_cert_t);

const int authentication_param_num = 
    sizeof(dual_authentication_params)/sizeof(glpb_req_cert_t);


#define UnixSec_2000   (946656000)
#define UnixSec_2024   (1704038400)

#define THRESHOLD_TIME  (2*365*24*3600)    //阈值期2年

/*TSP指令验签接口
返回值：  成功：0
          失败：其他
*/
int Sign_verification(VehicleParam *msg_vehicle)
{
    char sign[1024 * 64] = {0}; 
    char Origina[1024] = {0}; 
    size_t signlen = 0; 
    size_t Originalen = 0;

    if(NULL == msg_vehicle)
    {
        ERROR("verification msg_vehicle is NULL");
        return 0;
    }

    for (size_t i = 0; i < msg_vehicle->parameters_count; i++) 
    {
        struct _VehicleParam_Parameter *parameter = NULL;

        parameter = &msg_vehicle->parameters[i];

        if(NULL == parameter)
        {
            ERROR("verification parameter is NULL");
            return 0;
        }

        if (strcmp(parameter->key, "commandSign") == 0) 
        { /* 签名值 */
            signlen = strlen(parameter->stringVal);
            if (signlen >= sizeof(sign)) 
            {
                ERROR("BIG ERROR: commandSign is too large");
                return -1;
            } 
            else 
            {
                snprintf(sign, sizeof(sign), "%s", msg_vehicle->parameters[i].stringVal);
            }
            INFOR("a commandSign: %s \r\ncommandSign len:%d", msg_vehicle->parameters[i].stringVal,signlen);
            INFOR("b commandSign: %s \r\ncommandSign len:%d", sign,signlen);
        }
        else if (strcmp(parameter->key, "commandOriginal") == 0) 
        { /* 签名原文 */
            Originalen = strlen(parameter->stringVal);
            if (Originalen >= sizeof(Origina)) 
            {
                ERROR("BIG ERROR: commandOriginal is too large");
                return -1;
            } 
            else 
            {
                snprintf(Origina, sizeof(Origina), "%s", parameter->stringVal);
            }
            INFOR("a commandOriginal: %s \r\ncommandOriginal len:%d ", parameter->stringVal,Originalen);
            INFOR("b commandOriginal: %s \r\ncommandOriginal len:%d ", Origina);
        }
        else
        {
        }
    }
    if (signlen > 0 && Originalen > 0) 
    {
        int tmp = jitiot_pkcs7_verify(Origina, sign, signlen);
        if(tmp)
        {
            ERROR("Signature verification failed: %d",tmp);
            return -1;
        }
        else
        {
            INFOR("Signature verification success");
        }
    }
    return 0;
}

/*pki接口调用*/
static int cert_verify_check(void)
{
    int chk_ret = -1;
    chk_ret = jitiot_cert_verify();
    if(chk_ret != 0)
    {
        ERROR("jitiot_cert_verify ret = 0x%X\n", chk_ret);
        return chk_ret;      
    }

    return chk_ret;
}

static void gl20_set_req_times(uint8_t link)
{
	#if 0
    if(gl20_get_linktype() != link)
    {
		pki_info.req_cert_rpt_times = time_ms64(); //设置申请时间
    }
	#endif
	/*
	调整证书申请统一延迟5s 
	1、避免EOL过程软复位操作重启导致PKI灌装过程被强行阻断
	2、确保证书申请链路配置按照预期链路设定
	*/
	if(time_ms64() > 5000)
	{
		pki_info.req_cert_rpt_times =  time_ms64() - 5000; //延迟5s触发申请
	}
	else 
	{
		pki_info.req_cert_rpt_times = time_ms64();
	}
	
}

int inst_gl20_set_req_cert(uint8_t flag)
{
    if(pki_info.req_cert_rpt_flag != flag )
    {
        pki_info.req_cert_rpt_flag = flag;
        INFOR("pki req cert flag : %u", pki_info.req_cert_rpt_flag);
        if(param_set_by_id_u64(PARA_CFG_PKI_CERT_REQ,flag,0))
        {
             ERROR("Fail to set pki_cert_req");
             return -1;
        }
    }
    return 0;
}


static int gl20_set_cert_cannres(uint8_t res)
{
    if(pki_info.cert_cannres != res )
    {
        pki_info.cert_cannres = res;
        INFOR("pki cert_cannres : %u", res);
        if(param_set_by_id_u64(PARA_CFG_PKI_CERT_CANNST,res,1))
        {
             ERROR("Fail to set cert_cannres");
             return -1;
        }
    }
    return 0;
}

static int gl20_set_cert_setstatus(uint8_t stat)
{
    if(pki_info.cert_setstatus != stat )
    { 
        pki_info.cert_setstatus = stat;
        pki_info.cert_ValidSt = stat;
        INFOR("pki cert_setstatus : %u", stat);
        if(param_set_by_id_u64(PARA_CFG_GL20_SET_CERTST,stat,1))
        {
             ERROR("Fail to set cert_setstatus");
             return -1;
        }
    }
    return 0;
}

void gl20_set_req_auth(uint8_t flag)
{
    pki_info.req_auth_rpt_flag = flag;
    INFOR( "glpb pki req auth flag : %u", pki_info.req_auth_rpt_flag);    
}

void gl20_set_authentication(uint8_t flag)
{
    pki_info.authentication_rpt_flag = flag;
    INFOR( "glpb pki authentication rpt flag : %d", pki_info.authentication_rpt_flag);    
}

static void gl20_set_cert_ack(uint8_t flag)
{
    pki_info.req_cert_ack_flag = flag;
    INFOR("glpb pki cert ack flag : %u", pki_info.req_cert_ack_flag);
}

static uint8_t gl20_get_cert_setstatus(void)
{
    return pki_info.cert_setstatus;
}

uint8_t inst_gl20_get_authenres(void)
{
   return pki_info.authentication_res ; 
}

void inst_gl20_set_authenres(uint8_t ret)
{
    pki_info.authentication_res  = ret; 
    INFOR(" authentication ret : %d",pki_info.authentication_res);
}

uint8_t gl20_get_cert_VaildSt(void)
{
    return pki_info.cert_ValidSt;
}

static void gl20_set_cert_ValidSt(uint8_t status)
{
    pki_info.cert_ValidSt = status;
}


int gl20_set_req_p10_flag(uint8_t flag)
{
    if(pki_info.req_p10_flag != flag )
    {
        pki_info.req_p10_flag = flag;
        INFOR("pki cert_setstatus : %u", flag);
        if(param_set_by_id_u64(PARA_CFG_PKI_P10_REQ,flag,1))
        {
             ERROR("Fail to set p10 req flag");
             return -1;
        }
    } 
    return 0;
}

uint8_t gl20_get_req_p10_flag(void)
{
    return pki_info.req_p10_flag;
}


uint8_t get_pki_vinst(void)
{
    return pki_info.vinSt;
}

uint8_t set_pki_vinst(uint8_t vinst)
{
	pki_info.vinSt = vinst;
	INFOR("vinSt_set :%d",vinst);
    return 0;
}


uint8_t pki_check_vin_exists(void)
{
	static uint8_t cnt = 0;
	int ret = -1;
	if(cnt < 2)
	{
		cnt++;
		return -1;
	}
	cnt = 0; 

	ret = (strlen(pki_info.vin) == VIN_LEN) ? 0 : -1;
    return ret;
}


uint8_t gl20_set_pkivin(char *vin)
{
	if(strlen(pki_info.vin) != VIN_LEN)
	{
		strncpy(pki_info.vin,vin, VIN_LEN);
		set_pki_vinst(VIN_WRITE);
	}
	else if(strlen(pki_info.vin) == VIN_LEN)
	{
		if(strcmp(pki_info.vin,vin))
		{
			strncpy(pki_info.vin,vin, VIN_LEN);
			set_pki_vinst(VIN_CHANGE);
		}
	}
	else
	{
	}
	return 0;
}


uint8_t pki_get_vin_change(void)
{
	if(VIN_CHANGE == get_pki_vinst())
	{
		gl20_certfile_delete();
        gl20_set_cert_cannres(CERT_NOCANN);  	   //设置罐装状态清零
        gl20_set_cert_ValidSt(CERT_LOST);		   //设置证书丢失
        set_pki_vinst(VIN_WRITE);       		   
		INFOR("vinchange del client.pem");
		return 1;
	}
	return 0;
}



static int  get_pki_linktype(unsigned char *val, unsigned int *len, int *intval)
{
    unsigned char linktype = 0;    

    linktype = gl20_get_linktype();

    if (linktype == DOUBLE_PKI_CONN)
    {
        *intval = REQ_CERT_TYPE_1;//dual
    }
    else if (linktype == SINGLE_PKI_CONN)
    {
        *intval = REQ_CERT_TYPE_2;//single
    }
    else   //default double
    {
        *intval = REQ_CERT_TYPE_1;//dual
    }
    
    INFOR("linktype :%d",linktype);
    return 0;
}





JITIOT_STAT gl20_get_p10_stat(void)
{
	JITIOT_STAT stat;
	GL20_PKI_P10_LOCK(); 
    stat = pki_info.jitiot_stat;
	GL20_PKI_P10_UNLOCK();
	return stat;
}



void  gl20_set_p10_stat(JITIOT_STAT stat)
{
	GL20_PKI_P10_LOCK(); 
    pki_info.jitiot_stat = stat;
	GL20_PKI_P10_UNLOCK();
}

static int gl20_clikeyfile_delete(void)
{
	if(file_exists(COM_APP_CLIKEY_FILE))
	{
		file_delete(COM_APP_CLIKEY_FILE);		//删除P10文件
		ERROR("file_delete :%s ", COM_APP_CLIKEY_FILE);
	}
	if(file_exists(COM_APP_CLIKEY_FILE_BK))
	{
		file_delete(COM_APP_CLIKEY_FILE_BK);    //删除备份p10文件
		ERROR("file_delete :%s ", COM_APP_CLIKEY_FILE_BK);
	}

	if(file_exists(COM_APP_CLIENT_FILE))
	{
		file_delete(COM_APP_CLIENT_FILE);		//删除灌装证书
		ERROR("file_delete :%s ", COM_APP_CLIENT_FILE);
	}
	if(file_exists(COM_APP_CLIENT_FILE_BK))
	{
		file_delete(COM_APP_CLIENT_FILE_BK);    //删除备份路径证书
		ERROR("file_delete :%s ", COM_APP_CLIENT_FILE_BK);
	}
	return 0;
}


static int gl20_certfile_delete(void)
{
	if(file_exists(COM_APP_CLIENT_FILE))
	{
		file_delete(COM_APP_CLIENT_FILE);		//删除灌装证书
		ERROR("file_delete :%s ", COM_APP_CLIENT_FILE);
	}
	if(file_exists(COM_APP_CLIENT_FILE_BK))
	{
		file_delete(COM_APP_CLIENT_FILE_BK);    //删除备份路径证书
		ERROR("file_delete :%s ", COM_APP_CLIENT_FILE_BK);
	}
	return 0;
}


static int gl20_certfile_clean(void)
{
	if(file_exists(COM_APP_CLICA_FILE))
	{
		file_delete(COM_APP_CLICA_FILE);		//删除ca.pem文件
		ERROR("file_delete :%s ", COM_APP_CLICA_FILE);
	}
	if(file_exists(COM_APP_CLICA_FILE_BK))
	{
		file_delete(COM_APP_CLIKEY_FILE_BK);    //删除备份ca.pem文件
		ERROR("file_delete :%s ", COM_APP_CLICA_FILE_BK);
	}

	if(file_exists(COM_APP_CLIKEY_FILE))
	{
		file_delete(COM_APP_CLIKEY_FILE);		//删除P10文件
		ERROR("file_delete :%s ", COM_APP_CLIKEY_FILE);
	}
	if(file_exists(COM_APP_CLIKEY_FILE_BK))
	{
		file_delete(COM_APP_CLIKEY_FILE_BK);    //删除备份p10文件
		ERROR("file_delete :%s ", COM_APP_CLIKEY_FILE_BK);
	}

	if(file_exists(COM_APP_CLIENT_FILE))
	{
		file_delete(COM_APP_CLIENT_FILE);		//删除灌装证书
		ERROR("file_delete :%s ", COM_APP_CLIENT_FILE);
	}
	if(file_exists(COM_APP_CLIENT_FILE_BK))
	{
		file_delete(COM_APP_CLIENT_FILE_BK);    //删除备份路径证书
		ERROR("file_delete :%s ", COM_APP_CLIENT_FILE_BK);
	}
	sync();
	return 0;
}




uint8_t pki_get_cert_change(void)
{
	uint8_t ret = 0;
	if(PLAT_FILE_UPDATE == pki_info.plat_FileSt)
	{
		pki_info.plat_FileSt = PLAT_NONE;
		ret = 1;
	}
    return ret;
}


uint8_t gl20_set_certplat(uint8_t plat)
{
	if(pki_info.plat_type != plat)
	{
		ERROR("GL20 plat_type renew... ");
		pki_info.plat_type = plat;
		pki_info.plat_FileSt = PLAT_FILE_DEL;
		return 0;
	}

	return 0;
}


int pki_check_cert_update(void)
{
	int ret = 0;

	if(pki_info.plat_FileSt == PLAT_FILE_DEL)
	{
		pki_info.init_ok = 0;
		gl20_certfile_clean();
		gl20_set_cert_cannres(CERT_NOCANN);  	   //设置罐装状态清零
        gl20_set_cert_ValidSt(CERT_LOST);		   //设置证书丢失
		gl20_set_p10_stat(JITIOT_NOINIT);
		pki_info.plat_FileSt = PLAT_FILE_UPDATE;
		ERROR("plat certfile_update renew... ");
		ret = -1;
	}

    return ret;
}



static int jitiot_base64p10(unsigned char *data, unsigned int *len)
{
    int ret = 0;
    static char P10_out[PKI_P10_DATA_LEN_MAX];
    size_t  olen = 0;
    size_t  osize = sizeof(P10_out);
    memset(P10_out,0,sizeof(P10_out));

    if(gl20_get_p10_stat() == JITIOT_NOINIT)
    {
       	ERROR("jitiot_init is not init\n");
		return -1;
    }

    ret = jitiot_gen_csr_der_base64(P10_out, &olen, osize, DFL_SUBJECT_NAME, PIN);
    if(ret != 0) 
	{
		gl20_clikeyfile_delete();
		gl20_set_p10_stat(JITIOT_NOINIT);
        ERROR("jitiot_gen_csr_base64 error code = 0x%04X\n", ret);
        return -1;
    }
	gl20_set_p10_stat(JITIOT_INITOK);
    INFOR("jitiot_gen_csr_der_base64 ok!\n");

    if(data && len)
    {
        *len = olen;
        memcpy(data, (unsigned char *)P10_out, *len);
    }
    return 0;
}


/*
jitiot 初始化接口状态
 0 : 初始化完成 ,
-1 : 初始化未完成
*/
int inst_get_pki_jitiot_check(void)
{
    if(gl20_get_p10_stat() != JITIOT_INITOK)
    {
		ERROR("jitiot init not ok!\n");
		return -1;
    }
    return 0;
}



int gl20_gen_csr_der_p10(unsigned char *data, unsigned int *len)
{
    int ret = 0;
    ret = jitiot_base64p10(data,len);
    return ret;
}



/*生成P10函数*/
static int get_pki_base64p10(unsigned char *val, unsigned int *len, int *intval)
{
    int ret = 0;
    ret = gl20_gen_csr_der_p10(val,len);
    return ret ;
}


static int get_pki_certStatus(unsigned char *val, unsigned int *len, int *intval)
{
    int certst = 0;
    uint8_t ret = 0;
    
    certst = get_cert_status();

    if(certst != CSTATUS_WITHKEY_WITHCERT)
    {
        certst = TSP_LOST;
    }
    else if(certst == CSTATUS_WITHKEY_WITHCERT)
    {
        certst = TSP_LOST;  //默认丢失
        ret = get_cert_validity();
        if(ret == CERT_THRESHOLD )
        {
            certst = TSP_THRESHOLD;
        }
        else if(ret == CERT_EXPIRE )
        {
            certst = TSP_NOTVALID;
        }
        else if(ret == CERT_CANCELLA)
        {
            certst = TSP_CANCELLA;
        }
        else if(ret == CERT_BROKEN)
        {
            certst = TSP_BROKEN;
        }
    }
    *intval =  certst;
    INFOR("certst = %d\n", certst);
    return 0;
}

static int get_pki_apply(unsigned char *val, unsigned int *len, int *intval)
{
    *intval = 1;     //默认均申请证书；
    INFOR("apply = %d\n", *intval);
    return 0;
}

static void delchar( char *str, char c ){
   int curr_index = 0;
   for(int i = 0;str[i]!='\0';++i){
       if(str[i]!= c){
           str[curr_index++] = str[i];
       }
   }
   str[curr_index]='\0';
}
static int get_pki_certSn(unsigned char *val, unsigned int *len, int *intval)
{
    int ret = 0;
    char output[128] = {0};
    size_t olen = 0;
    size_t osize = sizeof(output);

    ret = get_cert_status();
    if(ret != CSTATUS_WITHKEY_WITHCERT )
    {
        *len = 0;
        return 0;
    } 
    memset(output, 0,sizeof(output));
    ret = jitiot_get_cert_serialnumber(output, &olen, osize);
    if(ret != 0)
    {
        ERROR( "jitiot_get_cert_serial error code = %x\n", ret);
        return -1;
    }
    delchar(output,':');
    *len = strlen(output);
    memcpy(val, (unsigned char *)output, *len);
    val[*len] = '\0';
    INFOR("certsn = %s", output);
    return 0;
}


static int get_pki_tboxSn(unsigned char *val, unsigned int *len, int *intval)
{
    unsigned char barcode[31];

    gl20_prot_t* prot = gl20_get_prot_ptr();

    if(!prot->barcode[0])
    {
       ERROR( "oemsn is NULL \n");
       return -1;
    }
    memset(barcode, 0,sizeof(barcode));
    memcpy(barcode,prot->barcode,30);
    
    *len = 24;//sn 24位
    memcpy(val, barcode+6, *len);
    val[*len] = '\0';
    INFOR("tboxsn = %s\n", val);
    return 0;
}


static int handle_pki_certSn(char *stringval)
{
    INFOR("cert sn ok:%s\n",stringval);
    return 0;
}
 

static int handle_pki_certificate(char *stringval)
{
    int ret = 0;
	static unsigned savefailed_cnt = 0;
	gl20_t *gl20 = gl20_get_gl20();
    size_t len = strlen((const char *)stringval);
    size_t size = strlen((const char *)stringval);
    INFOR("size cert %d =\n", size);
    DDUMP("CERT IMPORT ",stringval,len);

    if(gl20_get_linktype() == DOUBLE_PKI_CONN)
    {
        gl20_set_cert_ack(1);    //recv tsp cert  ---->  response ack 
    }
    INFOR("***********************jitiot_cert_import start***********************\n");
    ret = jitiot_cert_import((const unsigned char *)stringval, len, PIN);

	ret =  ret | pki_info.pkisavefailed;

    if(ret != 0)
    {
		if(savefailed_cnt < CERT_FILE_SAVEFAILED_MAX)
		{
			savefailed_cnt++;
			gl20_notification_save_realtm(VehicleParam_Notification_Reason_CERT_SAVE_FAILED, 0);
			ERROR("savefailedcnt: %d",savefailed_cnt);
		}
		else
		{
			pki_info.pkisavefailed = 0;
		}

        file_delete(COM_APP_CLIENT_FILE);      //删除证书,避免产生无效证书
        file_delete(COM_APP_CLIENT_FILE_BK);   //删除证书,避免产生无效证书
        gl20_set_cert_cannres(CERT_CANNFAIL);  //设置罐装失败
        ERROR("jitiot_cert_import error code %04X\n", ret);
        return -1;
    }

    ret = cert_verify_check(); /*校验证书*/
    if(ret != 0)
    {
        file_delete(COM_APP_CLIENT_FILE);      //删除证书
        file_delete(COM_APP_CLIENT_FILE_BK);   //删除证书,避免产生无效证书
        gl20_set_cert_cannres(CERT_CANNFAIL);  //设置罐装失败,避免产生无效证书
        return -1;
    }
	
	sync();

    INFOR("***********************jitiot_cert_import ok***********************\n");
    inst_gl20_set_req_cert(0);             //申请标记清零 
    gl20_set_cert_setstatus(0);            //设置状态清零
    gl20_set_cert_cannres(CERT_CANNOK);    //设置罐装成功
    gl20_set_cert_ValidSt(CERT_UNKOWN);    //设置证书有效
    gl20_set_linktype(DOUBLE_PKI_CONN);    //恢复双向认证链路
    file_delete(COM_APP_CLIENT_FILE_BK);   //删除旧证书
    gl20_reset(gl20);                      //重新走流程，初始化2.0；
    //file_delete(COM_PRE_CLIENT_FILE);      //删除预置证书
    //file_delete(COM_PRE_CLIKEY_FILE);      //删除预置key
    inst_pki_file_backup(CERT_FILE_PATH,CERT_FILE_PATH_BK);
    //pki_certfile_valid_check();
    return 0;
}

int handle_pki_original(char *stringval)
{
    size_t datalen = strlen((const char *)stringval);
    gl20_t *gl20 = gl20_get_gl20();
    memset(&pki_ori_sign, 0, sizeof(pki_ori_sign));
    memcpy(pki_ori_sign.original, stringval, datalen);
    pki_ori_sign.orilen = datalen;
    
    gl20_set_req_auth(0);
    gl20_set_authentication(1);
    gl20->state.waittime = 0;
    INFOR(" original OK");
    return 0;
}


static int handle_pki_mescode(char *stringval)
{
    char *str = NULL;
    if ((str = strstr(stringval, "A00F000B")))
    {
         //设置证书注销状态
         gl20_set_cert_setstatus(CERT_CANCELLA);
         ERROR( "set pki cert is cancel ");
    }
    ERROR("req cert messageCode = %s\n", stringval);
    return 0;
}

static int handle_pki_mesdesc(char *stringval)
{
    ERROR("req cert messageDesc = %s\n", stringval);
    return 0;
}

static int get_pki_original(unsigned char *val, unsigned int *len, int *intval)
{
    *len = pki_ori_sign.orilen;
    if(pki_ori_sign.orilen >= sizeof(pki_ori_sign.original))
    {
       ERROR( "pki_info orilen is over : %d", pki_ori_sign.orilen);
       return -1;
    }
    
    memcpy(val, pki_ori_sign.original, *len);
    INFOR( "pki_info original len : %d", *len);
    INFOR( "pki_info original : %s", pki_ori_sign.original);

    DDUMP("origin",pki_ori_sign.original,pki_ori_sign.orilen);
    return 0;
}

/*
* 平台下发的original是base64的，需要decode64解密后，才能用来签名
* TBOX上报给平台的original 和 detach，都是经过encode64加密之后的
* 此decode64 都在PKI接口执行
*/  
static int get_pki_detach(unsigned char *val, unsigned int *len, int *intval)
{
    int ret;
    /*签名数据空间预留足够空间*/
    uint8_t sign[1024*63] = {0}; 
    size_t signlen = 0;
    size_t sizelen = sizeof(sign);

    INFOR("jitiot_pkcs7_sign\n");

    /* 对数据进行P7签名 */
    ret = jitiot_pkcs7_sign(sign, &signlen,sizelen, pki_ori_sign.original, pki_ori_sign.orilen, PIN);
    if(ret != 0)
    {
        INFOR("jitiot_pkcs7_sign error code = %d\n", ret);
        return -1;
    }
    INFOR("jitiot_pkcs7_sign ok!,signlen : %d\n",signlen);

    //DDUMP("jitiot_pkcs7_sign",sign,signlen);

    memcpy(val,sign,signlen);
    *len = signlen;
    return 0;
}

int gl20_authentication_parse(VehicleParam *p_msg_VehicleParam)
{
    unsigned char n_items = 0, i=0, j=0;
   
    VehicleParam_Response *response = &p_msg_VehicleParam->commandParam.response;

    /* Clear compilation alarms need review */
    if(response->result == VehicleParam_Result_SUCCESS)
    {
        gl20_set_authentication(0);
        inst_gl20_set_authenres(1); //标识认证成功
        INFOR(" success authentication %d",response->result);
        return 0;
    }
    else if (response->result != VehicleParam_Result_SUCCESS)
    {
        gl20_set_req_auth(1);
        gl20_set_authentication(0);
        n_items = response->parameters_count;
        for (i = 0; i < n_items; i++)
        {
            //item = response->parameters[i];
            for (j = 0; j < sizeof(req_cert_response_params)/sizeof(glpb_req_cert_t); j++)
            {
                if (strcmp(req_cert_response_params[j].key, response->parameters[i].key) == 0 &&
                    req_cert_response_params[j].pki_handle != NULL)
                {
                    if (req_cert_response_params[j].pki_handle(response->parameters[i].stringVal))
                    {
                        ERROR("glpb pki handle error");
                    }
                }
            }
        }
        /*证书失败情况下 验证证书状态*/
        cert_verify_check();
    }

    return -1;
}



int gl20_req_cert_parse(VehicleParam *p_msg_VehicleParam)
{
    unsigned int n_items = 0, i=0, j=0;
    
    VehicleParam_Response *response = &p_msg_VehicleParam->commandParam.response;

    INFOR("RESULT %d",response->result);
    
    if (response->result == VehicleParam_Result_SUCCESS)
    {
        INFOR( "RESULT OK ");
    }
    else 
    {
       ERROR( "RESULT FAUILED result :%d", response->result);
    }
    
    {
        n_items = response->parameters_count;
        for (i = 0; i < n_items; i++)
        {
            //item = response->parameters[i];
            for (j = 0; j < sizeof(req_cert_response_params)/sizeof(glpb_req_cert_t); j++)
            {
                if (strcmp(req_cert_response_params[j].key, response->parameters[i].key) == 0 &&
                    req_cert_response_params[j].pki_handle != NULL)
                {
                    if (req_cert_response_params[j].pki_handle(response->parameters[i].stringVal))
                    {
                        ERROR("glpb pki handle error");
                    }
                }
            }
        }
    }

    return 0;
}





static void *init_base64p10(void *arg)
{
    gl20_gen_csr_der_p10(NULL,NULL);
    return NULL;
}


static void pki_Thread_Create(void *(*func)(void *))
{
    WARNN("pki_Thread_Create");
    pthread_t thread;
    pthread_create(&thread,NULL,func,NULL);
    pthread_detach(thread);
}

 void init_p10_handle(void)
{
    pki_Thread_Create(init_base64p10);
	gl20_set_p10_stat(JITIOT_INITING);
}




static int shcmd_PKIP10(unsigned argc, const char **argv)
{
    gl20_gen_csr_der_p10(NULL,NULL);
    sh_leave(0, "Ok");
}
DECLARE_SHCMD(PKIP10,"","");

 int gl20_req_cert_data_set(VehicleParam_Parameter *des, uint8_t index, glpb_req_cert_t *req_cert_params)
{   

    VehicleParam_Parameter *pobj = des;

    if (pobj)
    {
        if (index < dual_req_cert_param_num)
        {
            if (gl20_string_op_set(&pobj->key, req_cert_params[index].key, strlen(req_cert_params[index].key)))
            {
                ERROR("geelypb req cert key set error");
                return -1;
            }
            
            if (req_cert_params[index].type == REQ_CERT_DATA_INTVAL)
            {
                int intval;
                unsigned int len;
                pobj->has_intVal = 1;
                if (req_cert_params[index].pki_get(NULL, &len, &intval) == 0)
                {
                    pobj->intVal = intval;
                }
            }
            else if (req_cert_params[index].type == REQ_CERT_DATA_BOOLVAL)
            {
                int boolval;
                unsigned int len;
                pobj->has_boolVal = 1;
                if (req_cert_params[index].pki_get(NULL, &len, &boolval) == 0)
                {
                    pobj->boolVal = boolval;
                }
            }
            else if (req_cert_params[index].type == REQ_CERT_DATA_STRINGVAL)
            {
                char stringval[63*1024];
                unsigned int len;
                int intval;
                memset(stringval, 0, sizeof(stringval));
                if (req_cert_params[index].pki_get((unsigned char *)stringval, &len, &intval) == 0)
                {
                    if (gl20_string_op_set(&pobj->stringVal, stringval, len))
                    {
                        ERROR("geelypb req cert stringval set error");
                        return -1;
                    }
                }
            }
        }

    }   
    return 0;
}
 
int gl20_pb_release_cert(VehicleParam_CommandParam *des)
{
    unsigned char i;
    if(des->parameters)
    {
        for( i = 0;i < dual_req_cert_param_num;i++)
        {
             if(des->parameters[i].key)free(des->parameters[i].key);
             if(des->parameters[i].stringVal)free(des->parameters[i].stringVal);
        }
		free(des->parameters);
    }

    return 0;
}


static int gl20_cert_CommandParam_set(VehicleParam_CommandParam *des)
{  
    VehicleParam_CommandParam *pobj = des;
    uint8_t i;
    
    if (pobj)
    {
        uint8_t  serviceid = 0;
        
        serviceid = (gl20_get_linktype() == DOUBLE_PKI_CONN) ? VehicleParam_ServiceId_REQUEST_CERT_ACK : VehicleParam_ServiceId_REQUEST_CERT;
        if (gl20_VehicleParam_CommandParam_set(pobj,
            serviceid,
            VehicleParam_CommandType_REQUEST_DATA,
            0))
        {
            ERROR("gl20 transmitData CommandParam set error");
            return -1;
        }
            
        pobj->parameters = (VehicleParam_Parameter*) calloc(dual_req_cert_param_num, sizeof(VehicleParam_Parameter));
			
		if (!pobj->parameters)
		{
			 ERROR(" pobj->parameters calloc is NULL");
			 return -1;
		}

        for (i = 0,pobj->parameters_count = 0; i < dual_req_cert_param_num; i++,pobj->parameters_count++)
        {
            if (gl20_req_cert_data_set(&pobj->parameters[i], i, dual_req_cert_params))
            {
                 ERROR("reqest cert set error");
                 return -1;
            }
        }
        pobj->has_ackRequired = 1;
		pobj->ackRequired = 1;
    }   
    return 0;
}


int gl20_cert_transmit_data_set(VehicleParam *p_msg_VehicleParam,uint8_t *buf_veh,uint16_t buf_len)
{
    int ret = 0;
	if (p_msg_VehicleParam)
    {
        /* commandParam */
        if (gl20_cert_CommandParam_set(&p_msg_VehicleParam->commandParam))
        {
            ERROR("geelypb transmitData CommandParam set error");
            ret =  -1;
            goto exit;
        }

        /* basicParam */
        p_msg_VehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        p_msg_VehicleParam->basicParam.IsEV = 1;
        p_msg_VehicleParam->has_basicParam = 1;


        ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,p_msg_VehicleParam);
	}

exit:
gl20_pb_release_cert(&p_msg_VehicleParam->commandParam);
	return ret;
}


int gl20_req_cert_set_pack(MainParam *p_msg_MainParam,gl20_t *gl20)
{
    uint16_t len,res;

    uint8_t buf_veh[PKI_DATA_LEN_MAX];
    uint8_t buf_main[PKI_DATA_LEN_MAX]; 

    memset(buf_veh,0,sizeof(buf_veh));
    memset(buf_main,0,sizeof(buf_main));

    /*buf*/
    len = sizeof(buf_veh);

    if (gl20_cert_transmit_data_set(&gl20->msg.msg_VehicleParam,buf_veh,len))
    {        
        ERROR("gl20 main transmit_data set error");
        return -1;
    }
    
    /*Main*/
    len = sizeof(buf_main);
    
    if(gl20_pb_encode(buf_veh, buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    INFOR("gl20 cert req data Len: (%d)",len);
    DDUMP(">>>>>>>>>>>>>up>>>>>>>>>>>>>>>",buf_main,len);
    DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
    gl20->state.seq = gl20_get_packid();

    //双向链路连接，需要ack-topic；
    res = gl20_Mqtt_Publish( gl20_get_linktype() == DOUBLE_PKI_CONN ? RequestCertTopicack_Tbox : RequestCertTopic_Tbox , buf_main, len,
                         0, 0);
    if (res) {
    
        ERROR("mqtt send error: %d, reset protocol", res);
        return -1;
    }
    else {
        INFOR("mqtt send cert request success");
    }

    return len;
    
}


int gl20_pack_cert_report(gl20_t *gl20)
{
    int res;
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam;
    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam;

    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    memset(p_msg_MainParam, 0, sizeof(MainParam));

    gl20_data_get_sequenceId(gl20->msg.sequenceId, sizeof(gl20->msg.sequenceId));
    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);
    if(gl20_pb_set_mainparam_oem(p_msg_MainParam))
    {
        ERROR("gl20_pb_set_mainparam_oem error");
        return -1;
    }
    
    res = gl20_req_cert_set_pack(p_msg_MainParam, gl20);
    if (res  < 0)
    {
        ERROR("gl20 cofig set pack error");
        return 1;
    }

    return 0;
    
}

int  gl20_req_cert_report(gl20_t *gl20)
{
    unsigned time, msec;

    if(!pki_info.req_cert_rpt_flag)
    {
        return 0;
    }

	if(0 == gl20_get_linktype())
	{
		return 0;
	}

	if(inst_get_pki_jitiot_check())
	{
	    return 0;
	}

    if (pki_info.req_cert_rpt_times == 0 || time_ms64() - pki_info.req_cert_rpt_times > PKI_REQ_CERT_TIMES_INTV)
    {
        rtc_gettime(&time, &msec);
        INFOR("Start to req cert time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                              RTC_YEAR(time) + 2000, \
                                              RTC_MON(time), \
                                              RTC_DAY(time), \
                                              RTC_HOUR(time), \
                                              RTC_MIN(time), \
                                              RTC_SEC(time));
        if(gl20_pack_cert_report(gl20)){
            ERROR("tsp2.0 req cert fail...");
			pki_info.req_cert_rpt_times =  time_ms64();
        }
        else{
            gl20->state.wait = VehicleParam_ServiceId_REQUEST_CERT;
            gl20->state.waittime = time_ms64();
			pki_info.req_cert_rpt_times =  time_ms64();
			pki_info.req_cert_rpt_flag = (gl20_get_linktype() == SINGLE_PKI_CONN) ? 0 : 1;
        }
    }
    return 0;
}


static int gl20_cert_ack_CommandParam_set(VehicleParam_CommandParam *des)
{  
    VehicleParam_CommandParam *pobj = des;
    
    if (pobj)
    {
        if (gl20_VehicleParam_CommandParam_set(pobj,
            VehicleParam_ServiceId_REQUEST_CERT_ACK,
            VehicleParam_CommandType_REQUEST_DATA,
            VehicleParam_Result_ACK))
        {
            ERROR("gl20 transmitData CommandParam set error");
            return -1;
        }
    }   
    return 0;
}

int gl20_cert_ack_transmit_data_set(VehicleParam *p_msg_VehicleParam,uint8_t *buf_veh,uint16_t buf_len)
{
    int ret = 0;
	if (p_msg_VehicleParam)
    {
        //memset(p_msg_VehicleParam,0,sizeof(VehicleParam));
        /* commandParam */
        if (gl20_cert_ack_CommandParam_set(&p_msg_VehicleParam->commandParam))
        {
            ERROR("geelypb transmitData CommandParam set error");
            if(p_msg_VehicleParam->commandParam.response.parameters)free(p_msg_VehicleParam->commandParam.response.parameters);
            return -1;
        }

        /* basicParam */
        p_msg_VehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        p_msg_VehicleParam->basicParam.IsEV = 1;
        p_msg_VehicleParam->has_basicParam = 1;


        ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,p_msg_VehicleParam);
         
        gl20_pb_release_cert(&p_msg_VehicleParam->commandParam);
        return ret;
	}
	
	return -1;
}

int gl20_req_cert_ack_set_pack(MainParam *p_msg_MainParam,gl20_t *gl20)
{
    uint16_t len,res;
    if (gl20_cert_ack_transmit_data_set(&gl20->msg.msg_VehicleParam,gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh)))
    {        
        ERROR("gl20 main transmit_data set error");
        return -1;
    }
    
    /*Main*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode(gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    DEBUG(">>>>>>>>>>>>>>>>>>>>GL20 SEND CERT ACK MQTT MSG>>>>>>>>>>>>>>>>>>>>");
    DDUMP(">>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,len);
    DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
    gl20->state.seq = gl20_get_packid();
    /*mqtt发布， 激活平台有回复， 所以qos = 0 即可，无需packid*/
    res = gl20_Mqtt_Publish( RequestCertTopicack_Tbox, gl20->msg.buf_main, len,
                         0, 0);
    if (res){
    
        ERROR("mqtt send error: %d, reset protocol", res);
        return -1;
    }
    else {
        DEBUG("mqtt send req_cert_ack success");
        gl20_set_cert_ack(0);
    }

    return len;
}

int gl20_pack_cert_ack_report(gl20_t *gl20)
{
    int res;
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam;
    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam;

    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    memset(p_msg_MainParam, 0, sizeof(MainParam));

    gl20_data_get_sequenceId(gl20->msg.sequenceId, sizeof(gl20->msg.sequenceId));
    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);

    res = gl20_req_cert_ack_set_pack(p_msg_MainParam, gl20);
    if (res  < 0)
    {
        ERROR("gl20 req_cert_ack set pack error");
        return 1;
    }
    return 0;

    
}

int  gl20_req_cert_ack_report(gl20_t *gl20)
{
    unsigned time, msec;
    if (!pki_info.req_cert_ack_flag)
    {
        return 0;
    }

    if (gl20->state.waittime == 0 || time_ms64() - gl20->state.waittime > PKI_REQ_CERT_TIMES_INTV)
    {
        rtc_gettime(&time, &msec);
        INFOR("gl20 Start to req cert ack time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                              RTC_YEAR(time) + 2000, \
                                              RTC_MON(time), \
                                              RTC_DAY(time), \
                                              RTC_HOUR(time), \
                                              RTC_MIN(time), \
                                              RTC_SEC(time));

        if(gl20_pack_cert_ack_report(gl20)){
            ERROR("tsp2.0 req cert fail...");
        }
        else{
            gl20->state.wait = VehicleParam_ServiceId_REQUEST_CERT_ACK;
            gl20->state.waittime = time_ms64();
        }
    }

    return 0;
}

static int gl20_auth_CommandParam_set(VehicleParam_CommandParam *des)
{  
    VehicleParam_CommandParam *pobj = des;
    
    if (pobj)
    {
    
        if (gl20_VehicleParam_CommandParam_set(pobj,
            VehicleParam_ServiceId_REQUEST_AUTH,
            VehicleParam_CommandType_REQUEST_DATA,
            0))
        {
            ERROR("gl20 transmitData CommandParam set error");
            return -1;
        }
    }
    return 0;
}


int gl20_auth_transmit_data_set(VehicleParam *p_msg_VehicleParam,uint8_t *buf_veh,uint16_t buf_len)
{
    int ret = 0;
	if (p_msg_VehicleParam)
    {
        memset(p_msg_VehicleParam,0,sizeof(VehicleParam));
        /* commandParam */
        if (gl20_auth_CommandParam_set(&p_msg_VehicleParam->commandParam))
        {
            ERROR("geelypb transmitData CommandParam set error");
            if(p_msg_VehicleParam->commandParam.response.parameters)free(p_msg_VehicleParam->commandParam.response.parameters);
            return -1;
        }

        /* basicParam */
        p_msg_VehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        p_msg_VehicleParam->basicParam.IsEV = 1;
        p_msg_VehicleParam->has_basicParam = 1;

         /* TransmitData*/
        ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,p_msg_VehicleParam);
                
        return ret;
	}
	
	return -1;
}


int gl20_req_auth_set_pack(MainParam *p_msg_MainParam,gl20_t *gl20)
{
    uint16_t len,res;
    
   // memset(p_msg_MainParam,0,sizeof(MainParam));

    if (gl20_auth_transmit_data_set(&gl20->msg.msg_VehicleParam,gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh)))
    {        
        ERROR("gl20 main transmit_data set error");
        return -1;
    }
    
    /*Main*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode(gl20->msg.buf_veh, gl20->msg.buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }
    
    INFOR("gl20 auth req data Len: (%d)",len);
    DDUMP(">>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,len);
    DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
    gl20->state.seq = gl20_get_packid();
    res = gl20_Mqtt_Publish( RequestAuthTopic_Tbox, gl20->msg.buf_main, len,
                         0, 0);
    if (res) {
    
            ERROR("mqtt send error: %d, reset protocol", res);
            return -1;
        }
        else {
            DEBUG("mqtt send vehivle authreq success");
        }

    return len;
    
}


int gl20_pack_auth_report(gl20_t *gl20)
{
    int res;
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam;
    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam;

    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    memset(p_msg_MainParam, 0, sizeof(MainParam));

    //pb_req_cert_CommandParam_set(p_msg_VehicleParam);

    gl20_data_get_sequenceId(gl20->msg.sequenceId, sizeof(gl20->msg.sequenceId));
    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);
    if(gl20_pb_set_mainparam_oem(p_msg_MainParam))
    {
        ERROR("gl20_pb_set_mainparam_oem error");
        return -1;
    }

    res = gl20_req_auth_set_pack(p_msg_MainParam, gl20);
    if (res  < 0)
    {
        ERROR("gl20 cofig set pack error");
        return 1;
    }

    return 0;

}


int  gl20_req_auth_report(gl20_t *gl20)
{
    if (!pki_info.req_auth_rpt_flag)
    {
         return 0;
    }

    if (gl20->state.waittime == 0 || time_ms64() - gl20->state.waittime > 1000 * 10)
    {
        INFOR("Start to gl20_req_auth_report...");

        if(gl20_pack_auth_report(gl20)){
            ERROR("tsp2.0 auth report fail...");
        }
        else{
            gl20->state.wait = VehicleParam_ServiceId_REQUEST_AUTH;
            gl20->state.waittime = time_ms64();
        }
    }

    return 0;
}


int gl20_pb_release_authentication(VehicleParam_CommandParam *des)
{
    
    if(des->parameters)
    {
        for(unsigned int i = 0;i < authentication_param_num;i++)
        {
             if(des->parameters[i].key)free(des->parameters[i].key);
             if(des->parameters[i].stringVal)free(des->parameters[i].stringVal);
        }
        free(des->parameters);
    }

    return 0;
}

static int gl20_authentication_CommandParam_set(VehicleParam_CommandParam *des)
{  
    VehicleParam_CommandParam *pobj = des;   
    int i;
    
    if (pobj)
    {
    
        if (gl20_VehicleParam_CommandParam_set(pobj,
            VehicleParam_ServiceId_AUTHENTICATION,
            VehicleParam_CommandType_REQUEST_DATA,
            0))
        {
            ERROR("gl20 transmitData CommandParam set error");
            return -1;
        }
    }

    pobj->parameters = (VehicleParam_Parameter*) calloc(authentication_param_num, sizeof(VehicleParam_Parameter));
    for (i = 0,pobj->parameters_count = 0; i < authentication_param_num; i++,pobj->parameters_count++)
    {
        if (gl20_req_cert_data_set(&pobj->parameters[i], i, dual_authentication_params))
        {
             ERROR("reqest cert set error");
             return -1;
        }
    }
    return 0;
}


int gl20_authentication_transmit_data_set(VehicleParam *p_msg_VehicleParam,uint8_t *buf_veh,uint16_t buf_len)
{
    int ret = 0;
	if (p_msg_VehicleParam)
    {
        memset(p_msg_VehicleParam,0,sizeof(VehicleParam));
        /* commandParam */
        if (gl20_authentication_CommandParam_set(&p_msg_VehicleParam->commandParam))
        {
            ERROR("geelypb transmitData CommandParam set error");
            if(p_msg_VehicleParam->commandParam.response.parameters)free(p_msg_VehicleParam->commandParam.response.parameters);
            return -1;
        }

        /* basicParam */
        p_msg_VehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        p_msg_VehicleParam->basicParam.IsEV = 1;
        p_msg_VehicleParam->has_basicParam = 1;

         /* TransmitData*/
        ret = gl20_pb_encode_vehicleparam(buf_veh,buf_len,p_msg_VehicleParam);
         
        gl20_pb_release_authentication(&p_msg_VehicleParam->commandParam);
        
        return ret;
	}
	
	return -1;
}


int gl20_authentication_set_pack(MainParam *p_msg_MainParam, gl20_t *gl20)
{
    uint16_t len,res;

    uint8_t buf_veh[PKI_DATA_LEN_MAX];
    uint8_t buf_main[PKI_DATA_LEN_MAX]; 

    memset(buf_veh,0,sizeof(buf_veh));
    memset(buf_main,0,sizeof(buf_main));

    /*buf*/
    len = sizeof(buf_veh);

    if (gl20_authentication_transmit_data_set(&gl20->msg.msg_VehicleParam,buf_veh,len))
    {        
        ERROR("gl20 main transmit_data set error");
        return -1;
    }
    
    /*Main*/
    len = sizeof(buf_main);
    
    if(gl20_pb_encode(buf_veh, buf_main, &len,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }    
 
    INFOR("gl20 authentication data Len: (%d)",len);
    DDUMP(">>>>>>>>>>>>>up>>>>>>>>>>>>>>>",buf_main,len);
    DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
    gl20->state.seq = gl20_get_packid();
    res = gl20_Mqtt_Publish( AuthenticationTopic_Tbox, buf_main, len,
                         0, 0);
    if (res) {
    
        ERROR("mqtt send error: %d, reset protocol", res);
        return -1;
    }
    else {
        DEBUG("mqtt send vehivle autnention success");
    }

    return len;
    
}


int gl20_pack_authentication_report(gl20_t *gl20)
{
    int res;
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam;
    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam;

    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    memset(p_msg_MainParam, 0, sizeof(MainParam));

    gl20_data_get_sequenceId(gl20->msg.sequenceId, sizeof(gl20->msg.sequenceId));
    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);
    if(gl20_pb_set_mainparam_oem(p_msg_MainParam))
    {
        ERROR("gl20_pb_set_mainparam_oem error");
        return -1;
    }

    res = gl20_authentication_set_pack(p_msg_MainParam, gl20);
    if (res  < 0)
    {
        ERROR("gl20 cofig set pack error");
        return 1;
    }

    return 0;
}


int  gl20_authentication_report(gl20_t *gl20)
{
    if (!pki_info.authentication_rpt_flag)
    {
        return 0;
    }
    
    if (gl20->state.waittime == 0 || time_ms64() - gl20->state.waittime > 1000 * 10)
    {
        INFOR("Start to authentication...");

        if(gl20_pack_authentication_report(gl20)){
            ERROR("tsp2.0 auth report fail...");
        }
        else{
            gl20->state.wait = VehicleParam_ServiceId_AUTHENTICATION;
            gl20->state.waittime = time_ms64();
        }
    }

    return 0;
}


/****************************************************************
 * function:     get_certfile_status
 * description:  certfile status
 * input:        none
 *               
 *              
 * output:       0;
 * return:       0 ok
                 other :not ok
 ****************************************************************/
static jitiot_cert_status get_certfile_status(void)
{
    jitiot_cert_status status = CSTATUS_NOKEY_NOCERT;

	/*检测灌装证书文件是否存在*/
    if(file_exists(COM_APP_CLICA_FILE)
	&& file_exists(COM_APP_CLIENT_FILE)
	&& file_exists(COM_APP_CLIKEY_FILE))
    {
        return CSTATUS_WITHKEY_WITHCERT;
    }

    return status;
}

/****************************************************************
 * function:     get_precertfile_status
 * description:  precertfile status
 * input:        none
 *               
 *              
 * output:       0;
 * return:       0 ok
                 other :not ok
 ****************************************************************/
static jitiot_cert_status get_precertfile_status(void)
{
    jitiot_cert_status status = CSTATUS_NOKEY_NOCERT;

	/*检测预置证书文件是否存在*/
    if(file_exists(COM_PRE_CLICA_FILE) 
	&& file_exists(COM_PRE_CLIENT_FILE) 
	&& file_exists(COM_PRE_CLIKEY_FILE))
    {
        return  CSTATUS_WITHKEY_WITHCERT_PRE;
    }
    else
    {
        unsigned cert_plat = 0; //默认正式平台
        if(param_get_by_id_u32(PARA_CFG_GL20_CERT_PLAT,&cert_plat))
        {
            ERROR("Fail to get cert_plat ");
        }
		
		/*正式平台*/
        if(cert_plat == PLAT_DEVELOP)
        {
            if(file_exists(COM_RDPRE_CLICA_FILE) 
            && file_exists(COM_RDPRE_CLIENT_FILE) 
            && file_exists(COM_RDPRE_CLIKEY_FILE))
            {
                return  CSTATUS_WITHKEY_WITHCERT_PRE;
            }
        }
		else /*测试平台*/
		{
        	if(file_exists(COM_RDPRE_CLICA_FILE_UAT) 
        	&& file_exists(COM_RDPRE_CLIENT_FILE_UAT) 
        	&& file_exists(COM_RDPRE_CLIKEY_FILE_UAT))
        	{
            	return  CSTATUS_WITHKEY_WITHCERT_PRE;
        	}
		}
    }
   
    return status;
}


/****************************************************************
 * function:     get_cert_status
 * description:  certfile status
 * input:        none
 *               
 *              
 * output:       0;
 * return:       0 ok
                 other :not ok
 ****************************************************************/
jitiot_cert_status get_cert_status(void)
{
    jitiot_cert_status status = CSTATUS_NOKEY_NOCERT;

	/*检测根证书文件是否存在*/
	if(file_exists(COM_PRE_CLICA_FILE))
	{
	 	if(check_capem_file_md5sum(COM_PRE_CLICA_FILE))
		{
			if(!file_copy(COM_APP_CLICA_FILE,COM_PRE_CLICA_FILE))
			{
				INFOR("file_copy ca.pem file from PRE OK");
				sync();
			}
			else
			{
				ERROR("file_copy ca.pem file from PRE error");
				return  CSTATUS_NO_CAPEM;
			}
		}
	}
	else if((pki_info.plat_type == PLAT_DEVELOP) && check_capem_file_md5sum(COM_RDPRE_CLICA_FILE))
	{
		if(file_copy(COM_APP_CLICA_FILE,COM_RDPRE_CLICA_FILE))
		{
  			ERROR("rd ca.pem not exist!!!: %s",COM_RDPRE_CLICA_FILE);
  			return	CSTATUS_NO_CAPEM;
		}
		sync();
	}
	else if((pki_info.plat_type == PLAT_TEST) && check_capem_file_md5sum(COM_RDPRE_CLICA_FILE_UAT))
	{
		if(file_copy(COM_APP_CLICA_FILE,COM_RDPRE_CLICA_FILE_UAT))
		{
			ERROR("rd ca.pem not exist!!!: %s",COM_RDPRE_CLICA_FILE_UAT);
			return	CSTATUS_NO_CAPEM;
		}
		sync();
	}

	if(file_exists(COM_APP_CLIENT_FILE) && (!file_exists(COM_APP_CLIKEY_FILE) || !file_size(COM_APP_CLIKEY_FILE)))
	{
		gl20_certfile_delete();
		ERROR("client.pem exist,clikey.pem not exist!!!");
	}

	/*检测灌装证书文件是否存在*/
    if(file_exists(COM_APP_CLICA_FILE)
	&& file_exists(COM_APP_CLIENT_FILE)
	&& file_exists(COM_APP_CLIKEY_FILE))
    {
        return CSTATUS_WITHKEY_WITHCERT;
    }

    return status;
}

/*********************************************
function:     rtctime2sec
description:  get current timestamp(unit is s)
input:        none,
output:       the current timestamp
return:       none
*********************************************/
static long long pkitime_2sec(struct pki_tm *tm)
{   
    long long timestamp = -1;
    int year = 0, mon = 0, day = 0;
    int hour = 0, min = 0, sec = 0;

    if (NULL == tm)
    {
        ERROR("invalid time pointer");
        return 0;
    }

    year = tm->year;  
    mon  = tm->mon;
    day  = tm->day;
    hour = tm->hour;
    min  = tm->min;
    sec  = tm->sec;

    if(year < 1970 || !year || !mon || mon > 12)
    {
        ERROR(" invalid time : year:%d, mon:%d",year,mon); 
        return 0;
    }

    /* 1..12 -> 11,12,1..10 */
    if (0 >= (int) (mon -= 2))
    {
        mon += 12;    /* Puts Feb last since it has leap day */
        year -= 1;
    }

    timestamp =((long long)((((year/4 - year/100 + year/400 + 367*mon/12 + day) +
          year*365 - 719499
        )*24 + hour /* now have hours */
      )*60 + min    /* now have minutes */
    )*60 + sec);     /* finally seconds */

    return timestamp;
}


/*********************************************
function:     nowtime_2sec
description:  get current timestamp(unit is s)
input:        none,
output:       the current timestamp
return:       none
*********************************************/
static unsigned nowtime_2sec(void)
{
    struct timeval  tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec;
}

CERT_STATUS get_cert_validity(void)
{
    unsigned ret = 0;
    struct pki_tm tmst_start;
    struct pki_tm tmst_end;
    unsigned nowtime, msec;
    CERT_STATUS Cert_st = CERT_UNKOWN;

	if(!pki_info.init_ok)
	{
		ERROR("pki not init");
		return CERT_UNKOWN;  
	}

	if(cert_verify_check())
	{
		ret = CERT_BROKEN;
		ERROR("cert file is broken!!!");
		return CERT_BROKEN;  
	}
	
    ret = jitiot_get_cert_validity_time(&tmst_start,&tmst_end);
    if(ret != 0)
    {
        ERROR("jitiot_get_cert_validity_time error code = 0x%04X\n", ret);
        return CERT_UNKOWN;      
    }

    INFOR(" utctime_start %02d/%02d/%02d, %02d:%02d:%02d",tmst_start.year,tmst_start.mon,tmst_start.day,
    tmst_start.hour,tmst_start.min,tmst_start.sec);             

    INFOR(" utctime_end   %02d/%02d/%02d, %02d:%02d:%02d",tmst_end.year,tmst_end.mon,tmst_end.day,
    tmst_end.hour,tmst_end.min,tmst_end.sec);             

    rtc_gettime(&nowtime, &msec);
    INFOR(" utctime_now   %s ",RTC_STR(nowtime)); 

    unsigned time_start = pkitime_2sec(&tmst_start) - 28800;       
    INFOR(" utctime_start %u",time_start);             

    unsigned time_end  =  pkitime_2sec(&tmst_end)- 28800;
    INFOR(" utctime_end   %u",time_end); 
    
    //nowtime = rtc_time2sec(nowtime) + UnixSec_2000;  /*接口存在问题*/
    nowtime =  nowtime_2sec();
    INFOR(" utctime_now   %u",nowtime); 

    Cert_st = gl20_get_cert_setstatus();
    if(Cert_st)
    {
        INFOR("PKI cert_setstatus %u",Cert_st);  //证书状态
        return Cert_st;
    }

    if(!nowtime || !time_end || !time_start)
    {
        Cert_st =  CERT_UNKOWN;                  //有效性出错
        return Cert_st;
    }

    if(time_end > nowtime)
    {
        if(time_start > nowtime )
        {
            Cert_st =  CERT_VAILD;              //未校时 证书有效
        }
        else if( time_end - nowtime < THRESHOLD_TIME )
        {
            Cert_st =  CERT_THRESHOLD;
        }
        else
        {
            Cert_st =  CERT_VAILD;   
        }    
    }
    else
    {
        Cert_st =  CERT_EXPIRE;
    }
    return Cert_st;
}

static int pki_file_bk_proc(void)
{
	/*灌装证书路径、备份路径*/
	inst_pki_file_backup(CERT_FILE_PATH,CERT_FILE_PATH_BK);
	inst_pki_file_backup(CERT_FILE_PATH_BK,CERT_FILE_PATH);
	return 0;
}

static CERT_STATUS  pki_certfile_status_check(void)
{
    CERT_STATUS Vaild_St = CERT_UNKOWN;
    jitiot_cert_status st = CSTATUS_NOKEY_NOCERT;

    /*执行备份还原*/
    pki_file_bk_proc(); 

	/*检测灌装证书*/
    st = get_cert_status();
    if(st == CSTATUS_NOKEY_NOCERT)
    {
		Vaild_St = CERT_LOST;                  //设置证书丢失状态
		gl20_set_cert_cannres(0);              //清除灌装状态
		ERROR("cert file is lost!!!!");
    }
    else if(st == CSTATUS_WITHKEY_WITHCERT)
    {
		Vaild_St = get_cert_validity();        //检查证书有效期
    }

    gl20_set_cert_ValidSt(Vaild_St);           //设置证书状态

    if(Vaild_St != CERT_VAILD)
    {
        ERROR("PKI CERT vaild_st %u",Vaild_St); //证书异常状态
    }

	return Vaild_St;
}

CERT_STATUS pki_certfile_valid_check(void)
{
    CERT_STATUS Valid_St = CERT_LOST;
    jitiot_cert_status st = CSTATUS_NOKEY_NOCERT;

    /*执行文件状态检测*/
    st = get_certfile_status();
    
    if(st == CSTATUS_WITHKEY_WITHCERT)
    {
         Valid_St = get_cert_validity();       //读取有效性
         gl20_set_cert_ValidSt(Valid_St);      //置证书状态
    }
	return Valid_St;
}


uint8_t  pki_certfile_valid_proc(void)
{
    CERT_STATUS certstat = CERT_VAILD;

    /*执行有效性检查*/
    certstat = pki_certfile_status_check();

	switch (certstat)
	{
		case CERT_VAILD:
			 /*在系统时间正常的时刻，纠正链路状态*/
	       	if(nowtime_2sec() > UnixSec_2024)
	        {
		        if(gl20_get_linktype() == SINGLE_PKI_CONN)
		        {
		            gl20_set_linktype(DOUBLE_PKI_CONN);
		            INFOR(" certfile is valid ,setlinktype 1");  //证书状态,恢复双向链路
		        }
	        }
			break;
		
		case CERT_THRESHOLD:
			{
			    /*证书阈值期对应处理*/
				gl20_set_req_times(DOUBLE_PKI_CONN);
				gl20_set_linktype(DOUBLE_PKI_CONN);
				inst_gl20_set_req_cert(1);
			}
			break;

		case CERT_EXPIRE:          
    	case CERT_LOST:            
		case CERT_CANCELLA:           
    	case CERT_BROKEN: 
			{
				/*证书过期、注销、丢失、损坏状态处理*/
				ERROR(" certstat : %d",certstat);  //预置证书存在
				jitiot_cert_status precertst = get_precertfile_status();
				if(CSTATUS_WITHKEY_WITHCERT_PRE ==  precertst)
				{
		            INFOR(" pre certfile is exist");  //预置证书存在
					gl20_set_req_times(DOUBLE_PKI_CONN);
					gl20_set_linktype(DOUBLE_PKI_CONN);
					inst_gl20_set_req_cert(1);
				}
				else /*预置证书不存在*/
				{
		            ERROR(" pre certfile is nonexist");  //预置证书存在
					gl20_set_req_times(SINGLE_PKI_CONN);
					gl20_set_linktype(SINGLE_PKI_CONN);
					inst_gl20_set_req_cert(1);
				}
    		}
			break;
			
		default:
			break;
	}
	
	return 0;
}

int init_jitiot_path(void)  
{
    unsigned ret = 0;
	static uint32_t emmc_chkcnt = 0;

    if(!pki_info.init_ok)
	{
		/*可读写分区路径*/
	    if(file_exist(COM_PRE_CLICA_FILE))
	    {
			if(check_capem_file_md5sum(COM_PRE_CLICA_FILE))
	    	{
	        	if(!file_copy(COM_APP_CLICA_FILE,COM_PRE_CLICA_FILE))
				{
					sync();
	        		INFOR("file_copy ca.pem file from PRE OK");
	        	}
				else{
					ERROR("file_copy ca.pem file from PRE error");
				}
			}
	    }
		else if((pki_info.plat_type == PLAT_DEVELOP) && check_capem_file_md5sum(COM_RDPRE_CLICA_FILE))
		{
			if(!file_copy(COM_APP_CLICA_FILE,COM_RDPRE_CLICA_FILE)){
				sync();
				INFOR("file_copy ca.pem file from RDPRE OK");
			}
			else{
				ERROR("file_copy ca.pem file from RDPRE error");
			}
		}
		else if((pki_info.plat_type == PLAT_TEST) && check_capem_file_md5sum(COM_RDPRE_CLICA_FILE_UAT))
		{
			if(!file_copy(COM_APP_CLICA_FILE,COM_RDPRE_CLICA_FILE_UAT)){
				sync();
				INFOR("file_copy ca.pem file from RDPRE UAT OK");
			}
			else{
				ERROR("file_copy ca.pem file from RDPRE UAT error");
			}
		}

	    /*确保对应路径、文件存在*/
	    if(!dir_exists(KEYPATH) || !file_exist(COM_APP_CLICA_FILE))
	    {
	        ERROR("KEYPATH error");
			pki_file_bk_proc();  //执行备份还原操作
	        return -1; 
	    }
	    
	    ret = jitiot_global_init(KEYPATH, CERTPATH, COM_APP_CLICA_FILE, 0, 0);
	    if(ret != 0) {
	    	ERROR("jitiot_global_init error code = 0x%04X\n", ret);
	        return ret;
	    }
		pki_info.init_ok = 1;
		INFOR("plat_type: %d, pki_init_ok",pki_info.plat_type);
	}

	if(pki_info.plat_FileSt == PLAT_FILE_DEL)
	{
		pki_info.plat_FileSt = PLAT_NONE;
		INFOR("certfile_update clear");
	}

	/*至多等待EMMC 60s 确保EMMC挂载成功*/
    if(emmc_st() != EMMC_ST_OK)
    {
		if(emmc_chkcnt < 600)
		{
			emmc_chkcnt++;
			return -1;
		}
	}
	else
    {
		INFOR("emmc ok, emmc_chkcnt: %d",emmc_chkcnt);
		emmc_chkcnt = 0;
	}
	
    pki_file_bk_proc();  //执行备份还原操作

	gl20_set_p10_stat(JITIOT_INITSTART);
    INFOR("jitiot_global initTSART");

    return 0;
}


int gl20_pki_init(void)
{
    unsigned ret = 0;
    memset(&pki_info,0,sizeof(pki_info));
    ret |= pthread_mutex_init(&gl20_pki_p10_mtx, NULL);

    if(param_get_by_id_u8(PARA_CFG_PKI_CERT_REQ, &pki_info.req_cert_rpt_flag))
    {
        INIT_WARN("Fail to pki_cert_req");
        ret = -1;
    }

    if(param_get_by_id_u8(PARA_CFG_PKI_CERT_CANNST, &pki_info.cert_cannres))
    {
        INIT_WARN("Fail to CERT CANNST");
        ret = -1;
    }

    if(param_get_by_id_u8(PARA_CFG_GL20_SET_CERTST, &pki_info.cert_setstatus))
    {
        INIT_WARN("Fail to set cerst");
        ret = -1;
    }

    if(param_get_by_id_string(PARA_CFG_GL20_VIN, pki_info.vin,sizeof(pki_info.vin)-1))
    {
        INIT_WARN("Fail to set vin");
        ret = -1;
    }

	if(param_get_by_id_u8(PARA_CFG_GL20_CERT_PLAT,&pki_info.plat_type))
	{
		ERROR("Fail to get plat_type ");
		ret = -1;
	}


	if(VIN_LEN  == strlen(pki_info.vin))
	{
		set_pki_vinst(VIN_WRITE);
	}

    gl20_set_cert_ValidSt(CERT_UNKOWN);            //设置默认状态

    return ret;
}

int check_certfile_status(void)
{
	if(!file_exist(COM_APP_CLICA_FILE) || !file_size(COM_APP_CLICA_FILE))
	{
		return -1;
	}

	if(!file_exist(COM_APP_CLIKEY_FILE) || !file_size(COM_APP_CLIKEY_FILE))
	{
		return -1;
	}

	return 0;
}


static int md5printf(unsigned char *md5)
{		
	sh_print("MD5 : %02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x\n",
		md5[0], md5[1], md5[2], md5[3], md5[4], md5[5], md5[6], md5[7], md5[8], md5[9], md5[10], md5[11],
		md5[12], md5[13], md5[14], md5[15]);
	return 0;
}

static int shcmd_certstatus(unsigned argc, const char **argv)
{
	int intval;
	unsigned int len; 
    unsigned int cert_status;
    unsigned int cert_validity;
    cert_status = get_cert_status();
	
    if(pki_info.plat_type == PLAT_DEVELOP)  sh_print("PKI DEVELOP_PLAT\n");
	else sh_print("PKI TEST_PLAT\n");
	
	if(cert_status == CSTATUS_NOKEY_NOCERT)  sh_print("cert status:%u key not exist,cert not exist\n",cert_status);
    if(cert_status == CSTATUS_NOKEY_NOCERT)  sh_print("cert status:%u key not exist,cert not exist\n",cert_status);
    else if(cert_status == CSTATUS_WITHKEY_WITHCERT)  sh_print("cert status:%u key exist , cert exist\n",cert_status);
    else if(cert_status == CSTATUS_WITHKEY_WITHCERT_PRE)  sh_print("cert status:%u prekey exist , precert exist\n",cert_status);

    if(cert_status == CSTATUS_WITHKEY_WITHCERT)
    {
    	len = sizeof(pki_info.certsn);
    	memset(pki_info.certsn, 0, sizeof(pki_info.certsn));
		memset(pki_info.md5sum, 0, sizeof(pki_info.md5sum));
		get_pki_certSn(pki_info.certsn, &len, &intval);
        cert_validity = get_cert_validity();
		file_getmd5(COM_APP_CLIENT_FILE, pki_info.md5sum); 
		sh_print("certsn : %s\n",pki_info.certsn);
		md5printf(pki_info.md5sum);
        if(cert_validity == CERT_EXPIRE)  sh_print("cert validity:%u cert time expire\n",cert_validity);
        else if(cert_validity == CERT_VAILD) sh_print("cert validity:%u cert time vaild ok\n",cert_validity);
        else if(cert_validity == CERT_THRESHOLD) sh_print("cert validity:%u cert time threshold\n",cert_validity);
        else if(cert_validity == CERT_CANCELLA) sh_print("cert validity:%u cert cancella\n",cert_validity);
		else if(cert_validity == CERT_BROKEN) sh_print("cert validity:%u status broken\n",cert_validity);
        else sh_print("cert validity:%u  time not in cert begin time\n",cert_validity);
    }

    if(pki_info.cert_cannres == CERT_NOCANN)  sh_print("cert not cann!!!\n");
    else if(pki_info.cert_cannres == CERT_CANNOK)  sh_print("cert cann ok\n");
    else if(pki_info.cert_cannres == CERT_CANNFAIL)  sh_print("cert cann fail\n");
    
    sh_leave(0);
}

DECLARE_SHCMD( certstatus,"cert status and validity ","valid 0;unvalid 1");


static int shcmd_setcertst(unsigned argc, const char **argv)
{

    uint16_t set_certst;
    sh_print("set gl20_suspend cmd\n");
    if (argc != 1)
    {
        sh_leave(-1, " argument number (%u) fail\n",argc);
    }
    
    if (sscanf(argv[0], "%hu", &set_certst) != 1)
    {
        sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
    }

    gl20_set_cert_setstatus(set_certst);
    sh_leave(0);
}
DECLARE_SHCMD( setcertst,"cert status and validity ","valid 0;unvalid 1");
/* set suspend shell CMD */

static int
shcmd_pkicerttrig(unsigned argc, const char **argv)
{
    uint16_t set_certreq = 0;
    sh_print("set pkicerttrig cmd\n");
    if (argc > 1)
    {
        sh_leave(-1, " argument number (%u) fail\n",argc);
    }

    if (argc == 1)
    {
        if (sscanf(argv[0], "%hu", &set_certreq) != 1)
        {
            sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
        }
    }
    
    if(set_certreq < 3) set_certreq =3;
     sh_print("shell trig pki cert:%hu\n",set_certreq);
   	 inst_gl20_set_req_cert(set_certreq);
     sh_leave(0);
}
DECLARE_SHCMD(pkicerttrig,
        "set certreq",
        "Usage:pki_cert_trig <reqcnt>\n"
        "<gl20 pki_cert_trig\n");

static int shcmd_clear_cannst(unsigned argc, const char **argv)
{
    sh_print("shcmd_clear_cannst \n");
    gl20_set_cert_cannres(0);
    sh_leave(0);
}
DECLARE_SHCMD(clear_cannst,"cert cannst","");


static int shcmd_pkisavefailed(unsigned argc, const char **argv)
{
    sh_print("shcmd_pkisavefailed \n");
	pki_info.pkisavefailed = 1;
    sh_leave(0);
}

DECLARE_SHCMD(pkisavefailed,"set savefailed","Usage:savefailed <savefailed>\n");




