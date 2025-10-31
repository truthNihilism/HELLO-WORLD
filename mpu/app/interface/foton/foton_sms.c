#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "foton.h"
#include "log_038.h"
#include "cfg_api.h"
#include "tcom_api.h"
#include "at_api.h"
#include "gb32960_api.h"
#include "shell_api.h"
#include "pm_api.h"
#ifdef FUNC_CAR_38
#include "ft_uds_tbox_rule.h"
#endif
#include "foton_api.h"
#ifdef FOTON_AUTO_REG
#include "udef_cfg_api.h"
#endif
#include "dev_api.h"
#include "scom_msg_def.h"
#ifdef FUNC_CAR_38
#include "scom_tl.h"
#endif

extern int 	        ft_message_allow_login;
extern timer_t      ft_messagewake_timer;
extern uint32_t ft_forbid_sleep_set(int flag, int who);

typedef enum
{
    FIP1 = 0,
    FYM1,  
    FDK1,
    FPPDK1,
    FVIN,
    FSW,
    FHW,
    FNET,
    FBJ,
    FRESET,
    FTWAKEUP,
    
} FT_SMS_CMD_ID;

typedef struct 
{
    FT_SMS_CMD_ID id;
    char *name;
    CFG_PARA_ITEM_ID para_id;
    int para_len;
    CFG_DATA_TYPE para_type;
} ft_sms_cmd_struct;

ft_sms_cmd_struct ft_sms_cmd_tab[]=
{
    /*cmd id*/     /*cmd name*/  /*para item id*/        /*para length*/  /*para type*/  
   {   FIP1  ,        "FIP1",    CFG_ITEM_FOTON_URL     ,     256 ,       CFG_DATA_STRING ,},
   {   FYM1  ,        "FYM1",    CFG_ITEM_FOTON_URL     ,     256 ,       CFG_DATA_STRING ,},
   {   FDK1  ,        "FDK1",    CFG_ITEM_FOTON_PORT    ,      2  ,       CFG_DATA_USHORT ,},
   #ifdef FOTON_AUTO_REG
   {   FPPDK1,        "FPPDK1",  EOL_CFG_ITEM_FT_PORT   ,      1  ,       CFG_DATA_UCHAR  ,},
   {   FVIN  ,        "FVIN",    EOL_CFG_ITEM_FOTON_VIN ,      18 ,       CFG_DATA_STRING ,},
   #else
   {   FPPDK1,        "FPPDK1",  CFG_ITEM_FT_PORT       ,      1  ,       CFG_DATA_UCHAR  ,},
   {   FVIN  ,        "FVIN",    CFG_ITEM_FOTON_VIN     ,      18 ,       CFG_DATA_STRING ,},
   #endif
   {   FSW   ,         "FSW",  CFG_ITEM_FTZK_SW_VERSION ,      18 ,       CFG_DATA_STRING ,},
   {   FHW   ,         "FHW",  CFG_ITEM_FTZK_HW_VERSION ,      18 ,       CFG_DATA_STRING ,},
   {   FNET  ,        "FNET",            0 ,                    1 ,       CFG_DATA_UCHAR  ,},
   {   FBJ   ,        "FBJ" ,            0 ,                    1 ,       CFG_DATA_UCHAR  ,},
   {   FRESET,        "FRESET",          0 ,                    0 ,       CFG_DATA_INVALID,},
   {   FTWAKEUP,      "FTWAKEUP",        0 ,                    0 ,       CFG_DATA_INVALID,},
};
static int ft_sms_encode(uint8_t *inbuf, uint8_t inlen,
                                   uint8_t *outbuf)
{
   uint32_t outlen = 0;
   uint8_t *pos, i;
   const char tab[]= "0123456789ABCDEF";
   pos = outbuf;
   for (i = 0; i < inlen; i++)
   {
       *pos++ = tab[0];
       *pos++ = tab[0];
       // ??3??g?4??
       *pos++ = tab[*inbuf >> 4];

       // ??3???4??
       *pos++ = tab[*inbuf & 0x0f];

       inbuf++;
       outlen += 4;
   }

   // ??3?��??P?��??????????P?
   *pos = '\0';
   
   return outlen;
}
static int ft_sms_decode(uint8_t *inbuf, uint8_t inlen,
                               uint8_t *outbuf)
{
   uint8_t i , *pos, outlen = 0;
   log_o(LOG_FOTON, "(%d):%s",inlen,inbuf);
   if(strchr((const char *)inbuf, '#') 
     ||strchr((const char *)inbuf, '*'))
   {
        return 0;      
   }
   for(i = 2; i < inlen; i+=4)
   {
       inbuf = inbuf + 2;
       pos = outbuf + outlen;
       if(*inbuf >= '0' && *inbuf <= '9')
       {
           *pos = (*inbuf - '0')<< 4;
       }
       else 
       {
           *pos = (*inbuf + 10 - 'A' )<< 4; 
       }
       inbuf ++;
       if(*inbuf >= '0' && *inbuf <= '9')
       {
           *pos |= *inbuf - '0';
       }
       else 
       {
           *pos |= *inbuf - 'A' + 10; 
       }
       inbuf ++;
       outlen ++;
   }
   //log_hex_dump(LOG_FOTON ,outbuf, outlen );
   return outlen;
}


int ft_send_sms(uint8_t *data , uint8_t len , uint8_t flag)
{
    at_sms_data_t sms_t;
    TCOM_MSG_HEADER msg;

    memset(&sms_t , 0 , sizeof(sms_t));
    if (flag)
    {
        sms_t.len = ft_sms_encode(data, len ,sms_t.buf );
    }
    else 
    {
        memcpy(sms_t.buf, data, len); 
        sms_t.len = len;
    }
    log_o(LOG_FOTON,"response(%d):[%s]",sms_t.len,sms_t.buf);
    msg.msgid = AT_MSG_ID_SMS_SEND;
    msg.sender = MPU_MID_FOTON;
    msg.receiver = MPU_MID_AT;
    msg.msglen = sms_t.len + sizeof(sms_t.len);
    //memcpy(sms_t.buf, data, len); 
    //sms_t.len = len;
    return tcom_send_msg(&msg, &sms_t);
}
static int ft_sms_set_para(uint8_t cmd_index ,char *cmd_pos)
{
    uint16_t status = 0;
    char buf[50] = {0};
    
    switch (ft_sms_cmd_tab[cmd_index].id)
    {
        case FIP1:
        case FYM1:
            memset(ft_addr.url , 0 , sizeof(ft_addr.url));
            memcpy(ft_addr.url, cmd_pos ,strlen((const char *)cmd_pos ));
            ft_set_addr(ft_addr.url, ft_addr.port);  
            break;
        case FDK1:
            sscanf(cmd_pos, "%hu", &ft_addr.port);
            ft_set_addr(ft_addr.url, ft_addr.port);  
            break;
        case FNET:
        {
            if(1 == sscanf(cmd_pos,"%hu", &status))
            {
                log_o(LOG_FOTON,"shell cmd:%s",status?"tcpopen":"tcpclose");
                status?shell_cmd_exec("tcpopen", NULL, 0):shell_cmd_exec("tcpshut" , NULL , 0);
            }
            break;
        }    
        case FBJ:
        { 
            sprintf(buf, "gbtestwarn %s", cmd_pos);
            log_o(LOG_FOTON,"shell cmd:%s",buf);
            shell_cmd_exec(buf, NULL, 0);
            break;
        }    
        
        case FPPDK1:        
            if(1 == sscanf(cmd_pos,"%hu", &status))
            {
                 sprintf(buf, "ftsetport %d", status);
                 shell_cmd_exec(buf, NULL, 0);
            }
            break;
        case FVIN:
            sprintf(buf, "ftsetvin %s",cmd_pos);
            log_o(LOG_FOTON,"shell cmd:%s",buf);
            shell_cmd_exec(buf, NULL, 0);
            break;
        default:
        {  
            #if 0
            if(0 != ft_sms_cmd_tab[cmd_index].para_id)
            {
                if(CFG_DATA_STRING == ft_sms_cmd_tab[cmd_index].para_type)
                {
                    cfg_set_para(ft_sms_cmd_tab[cmd_index].para_id, 
                        cmd_pos , ft_sms_cmd_tab[cmd_index].para_len);
                }
                else 
                {   
                    sscanf(cmd_pos , "%hu", &status);
                    cfg_set_para(ft_sms_cmd_tab[cmd_index].para_id, &status ,
                          ft_sms_cmd_tab[cmd_index].para_len );  
                }
            }
            #endif
            break;
        }
    }
    return  0;
}

#ifdef FUNC_CAR_38
static int ft_handle_sms(uint8_t *cmd, uint8_t len, uint8_t *ack)
{
    static uint8_t cmd_max = sizeof(ft_sms_cmd_tab)/sizeof(ft_sms_cmd_tab[0]);
    uint8_t cmd_index = 0;
    
    int ack_len = 0;
    log_o(LOG_FOTON,"receive sms(length %d):%s",len,cmd);
    for(cmd_index = 0; cmd_index < cmd_max; cmd_index++)
    {
        //log_o(LOG_FOTON,"cmd:%s;(%d):%s",cmd,cmd_index,ft_sms_cmd_tab[cmd_index].name);
        if(strstr((const char *)cmd, ft_sms_cmd_tab[cmd_index].name))
        {
            char *cmd_pos;
            uint16_t status = 0;
            if(len > 0 && (cmd_pos = strchr((const char *)cmd, '=')))/*para set*/
            {
                log_o(LOG_FOTON,"receive sms para set(%d):%s",len,cmd_pos + 1);
                ack_len = ft_sms_set_para(cmd_index, cmd_pos + 1);
            }
            else if (FRESET == ft_sms_cmd_tab[cmd_index].id)
            {
                log_o(LOG_FOTON,"cmd: terminal ressart");
                // pm_send_evt(MPU_MID_FOTON, PM_EVT_RESTART_4G_REQ);
            }
			else if(FTWAKEUP == ft_sms_cmd_tab[cmd_index].id)
			{
				log_o(LOG_FOTON,"cmd: Wake up by SMS, connect to the platform");
				ft_message_allow_login = 1;//short message wakeup allow to login
                st_set_vir_on(VIRON_MESSAGE_WAKEUP);
                ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_SMS_WAKE);
                tm_stop(ft_messagewake_timer);
				tm_start(ft_messagewake_timer, 180*1000, TIMER_TIMEOUT_REL_ONCE);
                log_o(LOG_FOTON,"recv message wakeup reset timer");
                char re[12] = {"set success"};  //"?�m��?\"
                ack_len = strlen(re);
                memcpy(ack, re, ack_len + 1);  // �̫O�`?�Fnull?���
			}
            else   /*paramiter refer*/
            {
                char *ack_pos = (char *)ack;
                log_o(LOG_FOTON,"receive sms para refer(%d):%s",len,cmd);
                ack_len = strlen((const char *)ft_sms_cmd_tab[cmd_index].name);
                memcpy(ack_pos, ft_sms_cmd_tab[cmd_index].name , ack_len );
                ack_pos = ack_pos + ack_len;
                memcpy(ack_pos, "=" , 1 );
                ack_pos = ack_pos + 1;
                ack_len ++;
                switch (ft_sms_cmd_tab[cmd_index].id)
                {
#if 0
                    case FSW:
                        get_uds_sw_ver((UDS_DID_VER*)ack_pos);
                        log_o(LOG_FOTON,"termninal soft version:%s",ack_pos);
                        break;
#endif
                    case FNET:
                        sprintf(ack_pos,"0%d",gb_get_pendflag()?0:1);
                        break;
                    case FBJ:
                        sprintf(ack_pos,"0%d",gb_data_warn_stat());
                        break;
                    #ifdef FOTON_AUTO_REG
                    case FPPDK1:
                        cfg_get_eol_para(ft_sms_cmd_tab[cmd_index].para_id, &status ,
                                    (unsigned int *)&ft_sms_cmd_tab[cmd_index].para_len );
                        sprintf(ack_pos ,"%hu", status);
                        break;
                    case FVIN:
                        cfg_get_eol_para(ft_sms_cmd_tab[cmd_index].para_id, ack_pos, 
                                (unsigned int *)&ft_sms_cmd_tab[cmd_index].para_len );
                        break;
                    #endif     
                    default:
                    {            
                        if(0 != ft_sms_cmd_tab[cmd_index].para_id)
                        {
                            if(CFG_DATA_STRING == ft_sms_cmd_tab[cmd_index].para_type)
                            {
                                cfg_get_para(ft_sms_cmd_tab[cmd_index].para_id, ack_pos ,
                                    (unsigned int *)&ft_sms_cmd_tab[cmd_index].para_len );
                            }
                            else 
                            {
                                cfg_get_para(ft_sms_cmd_tab[cmd_index].para_id, &status ,
                                    (unsigned int *)&ft_sms_cmd_tab[cmd_index].para_len );
                                sprintf(ack_pos, "%hu", status);
                            }
                        }
                        break;
                    }    
                }
                ack_len += strlen((const char *)ack_pos);
                log_o(LOG_FOTON,"ack(%d):%s", ack_len, ack);
            }
            break;
        }
    }

    return ack_len;
}
#endif

#ifdef DEBUG_BUILD
static void ft_weak_clys_parse_values(const uint8_t *buf, int *value1, int *value2, int *value3) 
{
    const char *equal_pos = strchr((const char*)buf, '=');
    if (equal_pos == NULL) {
        log_e(LOG_FOTON,"equal_pos is null");
        return;
    }
    const char *values_part = equal_pos + 1;
    const char *hash_pos = strchr(values_part, '#');
    size_t values_length = hash_pos ? (hash_pos - values_part) : strlen(values_part);
    char values[values_length + 1];
    strncpy(values, values_part, values_length);
    values[values_length] = '\0';
 
     // �ָ���ֵ
    // ѡ��ָ�����֧��'*'��','
    if (strchr(values, '*'))
    {
        char *token = strtok(values, "*");
        if (token != NULL) {
            *value1 = atoi(token); // ����һ����ֵ���� value1
            token = strtok(NULL, "*");
        }
        if (token != NULL) {
            *value2 = atoi(token); // ���ڶ�����ֵ���� value2
            token = strtok(NULL, "#");
        }
        if (token != NULL) {
            *value3 = atoi(token); // ����������ֵ���� value3
        }
    }
    else if (strchr(values, ','))
    {
        char *token = strtok(values, ",");
        if (token != NULL) {
            *value1 = atoi(token); // ����һ����ֵ���� value1
            token = strtok(NULL, ",");
        }
        if (token != NULL) {
            *value2 = atoi(token); // ���ڶ�����ֵ���� value2
            token = strtok(NULL, "#");
        }
        if (token != NULL) {
            *value3 = atoi(token); // ����������ֵ���� value3
        }
    }
    return;
}
#endif // DEBUG
static int ft_weak_clys_parse_check(int value1, int value2, int value3) 
{
    if (value1 < 3 || value1 > 20) {
        log_e(LOG_FOTON,"value1 (%d) Out of valid range (3~20)\n", value1); 
        return 0; // ?�^0?��????
    }
    if (value2 < 2 || value2 > 24) { //?���P����?�p?_2?p?
        log_e(LOG_FOTON,"value2 (%d) Out of valid range (2~24)\n", value2);
        return 0; // ?�^0?��????
    }
    if (value3 < 1 || value3 > 15) {
        log_e(LOG_FOTON,"value3 (%d) Out of valid range (1~15)\n", value3);
        return 0; // ?�^0?��????
    }
    return 1; // ?�^1?��ܦ��?
}

int ft_do_sms(uint8_t *inbuf, int inlen)
{
#ifdef FUNC_CAR_38
    uint8_t *pos,*ack_pos ,*buf;
    uint8_t ack_len = 0 ,data_len = 0, cmd_len,len = 0 , flag = 1;
    uint8_t symbol[2] = {0} , data[270] = {0}, cmd[100],ack[400] = {0};
    int wake_time = 0, wake_cycle = 0, rewake_cycle = 0;
    uint8_t msg[23] = {0}; 
    int ret = 0;
    
    len = ft_sms_decode(inbuf, inlen , data); 
    if(0 < len)
    {
        buf = data; 
    }
    else 
    {
        buf = inbuf;
        len = inlen;
        flag = 0;
    } 
    memset(ack, 0 , sizeof(ack));
    ack_pos = ack;

    if( ( memcmp ( buf, "WKP*#123456#", strlen ( "WKP*#123456#" ) ))  == 0)
    {
        log_o ( LOG_FOTON, "receive message WKP*#123456#");
        memcpy(buf, "FTWAKEUP#", strlen("FTWAKEUP#"));
        len = strlen("FTWAKEUP#");
    }
    else if( ( memcmp ( buf, "FWEAK_CLYS=", strlen ( "FWEAK_CLYS=" ) ))  == 0)
    {
        ft_weak_clys_parse_values(buf, &wake_time, &wake_cycle, &rewake_cycle);
        if (!ft_weak_clys_parse_check(wake_time, wake_cycle, rewake_cycle))
        {
            return -1;
        }
    
        ft_message_allow_login = 1;//short message wakeup allow to login
        st_set_vir_on(VIRON_MESSAGE_WAKEUP);
        ft_forbid_sleep_set(FORBID_SET,FT_FORBID_SLEEP_ID_SMS_WAKE);
        tm_stop(ft_messagewake_timer);
        tm_start(ft_messagewake_timer, wake_time*60*1000, TIMER_TIMEOUT_REL_ONCE);
        log_o(LOG_FOTON,"recv message wakeup reset timer");
        msg[0] = 0xFF;
        msg[1] = (uint8_t)wake_cycle;
        msg[2] = (uint8_t)rewake_cycle;
        log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrlnew send<<<<<<<<<<<<<", msg, 23);
        ret = scom_tl_send_msg(SCOM_TL_CMD_LCCTRLNEW_CAN_SEND, msg, 23);
        log_i(LOG_LCCTRL, "scom_tl_send_frame trans to mcu error:%d",ret);
    }
    while(len)
    {
        memset(cmd , 0, sizeof(cmd));
        memset(symbol , 0, sizeof(symbol));
        if((pos = (uint8_t *)strchr((const char *)buf, '*')))
        {
            memcpy(symbol, "*", 1); 
            cmd_len = pos - buf;
        }
        else if((pos = (uint8_t *)strchr((const char *)buf, '#')))
        {
            memcpy(symbol, "#", 1); 
            cmd_len = pos - buf;
        }
        else 
        {
            memcpy(symbol, "#", 1);
            cmd_len = len;
        }
        
        memcpy(cmd, buf ,cmd_len);
        if(0 < (data_len = ft_handle_sms(cmd , cmd_len , ack_pos)))
        {
            memcpy(ack_pos + data_len, symbol, 1);
            data_len +=  1;
            ack_pos += data_len;
            ack_len += data_len;
            memset(ack_pos, 0 , sizeof(ack)-ack_len);
            log_o(LOG_FOTON,"ack data (%d):%s",ack_len,ack);
        }
        buf = pos + 1;
        len = len - cmd_len - 1;
        if(0 == memcmp((const char *)symbol,"#",1))
        {
            log_o(LOG_FOTON,"sms parse finish ");
            break;
        }
    }

    /* send sms */
    if(0 < ack_len)
    {
        log_o(LOG_FOTON,"response(%d):[%s]",ack_len,ack);
        ft_send_sms(ack, ack_len, flag);
    }
#endif //end of FUNC_CAR_38
    return 0;
}



