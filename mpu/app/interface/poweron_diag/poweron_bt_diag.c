#include "poweron_ecu_diag.h"
//#include "../foton/foton_remotediag.h"
#include "poweron_diag.h"
#include "log.h"
#include "uds.h"

extern int remoteDiag_uds_request(int bc, int sid,int sub, uint8_t *data, int len, int timeout);
extern int remoteDiag_uds_open(unsigned char port, unsigned int rid, unsigned int pid ,unsigned char FillValue);

extern void remoteDiag_uds_close(void);
extern int remoteDiag_uds_result(uint8_t *buf, int siz);

bluetooth_st bluetooth_table[BT_KEY_DIAG_NUM];
unsigned char bt_diag_st = 0;

unsigned char get_bt_diag_st()
{
    return bt_diag_st;
}

void set_bt_diag_st(unsigned char set)
{
    bt_diag_st = set;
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
#if 1
    unsigned char length = 1;   //len size 1
    buff[0] = 0;                //len : default value
    //TODO
    return length;
#else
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

    int i = did - 0x4001;
    unsigned char length = 0;
    const unsigned char len_table[BT_KEY_DIAG_NUM] ={0, 0, 0, 0, 0, 0}; //constant length

    length = bluetooth_table[i].diag_length?(bluetooth_table[i].diag_length):len_table[i];
    buff[0] = length;
    if(buff[0])
    {
    	memcpy(buff+1 , bluetooth_table[i].diag_data , length);
    }
    length+=1;

    log_i(LOG_POWERON_DIAG , "did 0x%04x length %d" ,did,length);
    return length;
#endif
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
    unsigned short did = 0x4000,i = 0;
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
        log_i(LOG_POWERON_DIAG,"BlueTooth Diagnose finish");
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
    return 0;
}


