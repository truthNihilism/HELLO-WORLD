#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/times.h>
#include "init.h"
#include "log.h"
#include "list.h"
#include "can_api.h"
#include "cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "tcom_api.h"
#include "nm_api.h"
#include "sock_api.h"
#include "../support/protocol_038.h"
#include "pm_api.h"
#include "can_api.h"
#include "lcctrl_can.h"
#include "lcctrl.h"
#include "lcctrl_sm.h"
#include "lcctrl_shell.h"
#include "scom_msg_def.h"
#include "scom_api.h"
#include "md5.h"
#include "timer.h"
#include "udef_cfg_api.h"
#include "tbox_limit.h"
#include "lcctrl_req.h"
#include "foton_api.h"
#include "../foton/foton.h"

static uint64_t lcctrl_sleep_flag;
static pthread_mutex_t lcctrl_sleep_flag_mutex;
static char lcctrl_vin[18];

extern int  scom_dev_send(unsigned char *buf, unsigned int len);

/****************************************************************
function:     lcctrl_vehicle_check
description:  check vehicle type if M4
input:        none
output:       1 : M4 ; 0 : other
return:       algorithm key length
****************************************************************/
int lcctrl_vehicle_check()
{
    unsigned char veh_type = ft_get_cartype();

    if( veh_type == 0 || veh_type == 3 )
    {
        return 1;
    }
    else if ( veh_type == 1 || veh_type == 2 || veh_type == 4 || veh_type == 6 || veh_type == FT_VB2_EV_VEHICLE )
    {
        return 0;
    }
    log_e( LOG_LCCTRL , "vehicle type error , %d" , veh_type );
    return -1;
}

/****************************************************************
function:     lcctrl_get_contact_key
description:  foton long range control get contact key
input:        buff , buff length
output:       algorithm key
return:       algorithm key length
****************************************************************/
int lcctrl_get_contact_key( unsigned char* key , unsigned int len)
{
    if( len < FT_CTRL_CONTACT_KEY_LENGTH || key == NULL)
    {
        log_e( LOG_LCCTRL , "Input parameter invalid , length %d ",len);
        return 0;
    }

    unsigned int length = 22;
    unsigned char contact[22];

    cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, contact, &length);
    
    memcpy( key , contact + FT_CTRL_VEHICLE_ID_LENGTH , FT_CTRL_CONTACT_KEY_LENGTH );

    return FT_CTRL_CONTACT_KEY_LENGTH;
}

/****************************************************************
function:     lcctrl_set_contact_key
description:  foton long range control set contact key
input:        buff , buff length
output:       none
return:       set length
****************************************************************/
int lcctrl_set_contact_key( unsigned char* key , unsigned int len)
{
    if( len < FT_CTRL_CONTACT_KEY_LENGTH || key == NULL)
    {
        log_e( LOG_LCCTRL , "Input parameter invalid , length %d ",len);
        return 0;
    }

    unsigned int length = 22;
    unsigned char contact[22];

    cfg_get_para( CFG_ITEM_BCM_CONTACT_ID_KEY , contact, &length);
    memcpy( contact + FT_CTRL_VEHICLE_ID_LENGTH, key , FT_CTRL_CONTACT_KEY_LENGTH );
    cfg_set_para( CFG_ITEM_BCM_CONTACT_ID_KEY , contact , length );

    return FT_CTRL_CONTACT_KEY_LENGTH;
}

/****************************************************************
function:     lcctrl_get_contact_local_id
description:  foton long range control get local vehicle ID
input:        buff , buff length
output:       id (long range control local vehicle ID)
return:       success -- local vehicle ID length
              fail    -- 0
****************************************************************/
int lcctrl_get_contact_local_id( unsigned char* id , unsigned int len)
{
    if( id == NULL || len < FT_CTRL_VEHICLE_ID_LENGTH )
    {
        log_e( LOG_LCCTRL , "Input parameter invalid , length %d ",len);
        return 0;
    }
    unsigned int length = 22;
    unsigned char contact[22];
    cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, contact, &length);
    
    memcpy( id , contact , FT_CTRL_VEHICLE_ID_LENGTH );

    return FT_CTRL_VEHICLE_ID_LENGTH;
}

/****************************************************************
function:     lcctrl_set_contact_local_id
description:  foton long range control set local vehicle ID
input:        buff , buff length
output:       none
return:       success -- local vehicle ID length
              fail    -- 0
****************************************************************/
int lcctrl_set_contact_local_id( unsigned char* id , unsigned int len)
{
    if( len < FT_CTRL_VEHICLE_ID_LENGTH || id == NULL)
    {
        log_e( LOG_LCCTRL , "Input parameter invalid , length %d ",len);
        return 0;
    }
    unsigned int length = 22;
    unsigned char contact[22];
    
    cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, contact, &length);
    memcpy( contact , id , FT_CTRL_VEHICLE_ID_LENGTH );
    cfg_set_para( CFG_ITEM_BCM_CONTACT_ID_KEY , contact , length );
    
    return FT_CTRL_VEHICLE_ID_LENGTH;
}

/****************************************************************
function:     lcctrl_get_contact_local_id
description:  foton long range control get local vehicle ID
input:        buff , buff length
output:       id (long range control local vehicle ID)
return:       success -- tsp vehicle ID length
              fail    -- 0
****************************************************************/
int lcctrl_get_contact_tsp_id( unsigned char* id , unsigned int len)
{
    if( len < FT_CTRL_VEHICLE_ID_LENGTH || id == NULL )
    {
        log_e( LOG_LCCTRL , "Input parameter invalid , length %d ",len);
        return -1;
    }
    unsigned int length = FT_CTRL_VEHICLE_ID_LENGTH;
    
    cfg_get_para(CFG_ITEM_TSP_CONTACT_ID, id, &length);
    
    return length;
}

/****************************************************************
function:     lcctrl_get_contact_local_id
description:  foton long range control get local vehicle ID
input:        buff , buff length
output:       id (long range control local vehicle ID)
return:       0  success
              other fail
****************************************************************/
int lcctrl_set_contact_tsp_id( unsigned char* id , unsigned int len)
{
    if( len < FT_CTRL_VEHICLE_ID_LENGTH || id == NULL)
    {
        log_e( LOG_LCCTRL , "Input parameter invalid , length %d ",len);
        return -1;
    }
    return cfg_set_para(CFG_ITEM_TSP_CONTACT_ID, id, FT_CTRL_VEHICLE_ID_LENGTH);
}

/****************************************************************
function:     ft_send_vin_change
description:  ft send lcctrl vin have change
input:        none
output:       none
return:       0  success
              other fail
****************************************************************/
int ft_send_lcctrl_vin_change()
{
	TCOM_MSG_HEADER msg;

    msg.sender   = MPU_MID_FOTON;
    msg.receiver = MPU_MID_LCCTRL;
    msg.msgid    = LCCTRL_MSG_VIN_CHANGE;
    msg.msglen   = 0;
    log_e(LOG_LCCTRL , "send vin change");
    return tcom_send_msg(&msg, NULL);
}


int lcctrl_ack_foton(tsp_ctrl_msg *cmd)
{
	TCOM_MSG_HEADER msg;

    msg.sender   = MPU_MID_LCCTRL;
    msg.receiver = MPU_MID_FOTON;
    msg.msgid    = FT_MSG_LCCTRL_SEND_RESULT;
    msg.msglen   = sizeof(tsp_ctrl_msg);

    if (tcom_send_msg(&msg, cmd))
    {
    	log_e(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send error!");
        return LCCTRL_ERROR_INSIDE;
    }
    log_i(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send success!");
    return LCCTRL_OK;
}

//发送电池加热控制消息的ack给 FOTON 模块，通过tcom_send_msg接口
int lcctrl_battheat_ack_foton(tsp_ctrl_msg *cmd)
{
	TCOM_MSG_HEADER msg;

    msg.sender   = MPU_MID_LCCTRL;//电池加热控制消息的ack给 FOTON 模块
    msg.receiver = MPU_MID_FOTON;
    msg.msgid    = FT_MSG_LCCTRL_BATTHEAT_RESULT;
    msg.msglen   = sizeof(tsp_ctrl_msg);

    if (tcom_send_msg(&msg, cmd))
    {
    	log_e(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send error!");
        return LCCTRL_ERROR_INSIDE;
    }
    log_i(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send success!");
    return LCCTRL_OK;
}

int lcctrl_timing_preheat_ack_foton(tsp_ctrl_msg *cmd)
{
	TCOM_MSG_HEADER msg;
    msg.sender   = MPU_MID_LCCTRL;//控制消息的ack给 FOTON 模块
    msg.receiver = MPU_MID_FOTON;
    msg.msgid    = FT_MSG_LCCTRL_TIMING_PREHEAT_RESULT;
    msg.msglen   = sizeof(tsp_ctrl_msg);
    if (tcom_send_msg(&msg, cmd))
    {
    	log_e(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send error!");
        return LCCTRL_ERROR_INSIDE;
    }
    log_i(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send success!");
    return LCCTRL_OK;
}
int lcctrl_charge_keepwarm_ack_foton(tsp_ctrl_msg *cmd)
{
	TCOM_MSG_HEADER msg;
    msg.sender   = MPU_MID_LCCTRL;//控制消息的ack给 FOTON 模块
    msg.receiver = MPU_MID_FOTON;
    msg.msgid    = FT_MSG_LCCTRL_CHARGE_KEEPWARM_RESULT;
    msg.msglen   = sizeof(tsp_ctrl_msg);
    if (tcom_send_msg(&msg, cmd))
    {
    	log_e(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send error!");
        return LCCTRL_ERROR_INSIDE;
    }
    log_i(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send success!");
    return LCCTRL_OK;
}
int lcctrl_bluetoothkey_ack_foton(tsp_ctrl_msg *cmd)
{
	TCOM_MSG_HEADER msg;
    msg.sender   = MPU_MID_LCCTRL;//控制消息的ack给 FOTON 模块
    msg.receiver = MPU_MID_FOTON;
    msg.msgid    = FT_MSG_LCCTRL_BLUETOOTH_KEY_RESULT;
    msg.msglen   = sizeof(tsp_ctrl_msg);
    if (tcom_send_msg(&msg, cmd))
    {
    	log_e(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send error!");
        return LCCTRL_ERROR_INSIDE;
    }
    log_i(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send success!");
    return LCCTRL_OK;
}
//远控打冷控制消息的ack给 FOTON 模块，通过tcom_send_msg接口
int lcctrl_cold_ack_foton(tsp_ctrl_msg *cmd)
{
	TCOM_MSG_HEADER msg;

    msg.sender   = MPU_MID_LCCTRL;//电池加热控制消息的ack给 FOTON 模块
    msg.receiver = MPU_MID_FOTON;
    msg.msgid    = FT_MSG_LCCTRL_COLD_RESULT;
    msg.msglen   = sizeof(tsp_ctrl_msg);

    if (tcom_send_msg(&msg, cmd))
    {
    	log_e(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send error!");
        return LCCTRL_ERROR_INSIDE;
    }
    log_i(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send success!");
    return LCCTRL_OK;
}
int lc_send_foton_id_85A3(unsigned char *data,int len)
{
	TCOM_MSG_HEADER msg;
    unsigned char tmp[(ECU_MAX+1)*8] = {0};

    if( len <= sizeof(tmp) )
    {
        memcpy(tmp,data,len);
    }
    else
    {
        log_e(LOG_LCCTRL, "len:%d tmp_len:%d Unreasonable length",len,sizeof(tmp));
        return 0;
    }

    msg.sender   = MPU_MID_LCCTRL;
    msg.receiver = MPU_MID_FOTON;
    msg.msgid    = FT_MSG_LCCTRL_SEND_ID_TSP;
    msg.msglen   = len;
    return tcom_send_msg(&msg, tmp);
}

int lcctrl_ask_tsp_result(int *type, unsigned int *result, int* current_typ)
{
    tsp_ctrl_msg ack_msg;
    if(*current_typ == CTRL_NULL)
    {
        return 1;
    }
    ack_msg.result.plat_auth_st  = FT_CTRL_AUTH_KEY_COORRECT;
    ack_msg.result.ctrl_cmd_result = *result;

    ack_msg.ctrlid = lcctrl_get_cmd_type()[*type].head_code;// ctrl_cmd_type[*type].head_code;

    log_e(LOG_LCCTRL, "remote result event id = %04x, plat_auth_st:%x, ctrl_cmd_result:%x", ack_msg.ctrlid, ack_msg.result.plat_auth_st ,ack_msg.result.ctrl_cmd_result);
#if 0
    log_e(LOG_LCCTRL, "flowid 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x",\
        ack_msg.flowid[0] , ack_msg.flowid[1] , ack_msg.flowid[2] , ack_msg.flowid[3] , ack_msg.flowid[4] , ack_msg.flowid[5],ack_msg.flowid[6],ack_msg.flowid[7]);
#endif
    return lcctrl_ack_foton(&ack_msg);
}

//打冷响应0x86A1 发送控制消息的ack给 FOTON 模块
int lcctrl_ask_cold_tsp_result(int *type, unsigned char result, unsigned char errorcode, int* current_typ, tsp_ctrl_msg* ctrl_ptr)
{
    tsp_ctrl_msg ack_msg;
    if(*current_typ == CTRL_NULL)
    {
        return 1;
    }
    ack_msg.result.plat_auth_st  = errorcode;
    ack_msg.result.ctrl_cmd_result = result;

    ack_msg.ctrlid = lcctrl_get_cmd_type()[*type].head_code;// ctrl_cmd_type[*type].head_code;
    memcpy(ack_msg.flowid, ctrl_ptr->flowid, 6);
    log_i(LOG_LCCTRL, "flowid 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x", ack_msg.flowid[0] , ack_msg.flowid[1] , ack_msg.flowid[2] , ack_msg.flowid[3] , ack_msg.flowid[4] , ack_msg.flowid[5]);
    log_i(LOG_LCCTRL, "remote result 0x86A1 event id = %04x, ctrl_cmd_result:%02x, plat_auth_st:%02x", ack_msg.ctrlid,ack_msg.result.ctrl_cmd_result, ack_msg.result.plat_auth_st);

    return lcctrl_cold_ack_foton(&ack_msg);
}

/**
 * External interface, which is called by other threads to control whether dormancy is allowed
 * @param[in]    allow ----   Whether dormancy is allowed, 0:not 1:allowed
 * @return       0: Setting success 	Others: Setting failure
 * @ref
 * @see
 * @note         Reentrant, which can be called in multiple threads at the same time
 *
*/
int lcctrl_set_sleep_allow_outside(int allow)
{
    pthread_mutex_lock(&lcctrl_sleep_flag_mutex);

    if (allow)
    {
        lcctrl_sleep_flag &= ~ 0x80000000;
    }
    else
    {
        lcctrl_sleep_flag |= 0x80000000;
    }

    pthread_mutex_unlock(&lcctrl_sleep_flag_mutex);
    return 0;
}

/**
 * Internal interface, which controls whether dormancy is allowed by state machine 
 * executing function calls for specific control commands
 * @param[in]    sm_index----State Machine Index
 * @param[in]    allow-------Whether dormancy is allowed  0:not��1:allowed
 * @return       0: Setting success��Others: Setting failure
 * @ref
 * @see
 * @note         Calls in the state machine do not involve reentry
 *
*/
int lcctrl_set_sleep_allow_inter(int sm_index, int allow)
{
    pthread_mutex_lock(&lcctrl_sleep_flag_mutex);

    if (allow)
    {
        lcctrl_sleep_flag &= ~(0x1 << sm_index);
    }
    else
    {
        lcctrl_sleep_flag |= (0x1 << sm_index);
    }

    pthread_mutex_unlock(&lcctrl_sleep_flag_mutex);
    return 0;
}

static int lcctrl_allow_sleep_handler(PM_EVT_ID id)
{
    int tmp;
    pthread_mutex_lock(&lcctrl_sleep_flag_mutex);
    tmp = lcctrl_sleep_flag;
    pthread_mutex_unlock(&lcctrl_sleep_flag_mutex);

    return tmp ? 0 : 1; 
}

int control_scom_msg_proc(unsigned char *msg, unsigned int len)
{
    SCOM_TL_MSG_HDR *tl_hdr = (SCOM_TL_MSG_HDR *)msg;

    if (len < sizeof(SCOM_TL_MSG_HDR))
    {
        log_e(LOG_LCCTRL, "invalid message,len:%u", len);
        return -1;
    }

    if (((tl_hdr->msg_type & 0xf0) >> 4) != SCOM_TL_CHN_CUSTOM)
    {
        log_e(LOG_LCCTRL, "invalid message,msgtype:%u, fct:%u", tl_hdr->msg_type, SCOM_TL_CHN_CUSTOM);
        return -1;
    }

    switch (tl_hdr->msg_type)
    {
        case SCOM_TL_CMD_CUSTOM_CAN_SEND:			
            scom_forward_msg(MPU_MID_LCCTRL, LCCTRL_MSG_ASK_MCU, msg + sizeof(SCOM_TL_MSG_HDR), len - sizeof(SCOM_TL_MSG_HDR));
            break;
        case SCOM_TL_CMD_LCCTRLNEW_CAN_SEND://新增远控类型，电池加热	
            //调用scom_forward_msg函数转发scom消息给LCCTRL模块		
            scom_forward_msg(MPU_MID_LCCTRL, LCCTRL_MSG_ACK_MCUNEW, msg + sizeof(SCOM_TL_MSG_HDR), len - sizeof(SCOM_TL_MSG_HDR));
            break;
        case SCOM_TL_CMD_WAKETIMER_RESET_CAN_SEND://短信唤醒周期时长重置
            scom_forward_msg(MPU_MID_FOTON, AT_MSG_WAKETIMER_RESET, msg + sizeof(SCOM_TL_MSG_HDR), len - sizeof(SCOM_TL_MSG_HDR));
            break;
        default:
            log_e(LOG_LCCTRL, "invalid message,msgtype:%u", tl_hdr->msg_type);
            break;
    }

    return 0;
}

static bool array_zero(unsigned char *array, unsigned int array_size)
{
    if(array)
    {
        unsigned int i;
        for(i = 0; i < array_size; i++)
        {
            if(array[i] != 0)
                return false;
        }
    }
    return true;
}

static int lcctrl_init_sync_mpu_to_mcu_key(void)
{
	char vin[18];
	unsigned char key_id[22];
	unsigned int length = 18;
	TCOM_MSG_HEADER msg;

	length = 18;
	cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, vin, &length);

	length = 22;
	cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, key_id, &length);

	if(((array_zero((unsigned char*)vin, 18) == false  && memcmp(vin, VIN_DEFAUTL, 18)) && array_zero(key_id, 22))
		||((array_zero((unsigned char*)vin, 18) == true  || memcmp(vin, VIN_DEFAUTL, 18) == 0) && array_zero(key_id, 22) == false))
	{			
		msg.msgid	 = LCCTRL_MSG_VIN_CHANGE;
		msg.sender	 = MPU_MID_LCCTRL;
		msg.receiver = MPU_MID_LCCTRL;
		msg.msglen	 = length;

		log_e(LOG_LCCTRL, "vin already not factory; but key_id is zero; restart key contact with bcm");
			
		return tcom_send_msg(&msg, key_id);
	}
	
	return 0;
}

int lcctrl_key_id_by_vin()
{
    char vin[18];
    unsigned char id_key[22], old_id_key[22];
    unsigned char tsp_id[6] , old_tsp_id[6];
    unsigned int length = 18, *ptr_random;
    MD5_CTX mdContext;

    memset(vin, 0, sizeof(vin));
    memset(id_key, 0, sizeof(id_key));
    memset(old_id_key, 0, sizeof(old_id_key));
    memset(tsp_id, 0, sizeof(tsp_id));
    memset(old_tsp_id, 0, sizeof(old_tsp_id));

    cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, vin, &length);

    if( strlen(vin) == 0 || memcmp(vin , VIN_DEFAUTL, 18) == 0)
    {

        cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, 22);
        cfg_set_para(CFG_ITEM_TSP_CONTACT_ID, tsp_id, 6);

        strcpy(lcctrl_vin , vin );

        log_e(LOG_LCCTRL, "tsp vin is setted default or factory setted; reset tbox <-> bcm id and keys!");

        return 1;
    }

    log_o(LOG_LCCTRL,"lcctrl : %s   vin : %s",lcctrl_vin , vin);
    if(memcmp(vin , lcctrl_vin , 18) == 0)
    {
        log_e(LOG_LCCTRL,"The VIN set is the same as before, no change will be made");
        return -1;
    }
    else
    {
        log_e(LOG_LCCTRL,"VIN exchange");
    }

    strcpy(lcctrl_vin , vin );

    MD5Init(&mdContext);
    MD5Update(&mdContext, (unsigned char *)vin, 17);
    MD5Final(&mdContext);

    memcpy( id_key , mdContext.digest , 6 );        //can id
    memcpy( tsp_id , mdContext.digest + 10 , 6 );   //tsp id

    ptr_random = (unsigned int*)&id_key[0];
    log_i(LOG_LCCTRL, "srand para = %08x", *ptr_random);

    //srand(*ptr_random);
    // ??????????
    srand(time(NULL));

    ptr_random = (unsigned int*)&id_key[6];
    *ptr_random = rand();
    log_i(LOG_LCCTRL, "srand para = %08x", *ptr_random);

    ptr_random = (unsigned int*)&id_key[10];
    *ptr_random = rand();
    log_i(LOG_LCCTRL, "srand para = %08x", *ptr_random);

    ptr_random = (unsigned int*)&id_key[14];
    *ptr_random = rand();
    log_i(LOG_LCCTRL, "srand para = %08x", *ptr_random);

    ptr_random = (unsigned int*)&id_key[18];
    *ptr_random = rand();
    log_i(LOG_LCCTRL, "srand para = %08x", *ptr_random);

    length = 22;
    cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, old_id_key, &length);

    if(memcmp(old_id_key, id_key, 22))
    {
        cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, 22);
        log_e(LOG_LCCTRL, "id key changed because of tsp vin!");
    }

    length = 6;
    cfg_get_para(CFG_ITEM_TSP_CONTACT_ID, old_id_key, &length);

    if(memcmp(old_tsp_id, tsp_id, 6))
    {
        cfg_set_para(CFG_ITEM_TSP_CONTACT_ID, tsp_id, 6);
        log_e(LOG_LCCTRL, "tsp id changed because of tsp vin!");
    }

    return 0;

}

int lcctrl_mcu_send(unsigned char msg_id)
{
	unsigned int len = 22;
	unsigned char msg[23];

	msg[0] = msg_id;	
	cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, &msg[1], &len);

	log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrl send<<<<<<<<<<<<<", msg, 23);
	scom_tl_send_frame(SCOM_TL_CMD_CUSTOM_CAN_SEND, 0, 0, msg, 23);
	
	return 1;
}

int get_id_key_contact_bcm(unsigned char *msg)
{
	unsigned int length = 22;
	return cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, msg, &length);
}

int save_id_key_contact_bcm(unsigned char *oldmsg, unsigned char *newmsg)
{
	if(memcmp(oldmsg, newmsg, 22))
	{
		log_o(LOG_LCCTRL, "id key changed of vin");
		return cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, newmsg, 22);
	}
	return 0;
}

int scom_tl_mcu_resp_ctrl(unsigned char* body, int len)
{
	unsigned char cpydata[23];
	log_buf_dump(LOG_LCCTRL, ">>>>>>>>>>>>>lcctrl recv>>>>>>>>>>>>>", body, len);
	
	switch(body[0])	
 	{		
 		case LCCTRL_MCU_ID_INDEX:
            //fix �Ƚ���Ч��
			get_id_key_contact_bcm((unsigned char*)&cpydata[1]);
			if(len == 23)
			{
				save_id_key_contact_bcm(&cpydata[1], &body[1]);
				return LCCTRL_VIN_CHANGE_RSP;
			}
			return LCCTRL_MCU_RSP_ERROR;
			
		case LCCTRL_MCU_NM_INDEX:
			return LCCTRL_SIG_TIMEOUT;
			
		case LCCTRL_MCU_ON_STATUS_INDEX:
			return LCCTRL_SIG_TIMEOUT;

		case LCCTRL_MCU_RANDOM_INDEX://�����
			return LCCTRL_SIG_RANDOM;
			
		default:
			return LCCTRL_SIG_TIMEOUT;
 	}	
}

static int scom_tl_mcu_resp_ctrlnew(unsigned char* body, int len)
{
    tsp_ctrl_msg ack_msg;
    memset(&ack_msg, 0x00, sizeof(ack_msg));

	log_buf_dump(LOG_LCCTRL, ">>>>>>>>>>>>>lcctrl recv>>>>>>>>>>>>>", body, len);
    //根据mcu响应result:6流水号 + 1状态码 +1指令执行状态 + 2执行错误码 + 1剩余天数 + 1预约重复设置标志
    if (body[12] == FT_CTRL_OPEN_BATTERY_HEART)
    {
	    memcpy(ack_msg.flowid, body, 6);
	    ack_msg.result.ctrl_cmd_result = body[7]; //指令执行状态
	    ack_msg.result.plat_auth_st  = body[9];   //mcu返回错误码是2位
	    ack_msg.result.ctrl_wakedays = body[10];
	    ack_msg.result.ctrl_clcye = (body[11] == 0x02) ? 1 : 0;
        ack_msg.ctrlid = body[12];

	    log_o(LOG_LCCTRL ,"Recv control flowid : 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x", ack_msg.flowid[0],ack_msg.flowid[1],ack_msg.flowid[2],ack_msg.flowid[3],ack_msg.flowid[4],ack_msg.flowid[5]);
        log_o(LOG_LCCTRL, "Recv result mcustatus:%x,ctrl_cmd_result:%02x, plat_auth_st:%04x,ctrl_wakedays:%x,ctrl_clcye:%x",body[6], body[7],body[9],body[10],ack_msg.result.ctrl_clcye);
	    lcctrl_battheat_ack_foton(&ack_msg);
    }
    else{
        memcpy(ack_msg.flowid, body, 6);
        ack_msg.result.ctrl_cmd_result = body[7]; //指令执行状态
        ack_msg.result.plat_auth_st  = body[9];   //mcu返回错误码是2位
        ack_msg.ctrlid = body[12];
        log_o(LOG_LCCTRL ,"Recv control flowid : 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x", ack_msg.flowid[0],ack_msg.flowid[1],ack_msg.flowid[2],ack_msg.flowid[3],ack_msg.flowid[4],ack_msg.flowid[5]);
        log_o(LOG_LCCTRL, "Recv result mcustatus:%x,ctrl_cmd_result:0x%02x, plat_auth_st:0x%04x, ctrl_msgtype:0x%x",body[6], body[7], body[9], body[12]);
        if(body[12] == FT_CTRL_OPEN_TIMING_HEART)
        {
            lcctrl_timing_preheat_ack_foton(&ack_msg);
        }
        else if(body[12] == FT_CTRL_BLUETOOTH_KEY_WAKE)
        {
            lcctrl_bluetoothkey_ack_foton(&ack_msg);
        }
        else{
            lcctrl_charge_keepwarm_ack_foton(&ack_msg);
        }
    }

    return 0;
}

static int lcctrlnew_cmd_msg(tsp_ctrl_msg *ctrl_msg)
{
	unsigned char msg[23] = {0};
    int ret = 0;

    //约加热和取消预约加热 格式：1预加热类型  + 1预约重复标识 + 2预约时间 + 6流水号 
	msg[0] = ctrl_msg->ctrlid ;
    if (ctrl_msg->ctrlid == FT_CTRL_OPEN_BATTERY_HEART)	
    {
        msg[1] = ctrl_msg->other_para.orderRes; 
        memcpy(msg+2, ctrl_msg->other_para.ordertime, 2);
        memcpy(msg+4, ctrl_msg->flowid, 6);
    }
    else{
        memcpy(msg+4, ctrl_msg->flowid, 6);
    }

	log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrlnew send<<<<<<<<<<<<<", msg, 23);
    ret = scom_tl_send_msg(SCOM_TL_CMD_LCCTRLNEW_CAN_SEND, msg, 23);
    log_i(LOG_LCCTRL, "scom_tl_send_frame trans to mcu error:%d",ret);

	return 0;
}


static void *lcctrl_main(void)
{
    int tcomfd;
	
    log_o(LOG_LCCTRL, "LCCTRL thread running");

    prctl(PR_SET_NAME, "LCCTRL");

//	ctrl_bcm_on_boradcast(BCM_RSQ_INVALID);	/*cancel: protect for mpu reset under remote process; already code in mcu*/

    if ((tcomfd = tcom_get_read_fd(MPU_MID_LCCTRL)) < 0)
    {
        log_e(LOG_LCCTRL, "get module pipe failed, thread exit");
        return NULL;
    }

    lcctrl_init_sync_mpu_to_mcu_key();
    lcctrl_cfg_param_cold_init();

    while (1)
    {
        TCOM_MSG_HEADER msg;
        int sig = LCCTRL_SIG_TIMEOUT, ctrl_type = CTRL_NULL, res;
        lcctrl_msg_t ctrl_msg;

        res = protocol_wait_msg(MPU_MID_LCCTRL, tcomfd, &msg, &ctrl_msg, LCCTRL_MSG_TIMOUT);

        if (res < 0)
        {
            log_e(LOG_LCCTRL, "thread exit unexpectedly, error:%s", strerror(errno));
            break;
        }

        switch (msg.msgid)
        {
            case PM_MSG_EMERGENCY:
                sig = LCCTRL_SIG_EMERGENCY;
                pthread_mutex_lock(&lcctrl_sleep_flag_mutex);
                ctrl_msg.allow_sleep = lcctrl_sleep_flag;
                pthread_mutex_unlock(&lcctrl_sleep_flag_mutex);
                break;

            case PM_MSG_RUNNING:
                sig = LCCTRL_SIG_RUNNING;
                pthread_mutex_lock(&lcctrl_sleep_flag_mutex);
                ctrl_msg.allow_sleep = lcctrl_sleep_flag;
                pthread_mutex_unlock(&lcctrl_sleep_flag_mutex);
                break;

            case PM_MSG_SLEEP:
                sig = LCCTRL_SIG_SLEEP;
                pthread_mutex_lock(&lcctrl_sleep_flag_mutex);
                ctrl_msg.allow_sleep = lcctrl_sleep_flag;
                pthread_mutex_unlock(&lcctrl_sleep_flag_mutex);
                break;

            case PM_MSG_OFF:
                sig = LCCTRL_SIG_OFF;
                pthread_mutex_lock(&lcctrl_sleep_flag_mutex);
                ctrl_msg.allow_sleep = lcctrl_sleep_flag;
                pthread_mutex_unlock(&lcctrl_sleep_flag_mutex);
                break;

            case MPU_MID_MID_PWDG:
                pwdg_feed(MPU_MID_LCCTRL);
                break;

            case LCCTRL_MSG_VIN_CHANGE:
                #if 0
                log_e(LOG_LCCTRL,"LCCTRL_MSG_VIN_CHANGE");
                lcctrl_key_id_by_vin();
                sig = LCCTRL_VIN_CHANGE;
                #endif
                lcctrl_vin_change_req_start();
                break;

            //cmd recv
            case LCCTRL_MSG_CTRLCMD:
                sig = LCCTRL_SIG_CTRCMD;
                break;
            case LCCTRL_MSG_CTRLCMDNEW:
                //接收远控指令并通过接口函数scom_tl_send_frame发送到mcu
                lcctrlnew_cmd_msg((tsp_ctrl_msg*)&ctrl_msg.ctrl_cmd);
                break;

            case LCCTRL_MSG_REMOTE_DIAGNOSIS_NEED:
                sig = LCCTRL_SIG_REMOTE_DIAGNOSIS_NEED;
            break;

            #if 0
            case LCCTRL_MSG_TIMER:
            sig = LCCTRL_CTRL_PROCESS_TIMOUT;
            break;
            #endif

            case LCCTRL_MSG_ASK_MCU://message ask //mcu���͵�MPU����Ϣ
                sig = scom_tl_mcu_resp_ctrl((unsigned char*)&ctrl_msg, msg.msglen);
                break;
            case LCCTRL_MSG_ACK_MCUNEW://message ask //mcu->mpu 根据接收到的mcu消息类型来进行相应的处理，并返回相应的响应类型
                scom_tl_mcu_resp_ctrlnew((unsigned char*)&ctrl_msg, msg.msglen);              
                break;

            default:
                break;
        }

        lcctrl_sm_ex(&sig, &ctrl_msg, &ctrl_type);
        //lcctrl_wake_handle();
        lcctrl_vin_change_req();
    }

    return NULL;
}

void ft_shell_lcctrl_info_show(int argc,char** argv)
{
    unsigned char id_key[22],tspid[6];
    
    unsigned int length = 0;

    length = 22;
    cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, &length);

    length = 6;
    cfg_get_para(CFG_ITEM_TSP_CONTACT_ID, tspid, &length);   

    shellprintf("lcctrl info\r\n");
    log_buf_dump(LOG_LCCTRL,"id key", id_key, sizeof(id_key));
    log_buf_dump(LOG_LCCTRL,"tsp", tspid, sizeof(tspid));

}

void ft_shell_lcctrl_info_clean(int argc,char** argv)
{
    unsigned char id_key[22] = {0};
    unsigned char tspid[6] = {0};
    
    unsigned int length = 0;

    length = 22;
    cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, length);

    length = 6;
    cfg_set_para(CFG_ITEM_TSP_CONTACT_ID, tspid, length); 

    shellprintf("lcctrl info\r\n");
    log_buf_dump(LOG_LCCTRL,"id key", id_key, sizeof(id_key));
    log_buf_dump(LOG_LCCTRL,"tsp", tspid, sizeof(tspid));
}

int lcctrl_init(INIT_PHASE phase)
{
    int ret = 0;
    uint32_t cfglen;
    
    ret |= lcctrl_can_init (phase);
    ret |= lcctrl_sm_init (phase);
    ret |= lcctrl_shell_init (phase);

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            lcctrl_sleep_flag = 0;
            pthread_mutex_init(&lcctrl_sleep_flag_mutex, NULL);
            memset(lcctrl_vin, 0, sizeof(lcctrl_vin));
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            ret = scom_tl_reg_proc_fun(SCOM_TL_CHN_CUSTOM, control_scom_msg_proc);
            ret |= pm_reg_handler(MPU_MID_LCCTRL, lcctrl_allow_sleep_handler);

#ifdef FOTON_AUTO_REG
            ret = cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, (unsigned char *)lcctrl_vin, &cfglen);
#else
            ret = cfg_get_para(CFG_ITEM_FOTON_VIN, (unsigned char *)lcctrl_vin, &cfglen);
#endif
            ret |= shell_cmd_register("testlc",  lcctrl_vin_change_req_start, "trigger generate key");
            ret |= shell_cmd_register("showlc",  ft_shell_lcctrl_info_show, "show lcctrl info");
            ret |= shell_cmd_register("cleanlc", ft_shell_lcctrl_info_clean, "clean lcctrl info");
            break;
    }

    return ret;
}

int lcctrl_run(void)
{
    int ret = 0;
    pthread_t tid;
    pthread_attr_t ta;

    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    ret = pthread_create(&tid, &ta, (void *)lcctrl_main, NULL);

    if (ret != 0)
    {
        log_e(LOG_LCCTRL, "pthread_create failed, error: %s", strerror(errno));
        return ret;
    }

    return 0;
}
