#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gl20_pb_codec.h"
#include "gl20_data.h"
#include "gl20_xcall.h"
#include "shell.h"
#include "rtc.h"

static  MainParam Xcall_MainParam = MainParam_init_default;
static VehicleParam Xcall_VehicleParam = VehicleParam_init_zero;

static const char XCALL_TYPESTR[][16] = {"E-CALL","B-CALL","I-CALL"};
static const char XCALL_KEY[16] = {"type"};

static XCALL_RPT_INFO  xcall_info = {0};
static XCALL_MSG  call_msg[X_MCALL] = {0};


int gl20_xcall_set(uint8_t type, uint8_t st)
{
    if(type >= X_MCALL)
    {
        ERROR("xcall type:%d is invaild",type);
        return -1;
    }

    XCALL_MSG *xcall_msg = &call_msg[type];

    if(xcall_msg->st == XCALL_IDLE && st == XCALL_ING)
    {
        xcall_msg->type = type;
        xcall_info.rptflag = 1;
        xcall_info.type = type;
    }
    
    xcall_msg->st = st;
    INFOR("set xcall_type:%d",type);
    return 0;
}

static int gl20_xcall_release(VehicleParam_CommandParam *des)
{
    VehicleParam_Parameter *parameter = des->parameters;

    if(parameter)
    {
         if(parameter->stringVal)
         {
             free(parameter->stringVal);
         }

         if(parameter->key)
         {
             free(parameter->key);
         }
        free(parameter);
    }

    return 0;
}

static int xcall_VehicleParam_Parameter_set(VehicleParam_Parameter **des, int type)
{
    VehicleParam_Parameter *pobj = (VehicleParam_Parameter*) calloc(1, sizeof(VehicleParam_Parameter));

    if (pobj && type < X_MCALL)
    {
        INFOR("key:%s,CALL:%s",XCALL_KEY,XCALL_TYPESTR[type]); 
        if(gl20_string_op_set(&pobj->key, XCALL_KEY, strlen(XCALL_KEY)))
        {
             ERROR("XCALL key set error");
             free(pobj);
             return -1;
        }

        if (gl20_string_op_set(&pobj->stringVal, XCALL_TYPESTR[type], strlen(XCALL_TYPESTR[type])))
        {
             ERROR("XCALL stringval set error");
             free(pobj);
             return -1;
        }
       *des = pobj;
       return 0;
    } 
    
    return -1;
}


static int gl20_xcall_CommandParam_set(VehicleParam_CommandParam *des, int type)
{  
    VehicleParam_CommandParam *pobj = des;   

    if (pobj)
    {
        if (gl20_VehicleParam_CommandParam_set(pobj,
            VehicleParam_ServiceId_X_CALL,
            VehicleParam_CommandType_TRIGGER_UPSTEAM,
            0))
        {
            ERROR("gl20 xcall CommandParam set error");
            return -1;
        }
    
        if(xcall_VehicleParam_Parameter_set(&pobj->parameters,type))
        {
            ERROR("gl20 VehicleParam_Parameter_set error");
            return -1;
        }  
        pobj->parameters_count = 1;
    }   
    return 0;
}



static int gl20_xcall_data_set(uint8_t *buf, int type)
{
    int ret = 0;
    VehicleParam *xcall_vehicleParam = &Xcall_VehicleParam;
    memset((void*)xcall_vehicleParam, 0, sizeof(VehicleParam));
    
	 if (xcall_vehicleParam)
    {
        /* commandParam */
        if(gl20_xcall_CommandParam_set(&xcall_vehicleParam->commandParam,type))
        {
            ERROR( "xcall xcall_CommandParam_set set error");
            return -1;
        }
        
        /* basicParam */
        xcall_vehicleParam->basicParam.vehicleType = VehicleParam_VehicleType_COMMERCIAL_CAR;
        xcall_vehicleParam->basicParam.IsEV = 1;
        xcall_vehicleParam->has_basicParam = 1;

        if(gl20_VehicleParam_temStatus_set(&xcall_vehicleParam->temStatus))
        {
            ERROR( "xcall VehicleParam temStatus set error");
            return -1;
        }
        xcall_vehicleParam->has_temStatus = 1;

        if(gl20_VehicleParam_oemmsd_set(&xcall_vehicleParam->msd))
        {
            ERROR( "xcall VehicleParam msd set error");
            ret =  -1;
            goto exit;
        }
        xcall_vehicleParam->has_msd = 1;
        ret = gl20_pb_encode_vehicleparam(buf, PACK_XCALL_DATA_LEN_MAX,xcall_vehicleParam);
	}
    
exit:
   gl20_xcall_release(&xcall_vehicleParam->commandParam); //释放内存
   return ret;	
}


static int gl20_xcall_set_pack(gl20_t *gl20, int type)
{
    uint16_t len;
    char sequenceId[20] = {0};
    MainParam *xcall_MainParam = &Xcall_MainParam;

    memset(xcall_MainParam, 0, sizeof(MainParam));
    gl20_data_get_sequenceId(sequenceId, sizeof(sequenceId));

    gl20_pb_set_mainparam_basic(VehicleParamT, sequenceId, xcall_MainParam);
    gl20_pb_set_mainparam_oem(xcall_MainParam);
    
    if(gl20_xcall_data_set(xcall_info.buff, type))
    {
        ERROR("gl20 pb_xcall_transmit_data_set set error");
        return -1;
    }
    
    /*Main打包*/
    len = sizeof(gl20->msg.buf_main);
    
    if(gl20_pb_encode(xcall_info.buff, gl20->msg.buf_main, &len,xcall_MainParam)){
        ERROR("main encode error");
        return -1;
    }

    return len;

}


int gl20_xcall_report(gl20_t *gl20)
{
    char pubtopic[200] = {0};
    int res = 0,type =0;
    unsigned time, msec;

    if(!xcall_info.rptflag)
    {
        return 0;
    }

    type = xcall_info.type;

    if (xcall_info.rpttimes == 0 || time_ms64() - xcall_info.rpttimes > GL20_XCALL_RPT_INTV * 1000)
    {
        xcall_info.rpttimes = time_ms64();
        res = gl20_xcall_set_pack(gl20 ,type);
        if(res < 0)
        {
            ERROR("gl20 xcall_set_pack error");
            xcall_info.rptflag = 0;
            return 1;
        }
        
        rtc_gettime(&time, &msec);
        INFOR("xcall_pack rpt_time : %04u-%02u-%02u  %02u:%02u:%02u", \
                                                  RTC_YEAR(time) + 2000, \
                                                  RTC_MON(time), \
                                                  RTC_DAY(time), \
                                                  RTC_HOUR(time), \
                                                  RTC_MIN(time), \
                                                  RTC_SEC(time));
    //  if (datAckStat == DAT_ACK)
        {
            DDUMP( "GL20 xcall report>>>>>>>>>>>>>up>>>>>>>>>>>>>>>",gl20->msg.buf_main,res);
            DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
            strcpy(pubtopic, "mqtt/server/topic/x_call");
            gl20->state.seq = gl20_get_packid();
            /*mqtt发布*/
            res = gl20_Mqtt_Publish(pubtopic,gl20->msg.buf_main, res, 1,gl20->state.seq);
            if (res == 0)
            {
                gl20->state.wait = VehicleParam_ServiceId_X_CALL;
                gl20->state.waittime = time_ms64();
                xcall_info.rptflag = 0;
                DEBUG( "search report socket send sucess");
            }
            else
            {
                ERROR( "socket send error, reset protocol");
                //return -1;
            }
        }
    }
    return res;
}

/* set suspend shell CMD */
static int
shcmd_gl20_xcall_set(unsigned argc, const char **argv)
{
     uint16_t type;
     sh_print("set xcall cmd\n");
     if (argc != 1)
     {
         sh_leave(-1, " argument number (%u) fail\n",argc);
     }
     
     if (sscanf(argv[0], "%hu", &type) != 1)
     {
         sh_leave(-2, "Invalid argument '%s'\n", argv[0]);
     }
     xcall_info.rpttimes = 0;
     xcall_info.rptflag = 1;
     xcall_info.type = type;
     sh_print("xcall_type = %d\n",xcall_info.type);
     sh_leave(0);
}
DECLARE_SHCMD(gl20_xcall_set,
        "set xcall",
        "Usage:xcall type\n"
        "<gl20 xcall\n");
