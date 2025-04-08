#include "shell.h"
#include "param.h"
#include "systime.h"
#include "rtc.h"
#include "list.h"
#include <pthread.h>
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "gl20_pb_codec.h"
#include "gl20_prot.h"
#include "rmtctl_data.h"
#include "rmtctl_errcode.h"
#include "schedule_data.h"
#include "can.h"
#include "dbc.h"


#define RMTCTL_DATA_REPORT_MAX   10

rmtctl_pack_t     rmtctl_mem[RMTCTL_DATA_REPORT_MAX];
static list_t     rmtctl_data_free_lst;
static list_t     rmtctl_data_real_lst;





static pthread_mutex_t rmtctl_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define RMTCTL_DATA_LOCK()          pthread_mutex_lock(&rmtctl_datmtx)
#define RMTCTL_DATA_UNLOCK()        pthread_mutex_unlock(&rmtctl_datmtx)


static  MainParam Rmtctl_MainParam = MainParam_init_default;
static VehicleParam Rmtctl_VehicleParam = VehicleParam_init_zero;
static uint8_t Rmtctl_buf[PACK_RMTCTL_DATA_LEN_MAX] = {0};


int  rmtctl_data_init(void)
{   
    int i;
    list_init(&rmtctl_data_free_lst);
    list_init(&rmtctl_data_real_lst);
    pthread_mutex_init(&rmtctl_datmtx, NULL);

    for (i = 0; i < RMTCTL_DATA_REPORT_MAX; i++)
    {
        list_add_tail(&rmtctl_data_free_lst, &rmtctl_mem[i].link);
    }

    rmtctl_command_param_init();

    return 0;
}


void rmtctl_data_pack_put_send(rmtctl_pack_t *pack)
{
    RMTCTL_DATA_LOCK();
    list_add_head(&rmtctl_data_free_lst, &pack->link);
    RMTCTL_DATA_UNLOCK();
}


void rmtctl_data_pack_put_back(rmtctl_pack_t *pack)
{
    RMTCTL_DATA_LOCK();
    list_add_tail(pack->list, &pack->link);
    RMTCTL_DATA_UNLOCK();

}

rmtctl_pack_t *rmtctl_data_get_pack(void)
{
    list_t *node;

    RMTCTL_DATA_LOCK();
    node = list_get_head(&rmtctl_data_real_lst);
    RMTCTL_DATA_UNLOCK();

    return node == NULL ? NULL : list_entry(node, rmtctl_pack_t, link);
}



int rmtctl_data_pack_report(gl20_t *gl20)
{
    rmtctl_pack_t *rpt;
    size_t plsz = 0;

    if (gl20->state.wait)
    {
        return -1;
    }
    
    if ((rpt = rmtctl_data_get_pack()) != NULL)
    {
        int res;
        plsz = rpt->len;

        INFOR("rmtctl report time: %s", RTC_STR(rpt->timestamp));
        INFOR("report topic %s", rpt->pubtopic);
        DDUMP("RMTCTL PACK>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", rpt->data, plsz);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        gl20->state.seq = gl20_get_packid();

        /*mqtt发布*/
        res = gl20_Mqtt_Publish(rpt->pubtopic,rpt->data, plsz, 1,gl20->state.seq);
        
        if(res){
            ERROR("Mqtt_Publish rmtctl data error,res(%d)",res);
            rmtctl_data_pack_put_back(rpt);
            return -1;
        }
        else{
            INFOR("socket send sucess");
            rmtctl_data_pack_put_send(rpt);
			gl20->state.wait = VehicleParam_ServiceId_LOCK_DOOR;
            gl20->state.waittime = time_ms64();
        }
    }

    return 0;
}


static int rmtctl_ackdat_VehicleParam_CommandParam_set(VehicleParam_CommandParam *des, rmtctl_command_ack *command_ack)
{  
    VehicleParam_CommandParam *pobj = des;
    if (pobj)
    {
        pobj->has_serviceId = 1;
        pobj->serviceId = command_ack->param.serviceid;
        pobj->commandType = command_ack->param.commandtype;
        pobj->has_response = 1;
        pobj->response.result = command_ack->result;
        
        if(command_ack->result == VehicleParam_Result_END)
        {
            pobj->commandType = VehicleParam_CommandType_TERMINATE_SERVICE; /*TSP协议*/
        }

        if(command_ack->result == VehicleParam_Result_FAILURE)
        {
           if(command_ack->errorCode && command_ack->errorCode < RMTCTL_FAIL_MAX)
           {
                rmtctl_fail_code *rmtctl_code_msg = &rmtctl_fail_code_TAB[command_ack->errorCode];
                pobj->response.has_errorCode = 1;
                pobj->response.errorCode = rmtctl_code_msg->errcode;
                pobj->response.errorMsg  = rmtctl_code_msg->errmsg;
           }
        }
    }  
    return 0;
}


static int rmtctl_VehicleParam_DoorLockStatus_set(VehicleParam_AdditionalVehicleStatus *des)
{
    VehicleParam_AdditionalVehicleStatus *pobj = des;
    gl20_info_t *gl20inf = get_gl20_info();
    
    if(gl20inf == NULL)
    {
        return -1;
    }

    if (pobj)
    {
        /*电动汽车信息*/
		if (gl20_VehicleParam_DoorLockStatus_set(gl20inf, &pobj->drivingSafetyStatus))
	    {
	        ERROR( "gl20 VehicleParam electricVehicleStatus set error");
            return -1;
	    }
        pobj->has_drivingSafetyStatus = 1;
        return 0;
    } 
    return -1;
}



static int rmtctl_VehicleParam_AC_SeatHeat_Status_set(VehicleParam_AdditionalVehicleStatus *des)
{
    VehicleParam_AdditionalVehicleStatus *pobj = des;
    gl20_info_t *gl20inf = get_gl20_info();
    
    if(gl20inf == NULL)
    {
        return -1;
    }

    if (pobj)
    {
        /*驾驶安全信息*/
        if(gl20_VehicleParam_DrivingSafetyStatus_set(gl20inf, &pobj->drivingSafetyStatus))
	    {
	        ERROR( "gl20 VehicleParam DrivingSafetyStatus set error");
            return -1;
	    }
        pobj->has_drivingSafetyStatus = 1;

        /*行驶安全信息*/
		if (gl20_VehicleParam_runningStatus_set(gl20inf, &pobj->runningStatus))
	    {
	        ERROR( "gl20 VehicleParam runningStatus set error");
            return -1;
	    }
        pobj->has_runningStatus = 1;
        
        /*环境信息*/
		if (gl20_VehicleParam_climateStatus_set(gl20inf, &pobj->climateStatus))
	    {
	        ERROR( "gl20 VehicleParam climateStatus set error");
            return -1;
	    }
        pobj->has_climateStatus = 1;

        return 0;
    } 
    return -1;
}



static int rmtctl_VehicleParam_Pm25Status_set(VehicleParam_AdditionalVehicleStatus *des)
{
    VehicleParam_AdditionalVehicleStatus *pobj = des;
    gl20_info_t *gl20inf = get_gl20_info();
    
    if(gl20inf == NULL)
    {
        return -1;
    }

    if (pobj)
    {
        /*环境信息*/
		if (gl20_VehicleParam_climateStatus_set(gl20inf, &pobj->climateStatus))
	    {
	        ERROR( "gl20 VehicleParam climateStatus set error");
            return -1;
	    }
        pobj->has_climateStatus = 1;

        return 0;
    } 
    return -1;
}


static int rmtctl_VehicleParam_PowerOnStatus_set( VehicleParam_AdditionalVehicleStatus *des)
{
    VehicleParam_AdditionalVehicleStatus *pobj = des;
    gl20_info_t *gl20inf = get_gl20_info();
    
    if(gl20inf == NULL)
    {
        return -1;
    }

    if (pobj)
    {
        /*电动汽车信息*/
		if (gl20_VehicleParam_electricVehicleStatus_set(gl20inf, &pobj->electricVehicleStatus))
	    {
	        ERROR( "gl20 VehicleParam electricVehicleStatus set error");
            return -1;
	    }
        pobj->has_electricVehicleStatus = 1;
        return 0;
    } 
    return -1;
}



static int rmtctl_ackdat_VehicleParam_Status_set(VehicleParam *des, rmtctl_command_ack *command_ack)
{
    VehicleParam_ServiceId   serviceid =  command_ack->param.serviceid; 
    VehicleParam_Result      result =    command_ack->result;
    int ret = 0;
    if(result == VehicleParam_Result_SUCCESS)
    {
        switch (serviceid)
        {
            case VehicleParam_ServiceId_LOCK_DOOR:
            case VehicleParam_ServiceId_UNLOCK_DOOR:
                ret = rmtctl_VehicleParam_DoorLockStatus_set(&des->additionalVehicleStatus);
                break;
            
            case VehicleParam_ServiceId_AIR_CONDITION:
            case VehicleParam_ServiceId_SEAT_HEAT:
                ret = rmtctl_VehicleParam_AC_SeatHeat_Status_set(&des->additionalVehicleStatus);
                break;  

            case VehicleParam_ServiceId_PM25:
                ret = rmtctl_VehicleParam_Pm25Status_set(&des->additionalVehicleStatus);
                break; 
            
            case VehicleParam_ServiceId_START_POWER:
            case VehicleParam_ServiceId_STOP_POWER:
                ret = rmtctl_VehicleParam_PowerOnStatus_set(&des->additionalVehicleStatus);
                break; 

            case VehicleParam_ServiceId_SCHEDULE_CAR:
                if(result == VehicleParam_Result_START)
                {
                   ret = rmtctl_VehicleParam_scheduleStatus_set(des);
                }
                break;
                
            default:
                break;      
        }
    }
    des->has_additionalVehicleStatus = (ret == 0) ? 1 : 0;
    return ret;
}


static int rmtctl_ack_data_set(uint8_t *buf, rmtctl_command_ack *command_ack)
{
    VehicleParam *rmtctl_VehicleParam = &Rmtctl_VehicleParam;
    int ret = 0;
    
    if(rmtctl_VehicleParam)
    {
        memset(rmtctl_VehicleParam, 0, sizeof(VehicleParam));

        /* commandParam */
        if (rmtctl_ackdat_VehicleParam_CommandParam_set(&rmtctl_VehicleParam->commandParam, command_ack))
        {
            ERROR("gl20 rmtctl CommandParam set error");
            return -1;
        }

        /*执行应答需携带相关信息、附加信息*/
        if(rmtctl_ackdat_VehicleParam_Status_set(rmtctl_VehicleParam,command_ack))
        {
    	    ERROR("gl20 rmtctl CommandParam set error");
            ret =  -1;
            goto exit;
        }

        if(gl20_pb_encode_vehicleparam(buf,PACK_RMTCTL_DATA_LEN_MAX,rmtctl_VehicleParam))
        {
            ERROR("gl20 notification VehicleParam encode failed");
            ret =  -1;
        }
    }


 exit:
    gl20_pb_release_VehicleParam_tpmsData(rmtctl_VehicleParam);
    gl20_pb_release_schedulecarinfo_function(rmtctl_VehicleParam);
    gl20_pb_release_AdditionalVehicleStatus_flexibleMaintenance(rmtctl_VehicleParam);
    return ret;
}



static int rmtctl_ackdat_save_all(uint8_t *buf, rmtctl_command_ack  *command_ack)
{
    MainParam *rmtctl_MainParam = &Rmtctl_MainParam;
    uint16_t i_u16 = 0;

    gl20_pb_set_mainparam_basic(VehicleParamT, command_ack->sequenceId, rmtctl_MainParam);

    if (rmtctl_ack_data_set(Rmtctl_buf,command_ack))
    {
        ERROR("gl20_rmtctl_data_set error");
        return -1;
    }

    i_u16 = sizeof(Rmtctl_buf);

    if(gl20_pb_encode(Rmtctl_buf, buf, &i_u16,rmtctl_MainParam))
    {
        ERROR("main encode error");
        return -1;
    }

	return i_u16;
}



void rmtctl_pack_ackdat_save(VehicleParam_Result result,  int32_t errorCode,          rmtctl_command_ack *commandack)
{
    int res = 0;
    rmtctl_pack_t *rpt;
    list_t *node;

    if(!commandack)
    {
        ERROR(" ERROR:commandack is null");
        return ;
    }
    
    commandack->result = result;
    commandack->errorCode = errorCode;

    RMTCTL_DATA_LOCK();
    if ((node = list_get_head(&rmtctl_data_free_lst)) == NULL)
    {
        if ((node = list_get_head(&rmtctl_data_real_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no buffer to use.");
            while (1);
        }
    }
    
    rpt = list_entry(node, rmtctl_pack_t, link);
    res = rmtctl_ackdat_save_all(rpt->data,commandack);
    if( res < 0)
    {
        list_add_tail(&rmtctl_data_free_lst, node);
        RMTCTL_DATA_UNLOCK();
        ERROR(" ERROR:rmtctl data save realtm is failed.");
        return;
    }
    strncpy(rpt->pubtopic,commandack->param.pubtopic,RMTCTL_TOPIC_LEN);
    rpt->len  = res;
    rpt->list = &rmtctl_data_real_lst;
    rpt->timestamp = can_time(get_gl20_cantag()); ;
    list_add_tail(&rmtctl_data_real_lst, node);
    RMTCTL_DATA_UNLOCK();
}




