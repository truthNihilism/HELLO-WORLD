#include "poweron_ecu_diag.h"
//#include "../foton/foton_remotediag.h"
#include "poweron_diag.h"
#include "log.h"
#include "uds.h"
#include "ModuleUDSClientClientImpl.h"
#include "diag_comm.h"


//L5 doip:
char doip_bt_ecu_name[]={"VDCU"};
char doip_bt_net_name[]={"net3"};
unsigned int doip_bt_logical_addr = 0x1025; //0x0027
//P4 docan:
unsigned docan_bt_net_id = 0;
char docan_bt_ecu_name[]={"DKM"};   
char docan_bt_net_name[]={"net2"};
unsigned docan_bt_physaddr = 0x752;
unsigned docan_bt_respaddr = 0x75A;

extern uint32_t g_hardtype;
extern int remoteDiag_uds_request(int bc, int sid,int sub, uint8_t *data, int len, int timeout);
extern int remoteDiag_uds_open(unsigned char port, unsigned int rid, unsigned int pid ,unsigned char FillValue);

extern void remoteDiag_uds_close(void);
extern int remoteDiag_uds_result(uint8_t *buf, int siz);

#define DIAG_CLIENT_RES_TIMEOUT     150

static bluetooth_st bluetooth_table[BT_KEY_DIAG_NUM];
static unsigned char bt_diag_st = PON_BT_DIAG_ST_DEFAULT;
static unsigned char bt_diag_index = 0;
static unsigned char bt_diag_open_flag = 0;

unsigned char get_bt_diag_st()
{
    return bt_diag_st;
}

static int poweron_bt_diag_open(void)
{
    int ret = 0;
    if(bt_diag_open_flag == 0){ //20250813
        if(g_hardtype == FUNC_VEHTYPE_P4)
        {
            ret = diag_can_get_ecu_netn_my(docan_bt_ecu_name,strlen(docan_bt_ecu_name),docan_bt_net_name,&docan_bt_physaddr,&docan_bt_respaddr);
            if(ret == 0){
                ret = diag_can_request_set_client(docan_bt_ecu_name);
            }
        }
        else //if(g_hardtype == FUNC_VEHTYPE_L5)
        {
            ret = diag_doip_request_open_client(doip_bt_net_name,doip_bt_ecu_name);
        }
        if(ret == 0){ 
            bt_diag_open_flag = 1;
        }
    }
    log_o(LOG_POWERON_DIAG,"doip bt open=%d ret=%d",bt_diag_open_flag,ret);
    return(!bt_diag_open_flag);
}

static int poweron_bt_diag_close(void)
{
    int ret = 0;
    if(g_hardtype == FUNC_VEHTYPE_P4)
    {
        diag_can_request_close(docan_bt_ecu_name);
    }
    else //if(g_hardtype == FUNC_VEHTYPE_L5)
    {
        ret = diag_doip_request_close_client(doip_bt_net_name,doip_bt_ecu_name);
    }
    bt_diag_open_flag = 0;
    return ret;
}

static int poweron_bt_diag_send_recv(uint8_t mode, char *net_name, char *ecu_name, uint32_t target_adr, unsigned char *txbuf, uint32_t txlen, unsigned char *rxbuf, uint32_t *rxlen, uint32_t tmod)
{
    int ret = 0;
    if(g_hardtype == FUNC_VEHTYPE_P4)
    {
        diag_can_client_req(docan_bt_net_id,docan_bt_ecu_name,docan_bt_net_name,txbuf,sizeof(txbuf),rxbuf,rxlen);
    }
    else //if(g_hardtype == FUNC_VEHTYPE_L5)
    {
        ret = diag_doip_send_recv(mode,net_name,ecu_name,target_adr,txbuf,txlen,rxbuf,rxlen,tmod);
    }
    bt_diag_open_flag = 0;
    return ret;
}


void set_bt_diag_st(unsigned char set)
{
    if(bt_diag_st != set){
        log_o(LOG_POWERON_DIAG,"bt_diag_st from %d to %d",bt_diag_st,set);
        bt_diag_st = set;
        switch(bt_diag_st) {
            case PON_BT_DIAG_ST_START:
                bt_diag_index = 0;
                poweron_bt_diag_open();
                break;
            case PON_BT_DIAG_ST_FINISH:
                poweron_bt_diag_close();
                break;
        }
    }
}

/****************************************************************
 function:     tsp_bluetooth_init
 description:  initialize the bluetooth information save buffer
 input:        void
 output:       none
 return:       none
 ****************************************************************/
int tsp_bluetooth_init()
{
    memset(bluetooth_table , 0 , sizeof(bluetooth_table));
    return 0;
}

/****************************************************************
 function:     tsp_get_data_bluetooth
 description:  get bluetooth diagnose information by did
 input:        buff(copy save buffer) ,did(UDS diagnose address)
 output:       buff(input did diagnose result)
 return:       int(buffer length)
 ****************************************************************/
//用于获取蓝牙诊断信息的函数,该函数根据给定的诊断标识符（DID）从蓝牙诊断表中提取相应的诊断数据，并将结果存储在提供的缓冲区中
int tsp_get_data_bluetooth(unsigned char*buff,unsigned int did)
{
    int i = did - BT_KEY_HWDEVICESN;
    unsigned char length = 0;
    if(buff == NULL)
    {
        log_e(LOG_POWERON_DIAG,"Input Buff Error");
        return -1;
    }
    if(did < BT_KEY_HWDEVICESN || did >= BT_KEY_DID_MAX)
    {
        log_e(LOG_POWERON_DIAG,"invalid did 0x%04x",did);
        return -1;
    }
    length = bluetooth_table[i].diag_length;
    buff[0] = length;
    if(buff[0])
    {
    #ifdef FOTON_POWERON_DIAG
        memcpy(buff+1 , &bluetooth_table[i].diag_data[3] , length); //3:[62 40 01]
    #else
    	memcpy(buff+1 , bluetooth_table[i].diag_data , length);
    #endif
    }
    log_o(LOG_POWERON_DIAG , "doip bt did:0x%04x length:%d" ,did,length);
    length += 1;
    return length;
}

//诊断蓝牙密钥信息的函数,函数通过发送诊断请求并处理响应来获取特定的蓝牙信息
/****************************************************************
 function:     diagnose_bluetooth_did
 description:  UDS diagnose bluetooth key information
 input:        buff(copy save buffer); type(no use); size(diagnose length); did(UDS diagnose address)
 output:       buff(diagnose result)
 return:       mean
               -1      :   diagonse error
               -2      :   0x4005 diagnose time out
               -3      :   0x4005 diagnose ok
               other   :   diagnose normal(diagnose result length)
 ****************************************************************/
int diagnose_bluetooth_did(unsigned char *buff,unsigned char type,int size ,int did)
{
    int len = 0;
    unsigned char data[DIAG_BT_DATA_LEN];
    memset(data , 0, DIAG_BT_DATA_LEN);

    switch( did )
    {
        case BT_KEY_HWDEVICESN:
            if (remoteDiag_uds_request(0, 0x22,0, (uint8_t*)"\x40\x01", 2, 5) != 0 || (len = remoteDiag_uds_result(data, size)) < 2)
            {
                log_e(LOG_POWERON_DIAG,"read 0x%x error !!!",did);
                return -1;
            }
            log_buf_dump(LOG_POWERON_DIAG,"<<<<<<4001<<<<<<",data,len);
            break;
        case BT_KEY_SEARCHNUMBER:
            if (remoteDiag_uds_request(0, 0x22,0, (uint8_t*)"\x40\x02", 2, 5) != 0 || (len = remoteDiag_uds_result(data, size)) < 2)
            {
                log_e(LOG_POWERON_DIAG,"read 0x%x error !!!",did);
                return -1;
            }
            log_buf_dump(LOG_POWERON_DIAG,"<<<<<<4002<<<<<<",data,len);
            break;
        case BT_KEY_BLEMACADDRESS:
            if (remoteDiag_uds_request(0, 0x22,0, (uint8_t*)"\x40\x03", 2, 5) != 0 || (len = remoteDiag_uds_result(data, size)) < 2)
            {
                log_e(LOG_POWERON_DIAG,"read 0x%x error !!!",did);
                return -1;
            }
            log_buf_dump(LOG_POWERON_DIAG,"<<<<<<4003<<<<<<",data,len);
            break;
        case BT_KEY_DKSECUNITLD:
            if (remoteDiag_uds_request(0, 0x22,0, (uint8_t*)"\x40\x04", 2, 5) != 0 || (len = remoteDiag_uds_result(data, size)) < 2)
            {
                log_e(LOG_POWERON_DIAG,"read 0x%x error !!!",did);
                return -1;
            }
            log_buf_dump(LOG_POWERON_DIAG,"<<<<<<4004<<<<<<",data,len);
            break;
        case BT_KEY_SDK:
            {
                log_o(LOG_POWERON_DIAG,"0x4005 reserved,skip");
            }
            //log_buf_dump(LOG_FTTSP,"<<<<<<4005<<<<<<",buff,len);
            break;
        case BT_KEY_PUBKEY:
            if (remoteDiag_uds_request(0, 0x22,0, (uint8_t*)"\x40\x06", 2, 5) != 0 || (len = remoteDiag_uds_result(data, size)) < 2)
            {
                log_e(LOG_POWERON_DIAG,"read 0x%x error !!!",did);
                return -1;
            }
            log_buf_dump(LOG_POWERON_DIAG,"<<<<<<4006<<<<<<",data,len);
            break;
        default:
            log_e(LOG_POWERON_DIAG,"Error : did is invaild 0x%x",did);
            return -1;
    }

    memcpy(buff, data + 2, len - 2);
    buff[len - 2] = 0;

    return len - 2;;
}

/****************************************************************
 function:     tsp_check_bluetooth_data
 description:  check diagnose result and make diagnose
 input:        void
 output:       none
 return:       1:diagnose end
               other:diagnose error or success
 ****************************************************************/
//检查蓝牙诊断结果，并根据诊断结果进行相应的处理
int tsp_check_bluetooth_data()
{
#ifdef FUNC_CAR_38_POWERON
    unsigned short did = BT_KEY_HWDEVICESN,i = 0;
    int length = 0;

    for( i = 0; i < BT_KEY_DIAG_NUM ; i++)
    {
        if( bluetooth_table[i].diag_result == 0)//unfinish
        {
            did = did + i + 1;//0x4001~0x4006

            if( did == BT_KEY_SDK)//whether did is 0x4005, then skip
            {
                bluetooth_table[i].diag_result = 1;
                did = 0x4000;
                log_o(LOG_POWERON_DIAG, "0x4005 is reserved 0x%04x result %d , continue", did ,bluetooth_table[i].diag_result);
                continue;
            }
            log_o(LOG_POWERON_DIAG,"Diag did 0x%04x  result %d",did,bluetooth_table[i].diag_result);
            break;
        }
    }

    if(did == 0x4000)
    {
        log_o(LOG_POWERON_DIAG,"BlueTooth Diagnose finish");
        set_bt_diag_st(PON_BT_DIAG_ST_FINISH);
        return 1;
    }
    else
    {
        log_i(LOG_POWERON_DIAG,"Diag BT 0x%x seq %u",did,i);
        //1请求 UDS 资源
        if (uds_cli_rsrc_req(UDS_CLI_REQ_RMTDIAG))//req uds limit
        {
            log_e(LOG_POWERON_DIAG, "BlueTooth uds cli resource get failed for DID(0x%04x)", did);
            return -1;
        }
        //2打开 UDS 进行诊断 open uds
        if (remoteDiag_uds_open(1 ,_PD_BT_UDS_DIAG_RESP_ID_  ,_PD_BT_UDS_DIAG_REQ_ID_ ,0x00) != 0)
        {
            log_o(LOG_POWERON_DIAG,"open UDS for did(0x%x) fail", did);
            remoteDiag_uds_close();
            uds_cli_rsrc_rls(UDS_CLI_REQ_RMTDIAG);
            return -1;
        }
        
        //3执行 UDS 诊断,uds diagnose
        if (( (length = diagnose_bluetooth_did(bluetooth_table[i].diag_data, 0, DIAG_BT_DATA_LEN ,did)) < 0) && ( length != -3) )//diagnose error
        {
            log_e(LOG_POWERON_DIAG,"UDS read 0x%04x error",did);
            remoteDiag_uds_close();
            uds_cli_rsrc_rls(UDS_CLI_REQ_RMTDIAG);
            bluetooth_table[i].used++;
            if(bluetooth_table[i].used == DIAG_BT_COUNTE_MAX)
            {
                bluetooth_table[i].diag_result = 1;
            }
            return -2;
        }
        else if ( length == -3 )//0x4005 diagnose time out
        {
            remoteDiag_uds_close();
            uds_cli_rsrc_rls(UDS_CLI_REQ_RMTDIAG);
            return -2;
        }

        //uds close
        remoteDiag_uds_close();
        uds_cli_rsrc_rls(UDS_CLI_REQ_RMTDIAG);
        bluetooth_table[i].diag_result = 1;
        bluetooth_table[i].diag_length = length;

        log_i(LOG_POWERON_DIAG,"diagnose bluetooth data length %d",bluetooth_table[i].diag_length);
    }
#else
    unsigned char cnt = 0;                    //try again   
    unsigned char data[3]={0x22,0x40,0x01};
    unsigned char * rxbuf = NULL;
    uint32_t rxlen = DIAG_BT_DATA_LEN;
    unsigned char tmp = 0;
    int ret = 0;
    if(get_bt_diag_st() == PON_BT_DIAG_ST_FINISH)
    {
        return 0;
    }
    if(bt_diag_index < BT_KEY_DIAG_NUM)
    {
        if(bluetooth_table[bt_diag_index].diag_result == 0)
        {
            if(bt_diag_index == (BT_KEY_SDK - BT_KEY_HWDEVICESN))
            {
                bluetooth_table[bt_diag_index].diag_result = 1;
                bt_diag_index++; //skip
            }
            else
            {
                if(0 == poweron_bt_diag_open())
                {
                    for(cnt = 0; cnt < DIAG_BT_COUNTE_MAX; cnt ++){
                        data[2] = 1 + bt_diag_index;                //BT_KEY_HWDEVICESN
                        rxbuf = bluetooth_table[bt_diag_index].diag_data;
                        rxbuf[0] = 0;                       //clear at first
                        rxlen = DIAG_BT_DATA_LEN;
                        bluetooth_table[bt_diag_index].diag_length = 0;
                        ret = poweron_bt_diag_send_recv(UDS_DIAG_MODE_PHY, doip_bt_net_name,doip_bt_ecu_name, doip_bt_logical_addr, data, sizeof(data),rxbuf, &rxlen,DIAG_CLIENT_RES_TIMEOUT);//20250804
                        if((ret == 0) && (rxbuf[0] == 0x62) && (((rxbuf[1]<<8)|rxbuf[2])==(BT_KEY_HWDEVICESN + bt_diag_index)))
                        {   //ack ok
                            bluetooth_table[bt_diag_index].diag_result = 1;
                            bluetooth_table[bt_diag_index].diag_length = rxlen - 3; //3:[62 40 01]
                            log_o(LOG_POWERON_DIAG,"doip bt ok  index:%d ret:%d len=%d Data=%02X %02X %02X %02X\n",bt_diag_index,ret,rxlen,rxbuf[0],rxbuf[1],rxbuf[2],rxbuf[3]);
                            bt_diag_index++;
                            break;
                        }else if(ret == DOIP_ERROR){
                            poweron_bt_diag_close();
                        }else{   //ack other error
                            bluetooth_table[bt_diag_index].used++;
                            log_o(LOG_POWERON_DIAG,"doip bt err index:%d ret:%d len=%d Data=%02X %02X %02X",bt_diag_index,ret,rxlen,rxbuf[0],rxbuf[1],rxbuf[2]);
                            if(bluetooth_table[bt_diag_index].used >= DIAG_BT_COUNTE_MAX)
                            {
                                bluetooth_table[bt_diag_index].diag_result = 1;
                                bt_diag_index++;
                                break;
                            }
                        }
                    }
                }
                else
                {
                    log_o(LOG_POWERON_DIAG,"diagnose bt open err=%d",ret);
                }
            }  
        }
    }
    for(tmp = 0; tmp < BT_KEY_DIAG_NUM; tmp++){
        if(bluetooth_table[tmp].diag_result == 0){    //unfinish
            break;
        }
    }
    if(tmp == BT_KEY_DIAG_NUM){                       //finish
        log_o(LOG_POWERON_DIAG,"BlueTooth Diagnose Finish");
        set_bt_diag_st(PON_BT_DIAG_ST_FINISH);
    }
#endif
    return 0;
}


