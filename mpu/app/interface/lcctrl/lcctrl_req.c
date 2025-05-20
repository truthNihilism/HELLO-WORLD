#include "lcctrl_req.h"
#include <tbox_limit.h>
#include "udef_cfg_api.h"
#include "tcom_api.h"
#include "../foton/foton.h"

static lcctrl_req_inf_t lcctrl_req_inf;
static lcctrl_res_inf_t lcctrl_res_data[ECU_MAX];
unsigned char req_start_flag = 0;

static int lcctrl_req_inf_get_num(void);
int lcctrl_veh_idkey_send_req_foton();

static int lcctrl_send_req( ctrl_can_typ type , unsigned int canid , unsigned int candata , unsigned char data_len)
{
	ctrl_can_msg_info_t caninfo = {0};

	caninfo.typ = type;
	caninfo.id = canid;
	caninfo.period = 100;
	caninfo.port = 1;
	caninfo.times_event = 1;
	caninfo.len = data_len;

	memset((unsigned char*)caninfo.data, 0, sizeof(caninfo.data));
    caninfo.data[0] = candata >> 16;
    caninfo.data[1] = candata >> 8;
    caninfo.data[2] = candata ;
    
	log_buf_dump(LOG_LCCTRL, "<<<<<<<<<<<<<lcctrl send<<<<<<<<<<<<<", (unsigned char*)&caninfo, sizeof(caninfo));

	if (lcctrl_send_brd_info_to_mcu(&caninfo))
    {
        log_e(LOG_LCCTRL, "Fail to send msg to MCU");
		return 1;
    }
	return 0;

}

static void lcctrl_req_id_exec(void)
{
    int i = 0;
    unsigned int canid = 0, candata = 0;

    if(lcctrl_vehicle_check())
    {
        canid = LCCTRL_REQ_CANID;
        candata = LCCTRL_REQ_ID;
    }
    else
    {
        canid = LCCTRL_REQ_CANID_STD;
        candata = LCCTRL_REQ_ID_STD;        
    }

    log_o(LOG_LCCTRL,"canid :%X   candata:%X", canid, candata);

    if(lcctrl_req_inf.reqtm == 0)
    {
        //send req
        lcctrl_send_req( LCCTRL_CAN_TYP_EVENT, canid, candata , 3);
        lcctrl_req_inf.reqtm = tm_get_time();
        memset(lcctrl_res_data, 0, ECU_MAX*sizeof(lcctrl_res_inf_t));
    }
    else if(lcctrl_req_inf.reqtm)
    {
        //wait 1s to req key
        if(tm_get_time() - lcctrl_req_inf.reqtm > 1000)
        {
            for(i = 0; i<ECU_MAX; i++)
            {
                if(lcctrl_res_data[i].ack == 1)
                {
                    if((memcmp(lcctrl_res_data[i].buf, LCCTRL_NULL_ID, lcctrl_res_data[i].buflen)))
                    {
                        lcctrl_req_inf.data[i].ack_id = 1;
                        memcpy(lcctrl_req_inf.data[i].local_id, lcctrl_res_data[i].buf, lcctrl_res_data[i].buflen);
                        log_o(LOG_LCCTRL,"i = %d", i);
                        log_buf_dump(LOG_LCCTRL,  "save local_id", lcctrl_req_inf.data[i].local_id,lcctrl_res_data[i].buflen);
                    }
                }
            }
            lcctrl_req_inf.reqtm = 0;
            lcctrl_req_inf.req_stat = LCCTRL_KEY_REQ_ING;
            log_i(LOG_LCCTRL,"start to req key");
        }
    }
}

static void lcctrl_req_key_exec(void)
{
    int i = 0;
    unsigned int canid = 0, candata = 0;

    if(lcctrl_vehicle_check())
    {
        canid = LCCTRL_REQ_CANID;
        candata = LCCTRL_REQ_KEY;
    }
    else
    {
        canid = LCCTRL_REQ_CANID_STD;
        candata = LCCTRL_REQ_KEY_STD;        
    }

    log_o(LOG_LCCTRL,"canid :%X   candata:%X", canid, candata);

    if(lcctrl_req_inf.reqtm == 0)
    {
        //send req
        lcctrl_send_req( LCCTRL_CAN_TYP_EVENT, canid, candata, 3 );
        lcctrl_req_inf.reqtm = tm_get_time();
        memset(lcctrl_res_data, 0, ECU_MAX*sizeof(lcctrl_res_inf_t));
    }
    else if(lcctrl_req_inf.reqtm)
    {
        //wait timeout
        if(tm_get_time() - lcctrl_req_inf.reqtm > 1000)
        {
            for(i = 0; i<ECU_MAX; i++)
            {
                if(lcctrl_res_data[i].ack == 1)
                {
                    if((memcmp(lcctrl_res_data[i].buf, LCCTRL_NULL_KEY, lcctrl_res_data[i].buflen)))
                    {
                        lcctrl_req_inf.data[i].ack_key = 1;
                        memcpy(lcctrl_req_inf.data[i].secret_key, lcctrl_res_data[i].buf, lcctrl_res_data[i].buflen);
                        log_o(LOG_LCCTRL,"i = %d", i);
                        log_buf_dump(LOG_LCCTRL,  "res secret key", lcctrl_req_inf.data[i].secret_key,16);
                        //log_buf_dump(LOG_LCCTRL,  "res secret key", lcctrl_req_inf.data[i].secret_key,lcctrl_res_data[i].buflen);
                    }
                }
            }
            lcctrl_req_inf.reqtm = 0;
            lcctrl_req_inf.req_stat = LCCTRL_REQ_FINISH;
            log_i(LOG_LCCTRL,"start to report");
        }
    }
}

static int lcctrl_req_inf_check_differ(unsigned char *id, unsigned char *key)
{
    //int result = 0;
    int i = 0, j =0;
    unsigned int length = 0;

    for(i = 0; i < ECU_MAX; i++)
    {
        if((lcctrl_req_inf.data[i].ack_id == 1) && (lcctrl_req_inf.data[i].ack_key == 1))
        {
            //memcpy(key, lcctrl_req_inf.data[i].secret_key, 16);
            length = 6;
            if(memcmp(id, lcctrl_req_inf.data[i].local_id,length)!=0)
            {
                log_e(LOG_LCCTRL,"i = %d", i);
                log_buf_dump(LOG_LCCTRL," tbox id",id, length);
                log_buf_dump(LOG_LCCTRL,"local id",lcctrl_req_inf.data[i].local_id, length);
                return 1;   //different
            }
            else
            {
                log_o(LOG_LCCTRL,"i = %d", i);
                log_buf_dump(LOG_LCCTRL," tbox id",id, length);
                log_buf_dump(LOG_LCCTRL,"local id",lcctrl_req_inf.data[i].local_id, length);
            }
        }
        else
        {
            log_o(LOG_LCCTRL,"data[%d] ackid = %d, ackkey = %d", i, lcctrl_req_inf.data[i].ack_id, lcctrl_req_inf.data[i].ack_key);
        }
    }

    //log_e(LOG_LCCTRL,"lcctrl data[%d]");

    for(i = 0; i<ECU_MAX; i++)
    {
        log_o(LOG_LCCTRL,"data[%d] ackid = %d, ackkey = %d", i, lcctrl_req_inf.data[i].ack_id, lcctrl_req_inf.data[i].ack_key);
        if((lcctrl_req_inf.data[i].ack_id == 1) && (lcctrl_req_inf.data[i].ack_key == 1))
        {
            memcpy(key, lcctrl_req_inf.data[i].secret_key, 16);
            log_buf_dump(LOG_LCCTRL," secret_key ",lcctrl_req_inf.data[i].secret_key, length);
            break;
        }
    }
    for(j = i + 1; j < ECU_MAX; j++)
    {
        length = 16;
        log_o(LOG_LCCTRL,"data[%d] ackid = %d, ackkey = %d", j, lcctrl_req_inf.data[j].ack_id, lcctrl_req_inf.data[j].ack_key);
        if((lcctrl_req_inf.data[j].ack_id == 1) && (lcctrl_req_inf.data[j].ack_key == 1))
        {
            if (memcmp(lcctrl_req_inf.data[i].secret_key, lcctrl_req_inf.data[j].secret_key, length)) //不相等
            {
                log_e(LOG_LCCTRL,"i = %d,j = %d", i, j);
                log_buf_dump(LOG_LCCTRL," key[i]", lcctrl_req_inf.data[i].secret_key, length);
                log_buf_dump(LOG_LCCTRL,"local id",lcctrl_req_inf.data[j].secret_key, length);
                return 1;
            }
            else //相等
            {
                log_o(LOG_LCCTRL,"i = %d,j = %d", i, j);
                log_buf_dump(LOG_LCCTRL," key[i]", lcctrl_req_inf.data[i].secret_key, length);
                log_buf_dump(LOG_LCCTRL,"local id",lcctrl_req_inf.data[j].secret_key, length);
            }
        }
    }

    return 0;
}

int get_id_group(unsigned char *tmp)
{
    int pos = 0 ,  i = 0;
    unsigned char id_key[22] = {0};;
    unsigned char data[(ECU_MAX+1)*8] = {0};
    unsigned int length = 0;

    data[pos++] = lcctrl_req_inf_get_num() + 1;

    //0:tbox
    length = sizeof(id_key);
    cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, &length);
    data[pos++] = 0;
    length = 6;
    memcpy(data + pos, id_key, length);
    pos += length;
    for(i = 0; i < ECU_MAX; i++)
    {
        if((lcctrl_req_inf.data[i].ack_id) && (lcctrl_req_inf.data[i].ack_key))
        {
            data[pos++] = i+1;
            length = 6;
            memcpy(data+pos, lcctrl_req_inf.data[i].local_id, length);
            pos += length;
        }
    }

    memcpy(tmp,data,pos);
    log_o(LOG_LCCTRL,"pos = %d", pos);
    log_buf_dump(LOG_LCCTRL,"85a3 data", tmp, pos);
    return pos;
}

static int lcctrl_req_inf_get_num(void)
{
    int cnt = 0;
    int i = 0;

    for(i = 0; i < ECU_MAX; i++)
    {
        if((lcctrl_req_inf.data[i].ack_id == 1) && (lcctrl_req_inf.data[i].ack_key == 1))
            cnt++;
    }
    return cnt;
}

static void lcctrl_vin_change_req_finish(void)
{
    char vin[18];
    unsigned char id_key[22];
    unsigned char id[6], key[16];
    static uint32_t base = 0;
    unsigned int length = 18, *ptr_random;
    MD5_CTX mdContext;
    static unsigned char local_key[16] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};

    cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, (unsigned char *)vin, &length);
    
    if(strlen(vin) == 0 || memcmp(vin , VIN_DEFAUTL, 18) == 0)
    {
        memset(id_key, 0, sizeof(id_key));
        cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, 22);
        log_e(LOG_LCCTRL, "tsp vin is setted default or factory setted; reset tbox<->bcm id and keys!");
        //send new id_key to mcu
        lcctrl_mcu_send(LCCTRL_MCU_ID_INDEX);
        return ;
    }

    MD5Init(&mdContext);
    MD5Update(&mdContext, (unsigned char *)vin, 17);
    MD5Final(&mdContext);

    memcpy((unsigned char*)id, mdContext.digest, 6);  //local id
    length = 22;
    cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, &length);
    memcpy(id_key, id, sizeof(id));
    unsigned char ID_Group[(ECU_MAX+1)*8] = {0};
    int len_85a3 = 0;

    if(lcctrl_req_inf_get_num())
    {
        if(lcctrl_req_inf_check_differ(id, key))//TBOX和BCM的本地ID不同
        {
            length = 22;
            cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, length);
            log_buf_dump(LOG_LCCTRL,"0109:new id key", id_key, sizeof(id_key));

            len_85a3 = get_id_group(ID_Group);
            lc_send_foton_id_85A3(ID_Group,len_85a3);
        }
        else //TBOX和BCM的本地ID相同
        {
            length = sizeof(key);
            //decrypt 
            AESdecrypt(key, 16, local_key);
            memcpy(id_key + sizeof(id), key, length);
            length = 22;
            cfg_set_para(CFG_ITEM_TSP_CONTACT_ID, &mdContext.digest[10], 6);   //云端ID
            cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, length);
            log_buf_dump(LOG_LCCTRL,"0108:new id key", id_key, sizeof(id_key));
            lcctrl_veh_idkey_send_req_foton();//85A2
        }
    }
    else 
    {
        ptr_random = (unsigned int*)&id[0];
        log_i(LOG_LCCTRL, "srand para = %08x", *ptr_random);

        srand(*ptr_random + base++);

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
        cfg_set_para(CFG_ITEM_TSP_CONTACT_ID, &mdContext.digest[10], 6);   //tsp vehicle ID
        cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key, length);
        log_e(LOG_LCCTRL, "id key changed because of tsp vin!");

        lcctrl_veh_idkey_send_req_foton();
    }
    //send new id_key to mcu
    lcctrl_mcu_send(LCCTRL_MCU_ID_INDEX);

}



void lcctrl_vin_change_req(void)
{
    static long long req_start_time = 0;
    if(req_start_flag)
    {
        req_start_time = tm_get_time();
        req_start_flag = 0;
    }

    //wait tbox register,5s
    if(req_start_time && (tm_get_time() - req_start_time >= 5*1000))
    {
        lcctrl_req_inf.req_stat = LCCTRL_ID_REQ_ING;
        req_start_time = 0;
    }

    //log_e(LOG_LCCTRL,"req status :%d", lcctrl_req_inf.req_stat);
    if(lcctrl_req_inf.req_stat == LCCTRL_ID_REQ_ING)
    {
        //req local id
        lcctrl_req_id_exec();
    }
    if(lcctrl_req_inf.req_stat == LCCTRL_KEY_REQ_ING)
    {
        //req secret key
        lcctrl_req_key_exec();
    }
    if(lcctrl_req_inf.req_stat == LCCTRL_REQ_FINISH)
    {
        lcctrl_req_inf.req_stat = LCCTRL_REQ_IDLE;
        //report to tsp
        lcctrl_vin_change_req_finish();
    }
    return;
}

void lcctrl_vin_change_can_cb(CAN_MSG *msg)
{
    unsigned char order[ECU_MAX] = {0};
    static unsigned char last_order[ECU_MAX] = {0};
    int ecuid = 0; //0:DCM, 1:BCM
    unsigned int dcm_id_canid = 0, dcm_key_canid = 0, bcm_id_canid = 0, bcm_key_canid = 0, peps_id_canid = 0, peps_key_canid = 0;

    if(lcctrl_vehicle_check())
    {
        bcm_id_canid = BCM_RES_ID_CANID;
        bcm_key_canid = BCM_RES_KEY_CANID;
    }
    else
    {
        bcm_id_canid = BCM_RES_ID_CANID_STD;
        bcm_key_canid = BCM_RES_KEY_CANID_STD;        
    }
    dcm_id_canid = DCM_RES_ID_CANID;
    dcm_key_canid = DCM_RES_KEY_CANID;
    peps_id_canid = PEPS_RES_ID_CANID;
    peps_key_canid = PEPS_RES_KEY_CANID;

    if(msg->type == 'C')
    {
        if((lcctrl_req_inf.reqtm == 0) && (tm_get_time() - lcctrl_req_inf.reqtm > 2*1000))
        {
            return;
        }
        if(lcctrl_req_inf.req_stat == LCCTRL_ID_REQ_ING)
        {
            if((dcm_id_canid) && (msg->msgid == dcm_id_canid))
                ecuid = ECU_DCM;
            else if((bcm_id_canid) && (msg->msgid == bcm_id_canid))
                ecuid = ECU_BCM;
            else if((peps_id_canid) && (msg->msgid == peps_id_canid))
                ecuid = ECU_PEPS;
            else
                return;

            lcctrl_res_data[ecuid].buflen = 6;
            lcctrl_res_data[ecuid].ack = 1;
            memcpy(lcctrl_res_data[ecuid].buf, msg->Data, lcctrl_res_data[ecuid].buflen);
            
        }
        else if(lcctrl_req_inf.req_stat == LCCTRL_KEY_REQ_ING)
        {
            if((dcm_key_canid) && (msg->msgid == dcm_key_canid))
                ecuid = ECU_DCM;
            else if((bcm_key_canid) && (msg->msgid == bcm_key_canid))
                ecuid = ECU_BCM;
            else if((peps_key_canid) && (msg->msgid == peps_key_canid))
                ecuid = ECU_PEPS;
            else
                return;
            
                //DCM
                order[ecuid] = msg->Data[0];

                if(order[ecuid] != last_order[ecuid] + 1)
                {
                    last_order[ecuid] = 0;
                    return;
                }

                last_order[ecuid] = order[ecuid];
                if((lcctrl_res_data[ecuid].buflen + msg->len - 1) > LCCTRL_KEY_SIZE_MAX)
                {
                    memcpy(lcctrl_res_data[ecuid].buf+lcctrl_res_data[ecuid].buflen, msg->Data + 1, (LCCTRL_KEY_SIZE_MAX - lcctrl_res_data[ecuid].buflen));
                    lcctrl_res_data[ecuid].buflen += (LCCTRL_KEY_SIZE_MAX - lcctrl_res_data[ecuid].buflen);             
                    lcctrl_res_data[ecuid].ack = 1;
                    last_order[ecuid] = 0;
                    return;
                }
                
                memcpy(lcctrl_res_data[ecuid].buf+lcctrl_res_data[ecuid].buflen,msg->Data + 1,msg->len - 1);
                lcctrl_res_data[ecuid].buflen += msg->len - 1;
        }

    }
}

void lcctrl_vin_change_req_start(void)
{
    memset(&lcctrl_req_inf, 0, sizeof(lcctrl_req_inf_t));
    req_start_flag = 1;
}

int lcctrl_veh_idkey_send_req_foton()
{
	TCOM_MSG_HEADER msg;

    msg.sender   = MPU_MID_LCCTRL;
    msg.receiver = MPU_MID_FOTON;
    msg.msgid    = FT_MSG_LCCTRL_SEND_TSP_ID;
    msg.msglen   = 0;

    if (tcom_send_msg(&msg, NULL))
    {
    	log_e(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send error!");
        return 0;
    }
    log_i(LOG_LCCTRL, "lcctrl -> tsp remote op cmd result send success!");
    return 0;
}

