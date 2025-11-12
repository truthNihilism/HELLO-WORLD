#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <sys/time.h>
#include <pthread.h>
#include "log.h"
#include "./include/inst_se_api.h"
#include "shell.h"
#include "gl_fun_config.h"
#include "param.h"
#include "inst_se.h"

G6_SE_INFO g6_se_info;
static pthread_mutex_t g6_se_data = PTHREAD_MUTEX_INITIALIZER;
#define SE_DAT_LOCK()          pthread_mutex_lock(&g6_se_data)
#define SE_DAT_UNLOCK()        pthread_mutex_unlock(&g6_se_data)


int make_se_soft_id(void)
{
    unsigned char sn[17] = {0};
    unsigned int len = 13;
    unsigned int i = 0;
    unsigned char seid_sfx[4] = {"GDC"};
    // get_config_veh_func_info(VEH_FUNC_INFO_SE_SFX,seid_sfx,strlen((const char *)seid_sfx));
    param_set_by_id_string(PARAM_CFG_G6_SEID_SFR, (char *)seid_sfx, 1);
    g6_se_info.seid[i++] = seid_sfx[0];
    g6_se_info.seid[i++] = seid_sfx[1];
    g6_se_info.seid[i++] = seid_sfx[2];
    param_get_by_id_string(PARA_CFG_ID_FT_DEV_SN, (char *)sn, len);
    if(sn!=NULL)
    {
        // g6_se_info.seid[i++] = '0';
        // g6_se_info.seid[i++] = '0';
        // g6_se_info.seid[i++] = '0';
        // g6_se_info.seid[i++] = '0';
        // g6_se_info.seid[i++] = '0';
        memcpy(g6_se_info.seid+i,sn,len);
        if(strlen((const char *)g6_se_info.seid) != 16)
        {
            ERROR("Generate se id err:%s,len:%d", g6_se_info.seid,strlen((const char *)g6_se_info.seid));
            return -1;
        }
        INFOR("Generate se id:%s", g6_se_info.seid);
        g6_se_info.seid_len = strlen((const char *)g6_se_info.seid);
        return 0;
    }
    else
    {
        ERROR("Generate se id err:%s", g6_se_info.seid);
        return -1;
    }
}



int g6_se_init(void)
{  
    int ret = 0;

    memset(&g6_se_info, 0, sizeof(G6_SE_INFO));
    g6_se_info.se_ver_len = sizeof(g6_se_info.se_ver);
    g6_se_info.seid_len = sizeof(g6_se_info.seid);
    g6_se_info.sm2_pubkey_len = sizeof(g6_se_info.sm2_pubkey);
    g6_se_info.sm2_za_len = sizeof(g6_se_info.sm2_za);
    g6_se_info.status = SE_INIT_ERROR;

    INFOR("init se cfg");

    if(param_get_by_id_u8(PARA_CFG_G6_SE_ADAPTIVE, &g6_se_info.se_code ))
    {
        ERROR("Get se code failed!");
    }
    else
    {
        INFOR("get se code:%d",g6_se_info.se_code);
    }   

    make_se_soft_id();
    if(inst_se_init(&g6_se_info))
    {
        g6_se_info.status = SE_INIT_ERROR;
        param_set_by_id_u64(PARA_CFG_G6_SE_STATU,1,0);
        ERROR("se init error");
        ret = -1;
    }
    else
    {
        g6_se_info.status = SE_INIT_SUCCESS;
        param_set_by_id_u64(PARA_CFG_G6_SE_STATU,0,0);
        param_set_by_id_hex(PARA_CFG_SE_PUB_KEY,(char *)g6_se_info.sm2_pubkey,1,64);
        param_set_by_id_string(PARAM_CFG_SE_TYPE, (char *)get_g6_se_name(), 1);
        param_set_by_id_string(PARAM_CFG_G6_SE_ID, (char *)g6_se_info.seid, 1);
        param_set_by_id_u8(PARA_CFG_G6_SE_ADAPTIVE,g6_se_info.se_code ,0);
        IDUMP("sm2_pubkey : ",g6_se_info.sm2_pubkey,g6_se_info.sm2_pubkey_len);
        INFOR("se init success");
        ret = 0;
    }

    return ret;
}

int inst_se_get_sm2_sign_with_za(unsigned char *in_buf, unsigned int in_buf_len, unsigned char *out_buf, unsigned int *p_out_buf_len)
{
    if(SE_INIT_ERROR == g6_se_info.status)
    {
        g6_se_init();
        return -1;
    }
    SE_DAT_LOCK();
    if(inst_se_sm2_sign_with_za(SE_PRIKEY_ID, g6_se_info.sm2_za, g6_se_info.sm2_za_len, in_buf, in_buf_len, out_buf, p_out_buf_len,g6_se_info.seid))
    {
        //inst_se_reset();
        g6_se_init();
        if(inst_se_sm2_sign_with_za(SE_PRIKEY_ID, g6_se_info.sm2_za, g6_se_info.sm2_za_len, in_buf, in_buf_len, out_buf, p_out_buf_len,g6_se_info.seid))
        {
            g6_se_info.status = SE_INIT_ERROR;
            SE_DAT_UNLOCK();
            ERROR("try SM2 fail, set error flag!");
            return -1;
        }
        SE_DAT_UNLOCK();
        ERROR("g6 se sm2 sign with za err, but success after reset");
        return 0;
    }
    else
    {
        SE_DAT_UNLOCK();
        return 0;
    }
}

unsigned char inst_se_get_sestatus(void)
{
    unsigned char se_status;
    SE_DAT_LOCK();
    se_status = g6_se_info.status;
    SE_DAT_UNLOCK();
    
    return se_status;
}

int inst_se_get_seid(unsigned char *buf)
{
    SE_DAT_LOCK();
    memcpy(buf, g6_se_info.seid, g6_se_info.seid_len);
    SE_DAT_UNLOCK();
    
    return g6_se_info.seid_len;
}

int inst_se_get_seid_len(void)
{ 
    return g6_se_info.seid_len;
}

int inst_se_get_pubkey_len(void)
{
    return g6_se_info.sm2_pubkey_len;
}

int g6_se_set_seid_prifix(unsigned char *buf)
{
    SE_DAT_LOCK();
    memcpy(g6_se_info.seid, buf, g6_se_info.seid_len);
    SE_DAT_UNLOCK();
    
    return g6_se_info.seid_len;
}

int inst_se_get_pubkey(unsigned char *buf)
{
    SE_DAT_LOCK();
    memcpy(buf, g6_se_info.sm2_pubkey, g6_se_info.sm2_pubkey_len);
    SE_DAT_UNLOCK();

    return g6_se_info.sm2_pubkey_len;
}



int inst_check_se_sm2_verify_with_za(unsigned char *data, unsigned int data_len,unsigned char *sign_data, unsigned int signdata_len)
{
    int ret = -1;
    SE_DAT_LOCK();
    ret = inst_se_sm2_verify_with_za(SE_PUBKEY_ID, g6_se_info.sm2_za, g6_se_info.sm2_za_len, data, data_len, sign_data, signdata_len, g6_se_info.seid);
    SE_DAT_UNLOCK();
    return ret;
}   


void shellprintf_str(char *title, char *buf)
{
    INFOR(" |-[%-15s]: ", title);
    INFOR("%s",  buf);
    INFOR("\n");
}
void shellprintf_hex(char *title, unsigned char *buf, int len)
{
    int i =0 , j =0;
    char str[128] = {0};
    unsigned int str_len = 0;
    sprintf(str,"%-15s : ",title);
    sh_print("%-15s : ", title);
    str_len = strlen(str);
    for(i = 0; i < len; i++)
    {
        sh_print("%02X ", buf[i]);
        if((i+1)%20 == 0)
        {
            sh_print("\r\n");
            for(j=0;j<str_len;j++)
                sh_print(" ");
        }
    }
    sh_print("\n");
    //sh_leave(0);
}

void g6_dump_se_info(void)
{   
    sh_print("SE-TYPE: %s\n",   get_g6_se_name());
    sh_print("SE-INIT-STA: %s\n", (SE_INIT_SUCCESS == g6_se_info.status)?"SUCCESS":"FAILURE");
    sh_print("SE-ID: %s\n",g6_se_info.seid);
    shellprintf_hex("SE-VER", g6_se_info.se_ver, g6_se_info.se_ver_len);
    shellprintf_hex("SE-ZA", g6_se_info.sm2_za, g6_se_info.sm2_za_len);
    shellprintf_hex("SE-PUB-KEY", g6_se_info.sm2_pubkey, g6_se_info.sm2_pubkey_len);
}

static int 
shcmd_dumpse(unsigned argc, const char **argv)
{
    g6_dump_se_info();
    sh_leave(0);
}

DECLARE_SHCMD(dumpse,
    "dump se info",
    "Usage: dumpse <none>\n");
    
int g6_se_get_sm2_sign_with_za_test(unsigned char *in_buf, unsigned int in_buf_len, unsigned char *out_buf, unsigned int *p_out_buf_len)
{   
    return (inst_se_get_sm2_sign_with_za(in_buf, in_buf_len, out_buf, p_out_buf_len));    
}

int g6_se_sign_and_verify(void)
{
    if(SE_INIT_SUCCESS != g6_se_info.status) return 0;
    static int sign_cnt,verify_cnt;
    char in_buf[1024]={0};
    unsigned int in_buf_len = 16;    
    unsigned char out_buf[64]={0};
    unsigned int out_buf_len = 0;
    int ret = -1;
    
	const char digits[] = "0123456789"; // ��ѡ���ַ���������ֻ��������
    srand((unsigned int)time(NULL)); 
	int i;
    
    for (i = 0; i < in_buf_len; i++) {  
        // ����������ַ� '0' �� '9'  
        in_buf[i] = digits[rand() % 10]; 
    }
    in_buf[in_buf_len] = '\0';
    
    ret = inst_se_get_sm2_sign_with_za((unsigned char *)in_buf, in_buf_len, out_buf, &out_buf_len);

    if(!ret)
    {
        sign_cnt++;
        ERROR("SM2-SIGN-INPUT",(unsigned char *)in_buf,in_buf_len);
        ERROR("SM2-SIGN",out_buf, out_buf_len);
        ERROR("sm2 sign success!,sign_cnt:%d\n",sign_cnt);
    }
    else
    {
        sign_cnt=0;
        ERROR("sm2 sign failed!,sign_cnt:%d\n",sign_cnt);
    }

    ret = inst_check_se_sm2_verify_with_za((unsigned char *)in_buf , in_buf_len , out_buf,out_buf_len);
    if(!ret)
    {
        verify_cnt++;
        ERROR("SM2 Sign Verify success!,verify_cnt:%d\n",verify_cnt);
    }
    else
    {
        verify_cnt=0;
        ERROR("SM2 Sign Verify failed!,verify_cnt:%d\n",verify_cnt);
    }
    return ret;
}

#if G6_INSPECTION_CERT
static int 
shcmd_sm2sign(unsigned argc, const char **argv)
{
    char in_buf[2000];
    unsigned int in_buf_len = 0;    
    unsigned char out_buf[64];
    unsigned int out_buf_len = 0;
    int ret = -1;
    if(argc != 1)
    {
        sh_print("Usage: sm2test <need signature data> !\n");
        sh_leave(0);
    }

    in_buf_len = strlen(argv[0]);
    if(in_buf_len >= sizeof(in_buf))
    {
        sh_print("input signature data len is to long!\n");
        sh_leave(0);
    }

    memcpy(in_buf, argv[0], in_buf_len);
    in_buf[in_buf_len] = '\0';  // 手动添加终止符
    
    memset(out_buf, 0, out_buf_len);
    
    ret = inst_se_get_sm2_sign_with_za((unsigned char *)in_buf, in_buf_len, out_buf, &out_buf_len);

    if(!ret)
    {
        shellprintf_hex("SM2-SIGN-INPUT",(unsigned char *)in_buf,in_buf_len);
        shellprintf_hex("SM2-SIGN",out_buf, out_buf_len);
    }
    else
    {
        sh_print("sm2 sign failed!\n");
    }

    ret = inst_check_se_sm2_verify_with_za((unsigned char *)in_buf , in_buf_len , out_buf,out_buf_len);
    if(!ret)
    {
        sh_print("SM2 Sign Verify success!\n");
    }
    else
    {
        sh_print("SM2 Sign Verify failed!\n");
    }
    sh_leave(0);
}

DECLARE_SHCMD(sm2sign,
    "sm2 signature",
    "Usage: sm2test <need signature data>\n");

#endif
