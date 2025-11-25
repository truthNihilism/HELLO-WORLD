#include "lcctrl_req.h"
#include <tbox_limit.h>
#include "udef_cfg_api.h"
#include "tcom_api.h"
#include "../foton/foton.h"
#include "lcctrl_sm.h"
#include "aes.h"
#include "xpc.h"
#include "can.h"
#include "foton_data.h"

static lcctrl_req_inf_t lcctrl_req_inf;
static lcctrl_res_inf_t lcctrl_res_data[ECU_MAX];
unsigned char req_start_flag = 0;

int rmtctl_idkey_req_send_handle(uint8_t id)
{
   int retv = 0;
   unsigned code = 0;
 //  unsigned ackcnt = 0;
   RVT_SCOM_SYNC_ST command_dat = {0};

   code = MPU_CMD_RMT;
   command_dat.ctrl_type = CTRL_REQ_IDKEY;
   command_dat.id = id;
//   command_dat.cmd = cmdid;

   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
    // 通过xpc_call接口发送命令，参数格式为：code + 数据指针 + 数据长度
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));
   if(errno || retv)
   {
      ERROR("xpc_call error :%d,retv = %d \n", errno, retv);
      return -1;
   }
   INFOR("xpc_call remote_cmd ok \n");

   return 0;

}

int rmtctl_idkey_set_send_handle(uint8_t *data)
{
   int retv = 0;
   unsigned code = 0;
 //  unsigned ackcnt = 0;
   RVT_SCOM_SYNC_ST command_dat = {0};

   code = MPU_CMD_RMT;
   command_dat.ctrl_type = CTRL_SET_IDKEY;
   //command_dat.id = id;
   memcpy(command_dat.id_key, data, sizeof(command_dat.id_key));
//   command_dat.cmd = cmdid;

   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
    // 通过xpc_call接口发送命令，参数格式为：code + 数据指针 + 数据长度
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));
   if(errno || retv)
   {
      ERROR("xpc_call error :%d,retv = %d \n", errno, retv);
      return -1;
   }
   INFOR("xpc_call remote_cmd ok \n");

   return 0;

}

int rmtctl_set_v2gsrc_send_handle(uint8_t type)
{
   int retv = 0;
   unsigned code = 0;
   RVT_SCOM_SYNC_ST command_dat = {0};

   code = MPU_CMD_RMT;
   command_dat.ctrl_type = CTRL_SET_V2GSRC;
   command_dat.set = type;

   IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
    // 通过xpc_call接口发送命令，参数格式为：code + 数据指针 + 数据长度
   errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));
   if(errno || retv)
   {
      ERROR("xpc_call error :%d,retv = %d \n", errno, retv);
      return -1;
   }
   INFOR("xpc_call remote_cmd ok \n");

   return 0;

}
int rmtctl_set_preheat_send_handle(uint8_t cmdid, tsp_ctrl_msg* msg)
{
    int retv = 0;
    unsigned code = 0;
    RVT_SCOM_SYNC_ST command_dat = {0};

    code = MPU_CMD_RMT;
    command_dat.ctrl_type = CTRL_SET_PREHEAT;
    //command_dat.id = id;
    command_dat.cmd = cmdid;

    switch (command_dat.cmd)
    {
        case FT_CTRL_OPEN_BATTERY_HEAT:
            command_dat.set =  msg->other_para.orderRes; //预约周期
            memcpy(command_dat.time , msg->other_para.ordertime , 2); //出行时间
            memcpy(command_dat.flowid , msg->flowid , 6);   //流水号 
            break;
        case FT_CTRL_CLOSE_BATTERY_HEAT:
            break;
        default:
            break;
    }

    IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
        // 通过xpc_call接口发送命令，参数格式为：code + 数据指针 + 数据长度
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));
    if(errno || retv)
    {
        ERROR("xpc_call error :%d,retv = %d \n", errno, retv);
        return -1;
    }
    INFOR("xpc_call remote_cmd ok \n");

    return 0;

}
static void lcctrl_req_id_exec(void)
{
    int i = 0;
    unsigned int canid = 0, candata = 0;
    int req_id = 1;

    if(lcctrl_vehicle_check())
    {
        canid = LCCTRL_REQ_CANID;
        candata = LCCTRL_REQ_ID;
    }
    INFOR("canid :%X   candata:%X", canid, candata);

    if(lcctrl_req_inf.reqtm == 0)
    {
        //send req
        //lcctrl_send_req( LCCTRL_CAN_TYP_EVENT, canid, candata , 3);
        rmtctl_idkey_req_send_handle(req_id);
        lcctrl_req_inf.reqtm = ft_get_tm_time();
        memset(lcctrl_res_data, 0, ECU_MAX*sizeof(lcctrl_res_inf_t));
    }
    else if(lcctrl_req_inf.reqtm)
    {
        //wait 1s to req key
        if(ft_get_tm_time() - lcctrl_req_inf.reqtm > 1000)
        {
            for(i = 0; i<ECU_MAX; i++)
            {
                if(lcctrl_res_data[i].ack == 1)
                {
                    if((memcmp(lcctrl_res_data[i].buf, LCCTRL_NULL_ID, lcctrl_res_data[i].buflen)))
                    {
                        lcctrl_req_inf.data[i].ack_id = 1;
                        memcpy(lcctrl_req_inf.data[i].local_id, lcctrl_res_data[i].buf, lcctrl_res_data[i].buflen);
                        INFOR("lcctrl_res_data i = %d", i);
                        IDUMP( "save local_id", lcctrl_req_inf.data[i].local_id,lcctrl_res_data[i].buflen);
                    }
                }
            }
            lcctrl_req_inf.reqtm = 0;
            lcctrl_req_inf.req_stat = LCCTRL_KEY_REQ_ING;
            INFOR("start to req key");
        }
    }
}

static void lcctrl_req_key_exec(void)
{
    int i = 0;
    unsigned int canid = 0, candata = 0;
    int req_key = 2;

    if(lcctrl_vehicle_check())
    {
        canid = LCCTRL_REQ_CANID;
        candata = LCCTRL_REQ_KEY;
    }

    INFOR("canid :%X   candata:%X", canid, candata);

    if(lcctrl_req_inf.reqtm == 0)
    {
        //send req
        rmtctl_idkey_req_send_handle(req_key);
        lcctrl_req_inf.reqtm = ft_get_tm_time();
        memset(lcctrl_res_data, 0, ECU_MAX*sizeof(lcctrl_res_inf_t));
    }
    else if(lcctrl_req_inf.reqtm)
    {
        //wait timeout
        if(ft_get_tm_time() - lcctrl_req_inf.reqtm > 1000)
        {
            for(i = 0; i<ECU_MAX; i++)
            {
                if(lcctrl_res_data[i].ack == 1)
                {
                    if((memcmp(lcctrl_res_data[i].buf, LCCTRL_NULL_KEY, lcctrl_res_data[i].buflen)))
                    {
                        lcctrl_req_inf.data[i].ack_key = 1;
                        memcpy(lcctrl_req_inf.data[i].secret_key, lcctrl_res_data[i].buf, lcctrl_res_data[i].buflen);
                        INFOR("lcctrl_res_data i = %d", i);
                        IDUMP( "res secret key", lcctrl_req_inf.data[i].secret_key,16);
                        //log_buf_dump(LOG_LCCTRL,  "res secret key", lcctrl_req_inf.data[i].secret_key,lcctrl_res_data[i].buflen);
                    }
                }
            }
            lcctrl_req_inf.reqtm = 0;
            lcctrl_req_inf.req_stat = LCCTRL_REQ_FINISH;
            INFOR("start to report");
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
                ERROR("i = %d", i);
                IDUMP(" tbox id",id, length);
                IDUMP("local id",lcctrl_req_inf.data[i].local_id, length);
                return 1;   //different
            }
            else
            {
                INFOR("lcctrl_res_data i = %d", i);
                IDUMP(" tbox id",id, length);
                IDUMP("local id",lcctrl_req_inf.data[i].local_id, length);
            }
        }
        else
        {
            INFOR("data[%d] ackid = %d, ackkey = %d", i, lcctrl_req_inf.data[i].ack_id, lcctrl_req_inf.data[i].ack_key);
        }
    }

    //log_e(LOG_LCCTRL,"lcctrl data[%d]");

    for(i = 0; i<ECU_MAX; i++)
    {
        INFOR("data[%d] ackid = %d, ackkey = %d", i, lcctrl_req_inf.data[i].ack_id, lcctrl_req_inf.data[i].ack_key);
        if((lcctrl_req_inf.data[i].ack_id == 1) && (lcctrl_req_inf.data[i].ack_key == 1))
        {
            memcpy(key, lcctrl_req_inf.data[i].secret_key, 16);
            IDUMP(" secret_key ",lcctrl_req_inf.data[i].secret_key, length);
            break;
        }
    }
    for(j = i + 1; j < ECU_MAX; j++)
    {
        length = 16;
        INFOR("data[%d] ackid = %d, ackkey = %d", j, lcctrl_req_inf.data[j].ack_id, lcctrl_req_inf.data[j].ack_key);
        if((lcctrl_req_inf.data[j].ack_id == 1) && (lcctrl_req_inf.data[j].ack_key == 1))
        {
            if (memcmp(lcctrl_req_inf.data[i].secret_key, lcctrl_req_inf.data[j].secret_key, length)) //不相等
            {
                ERROR("i = %d,j = %d", i, j);
                IDUMP(" key[i]", lcctrl_req_inf.data[i].secret_key, length);
                IDUMP("local id",lcctrl_req_inf.data[j].secret_key, length);
                return 1;
            }
            else //相等
            {
                INFOR("i = %d,j = %d", i, j);
                IDUMP(" key[i]", lcctrl_req_inf.data[i].secret_key, length);
                IDUMP("local id",lcctrl_req_inf.data[j].secret_key, length);
            }
        }
    }

    return 0;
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
    unsigned char id_key_str[45]={0};
    unsigned char id[6], key[16];
    static uint32_t base = 0;
    unsigned int length = 18, *ptr_random;
    MD5_CTX mdContext;
    static unsigned char local_key[16] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};

    cfg_get_eol_para(EOL_CFG_ITEM_FOTON_VIN, (unsigned char *)vin, &length);
    
    if(strlen(vin) == 0 || memcmp(vin , VIN_DEFAUTL, 18) == 0)
    {
        memset(id_key, 0, sizeof(id_key));
        cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key_str, 45);
        ERROR( "tsp vin is setted default or factory setted; reset tbox<->vdcu id and keys!");
        //send new id_key to mcu
        //lcctrl_mcu_send(LCCTRL_MCU_ID_INDEX);
        rmtctl_idkey_set_send_handle(id_key); 
        return ;
    }
    //计算VIN的MD5摘要
    MD5Init(&mdContext);
    MD5Update(&mdContext, (unsigned char *)vin, 17);
    MD5Final(&mdContext);

    memcpy((unsigned char*)id, mdContext.digest, 6);  //local id
    length = 45;
    cfg_get_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key_str, &length);
    StringToHex(id_key_str, length-1, id_key);
    memcpy(id_key, id, sizeof(id));


    if(lcctrl_req_inf_get_num())
    {
        if(lcctrl_req_inf_check_differ(id, key))//TBOX和BCM的本地ID不同
        {
            length = HexToString(id_key,22,id_key_str); //22;
            cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key_str, length);
            IDUMP("0109:new id key", id_key, sizeof(id_key));
        }
        else //TBOX和BCM的本地ID相同
        {
            length = sizeof(key);
            //decrypt 
            AESdecrypt(key, 16, local_key);
            memcpy(id_key + sizeof(id), key, length);
            length = HexToString(id_key,22,id_key_str); //length = 22;
            cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key_str, length);
            IDUMP("0108:new id key", id_key, sizeof(id_key));
            //lcctrl_veh_idkey_send_req_foton();//85A2
        }
    }
    else 
    {
        ptr_random = (unsigned int*)&id[0];
        INFOR( "srand para = %08x", *ptr_random);

        srand(*ptr_random + base++);

        ptr_random = (unsigned int*)&id_key[6];
        *ptr_random = rand();
        INFOR( "srand para = %08x", *ptr_random);

        ptr_random = (unsigned int*)&id_key[10];
        *ptr_random = rand();
        INFOR( "srand para = %08x", *ptr_random);

        ptr_random = (unsigned int*)&id_key[14];
        *ptr_random = rand();
        INFOR( "srand para = %08x", *ptr_random);

        ptr_random = (unsigned int*)&id_key[18];
        *ptr_random = rand();
        INFOR( "srand para = %08x", *ptr_random);

        length = HexToString(id_key,22,id_key_str); //length = 22;
        //cfg_set_para(CFG_ITEM_TSP_CONTACT_ID, &mdContext.digest[10], 6);   //tsp vehicle ID
        cfg_set_para(CFG_ITEM_BCM_CONTACT_ID_KEY, id_key_str, length);
        ERROR( "id key changed because of tsp vin!");

    //    lcctrl_veh_idkey_send_req_foton(); 秘钥上报平台
    }
    //send new id_key to mcu
    //lcctrl_mcu_send(LCCTRL_MCU_ID_INDEX);
    rmtctl_idkey_set_send_handle(id_key);

}



void lcctrl_vin_change_req(void)
{
    static long long req_start_time = 0;
    if(req_start_flag)
    {
        req_start_time = ft_get_tm_time();
        req_start_flag = 0;
    }

    //wait tbox register,5s
    if(req_start_time && (ft_get_tm_time() - req_start_time >= 5*1000))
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

void lcctrl_vin_change_can_cb(uint32_t msid , uint8_t* da08, uint8_t size)
{
    int ecuid = 0; //0:DCM, 1:BCM
    //unsigned int dcm_id_canid = 0, dcm_key_canid = 0, bcm_id_canid = 0, bcm_key_canid = 0, 
    unsigned int vdcu_id_canid = 0, vdcu_key_canid = 0;


    vdcu_id_canid = VDCU_RES_ID_CANID;
    vdcu_key_canid = VDCU_RES_KEY_CANID;

    //if(msg->type == 'C')
    if((msid== 0x18FFE927) || (msid == 0x18FFEA27))
    {
        if((lcctrl_req_inf.reqtm == 0) && (ft_get_tm_time() - lcctrl_req_inf.reqtm > 2*1000))
        {
            return;
        }
        if(lcctrl_req_inf.req_stat == LCCTRL_ID_REQ_ING)
        {
            
            if((vdcu_id_canid) && (msid == vdcu_id_canid))
                ecuid = ECU_VDCU;
            else
                return;

            //INFOR("lcctrl req id msid  0x%x", msid);
            IDUMP("<<<<<<<<<<<<<lcctrl recv id<<<<<<<<<<<<<", (unsigned char*)da08, size);
            lcctrl_res_data[ecuid].buflen = 6;
            lcctrl_res_data[ecuid].ack = 1;
            memcpy(lcctrl_res_data[ecuid].buf, da08, lcctrl_res_data[ecuid].buflen);
            
        }
        else if(lcctrl_req_inf.req_stat == LCCTRL_KEY_REQ_ING)
        {

            if((vdcu_key_canid) && (msid == vdcu_key_canid))
                ecuid = ECU_VDCU;
            else
                return;
            
            lcctrl_res_data[ecuid].buflen = 16;
            lcctrl_res_data[ecuid].ack = 1;
            memcpy(lcctrl_res_data[ecuid].buf, da08, lcctrl_res_data[ecuid].buflen);
            //INFOR("lcctrl req key msid 0x%x", msid);
            IDUMP("<<<<<<<<<<<<<lcctrl recv key<<<<<<<<<<<<<", (unsigned char*)da08, size);
            //vdcu
        }

    }
}

void lcctrl_vin_change_req_start(void)
{
    memset(&lcctrl_req_inf, 0, sizeof(lcctrl_req_inf_t));
    req_start_flag = 1;
}

