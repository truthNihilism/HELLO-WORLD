#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <pthread.h>
#include "error.h"
#include "init.h"
#include "gl20_data.h"
#include "gl20_prot.h"
#include "status.h"
#include "rtc.h"
#include "list.h"
#include "can.h"
#include "commonapi/ModulePMClientImpl.h"


/* GEELY POWER STATUS DATA type */
#define PACK_POWERST_DATA_LEN_MAX 256
#define GL20_POWER_REPORT_MAX   20
#define GL20_POWERSTRPTTIME     (200) //ms


typedef struct
{
    uint8_t  data[PACK_POWERST_DATA_LEN_MAX];
    uint32_t len;
    uint64_t timestamp;
    list_t *list;
    list_t  link;
} gl20_powerst_pack_t;



typedef enum 
{
    P_POWER_NORMAL = 0, /* 正常工作 */
	P_POWER_STANDY = 1,
	P_POWER_SLEEPOLL = 2,
	P_POWER_OFF =3,
}TSP_POWER_STATUS_T;



static list_t     gl20_powerst_free_lst;
static list_t     gl20_powerst_real_lst;


static pthread_mutex_t gl20_powerst_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define GL20_POWERST_LOCK()          pthread_mutex_lock(&gl20_powerst_datmtx)
#define GL20_POWERST_UNLOCK()        pthread_mutex_unlock(&gl20_powerst_datmtx)


static  MainParam Powerst_MainParam = MainParam_init_default;
static  VehicleParam Powerst_VehicleParam = VehicleParam_init_zero;
gl20_powerst_pack_t gl20_Powerst_mem[GL20_POWER_REPORT_MAX];
static uint8_t powerst_buf[PACK_POWERST_DATA_LEN_MAX] = {0};

static uint8_t gl20_powerst = P_POWER_OFF;


int gl20_powerst_data_init(void)
{
	uint8_t i;
    list_init(&gl20_powerst_free_lst);
    list_init(&gl20_powerst_real_lst);
    pthread_mutex_init(&gl20_powerst_datmtx, NULL);

    for (i = 0; i < GL20_POWER_REPORT_MAX; i++)
    {
        list_add_tail(&gl20_powerst_free_lst, &gl20_Powerst_mem[i].link);
    }
    return 0;
}


uint8_t  get_gl20_powerst(void)
{
     return gl20_powerst;
}




void gl20_data_powerst_put_send(gl20_powerst_pack_t *pack)
{
    GL20_POWERST_LOCK();
    list_add_head(&gl20_powerst_free_lst, &pack->link);
    GL20_POWERST_UNLOCK();
}

void gl20_data_powerst_put_back(gl20_powerst_pack_t *pack)
{
    GL20_POWERST_LOCK();
    list_add_tail(pack->list, &pack->link);
    GL20_POWERST_UNLOCK();

}

gl20_powerst_pack_t *gl20_powerst_get_pack(void)
{
    list_t *node;

    GL20_POWERST_LOCK();
    node = list_get_head(&gl20_powerst_real_lst);
    GL20_POWERST_UNLOCK();

    return node == NULL ? NULL : list_entry(node, gl20_powerst_pack_t, link);
}



int gl20_powerst_report(gl20_t *gl20)
{
    gl20_powerst_pack_t *rpt;
    size_t plsz = 0;

    if (gl20->state.wait)
    {
        return -1;
    }
    
    if ((rpt = gl20_powerst_get_pack()) != NULL)
    {
        int res;
        char pubtopic[98];

        plsz = rpt->len;
        INFOR("gl20 power status data Len: (%d),report time: %s",plsz,RTC_STR(rpt->timestamp));
        DDUMP("POWER STATUS>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", rpt->data, plsz);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");
        gl20->state.seq = gl20_get_packid();

        /*mqtt发布*/
        strcpy(pubtopic, "mqtt/server/topic/power_status");
        res = gl20_Mqtt_Publish( pubtopic,rpt->data, plsz, 1,gl20->state.seq);
        
        if(res){
            ERROR("Mqtt_Publish powerst error,res(%d)",res);
            gl20_data_powerst_put_back(rpt);
            return -1;
        }
        else{
            INFOR("socket send sucess");
            gl20_data_powerst_put_send(rpt);
			gl20->state.wait = VehicleParam_ServiceId_POWER_STATUS;
            gl20->state.waittime = time_ms64();
        }
    }

    return 0;
}


static int gl20_powerst_transmit_data_set(uint8_t *buf)
{    
    VehicleParam *vehiclepobj = &Powerst_VehicleParam;
    int ret = -1;
    /* vehicle 结构打包 */
    if (vehiclepobj)
    {
		memset(vehiclepobj, 0, sizeof(VehicleParam));

		if(gl20_VehicleParam_CommandParam_set(&vehiclepobj->commandParam,
			VehicleParam_ServiceId_POWER_STATUS,
			VehicleParam_CommandType_TRIGGER_UPSTEAM,
			0))
        {
            ERROR("gl20 powerst transmitData CommandParam set error");
            return -1;
        }

		/* temStatus */
		if (gl20_VehicleParam_temStatus_set(&vehiclepobj->temStatus))
		{
			ERROR( "geelypb VehicleParam temStatus set error");
			return -1;
		}
		vehiclepobj->has_temStatus = 1;

		/* TransmitData 结构打包 */
		ret = gl20_pb_encode_vehicleparam(buf,PACK_POWERST_DATA_LEN_MAX,vehiclepobj);
    }

	return ret;

}


static int gl20_powerst_save_all(uint8_t *buf)
{
    MainParam *power_MainParam = &Powerst_MainParam;
    char sequenceId[20] = {0};
   
    memset(power_MainParam, 0, sizeof(MainParam));
    gl20_data_get_sequenceId(sequenceId, sizeof(sequenceId));
    gl20_pb_set_mainparam_basic(VehicleParamT, sequenceId, power_MainParam);

	if(gl20_powerst_transmit_data_set(powerst_buf))
    {        
        ERROR("gl20 powerst transmit_data set error");
        return -1;
    }
    
    /*Main打包*/
    uint16_t i_u16 = PACK_POWERST_DATA_LEN_MAX;
    if(gl20_pb_encode(powerst_buf, buf, &i_u16,power_MainParam)){
        ERROR("main encode error");
        return -1;
    }
	
	return i_u16;
}



static void gl20_powerst_save_realtm(uint64_t uptime)
{
    int res = 0;
    gl20_powerst_pack_t *rpt;
    list_t *node;

    GL20_POWERST_LOCK();
    if ((node = list_get_head(&gl20_powerst_free_lst)) == NULL)
    {
        if ((node = list_get_head(&gl20_powerst_real_lst)) == NULL)
        {
            /* it should not be happened */
            ERROR("BIG ERROR: no buffer to use.");
            while (1);
        }
    }
    
    rpt = list_entry(node, gl20_powerst_pack_t, link);
    res = gl20_powerst_save_all(rpt->data);
    if( res < 0)
    {
        list_add_tail(&gl20_powerst_free_lst, node);
        GL20_POWERST_UNLOCK();
        ERROR(" ERROR:gl20 powerst save realtm is failed.");
        return;
    }
    rpt->len  = res;
    rpt->list = &gl20_powerst_real_lst;
    rpt->timestamp = can_time(uptime);
    list_add_tail(&gl20_powerst_real_lst, node);
    GL20_POWERST_UNLOCK();
}



/*power status*/
int gl20_terminal_powerst_check(gl20_t *_gl20,uint8_t _powerst)
{
	uint64_t cantag;
	static uint8_t powerst = PM_M_POWEROFFIND;
	static const uint8_t powerst_arry[PM_M_REQREBOOT+1] = {P_POWER_NORMAL,P_POWER_NORMAL,
	P_POWER_STANDY,P_POWER_SLEEPOLL,P_POWER_NORMAL,P_POWER_OFF,P_POWER_NORMAL};
	static const char power_status[PM_M_REQREBOOT+1][32] = {
    "PM_INVALID","PM_MS_WKUP","PM_M_REQSLEEP","PM_M_SLEEPIND",
	"PM_M_REQPOWEROFF","PM_M_POWEROFFIND","PM_M_REQREBOOT"};
	_powerst = (_powerst > PM_M_REQREBOOT) ? PM_INVALID :  _powerst;

	if(powerst_arry[powerst] != powerst_arry[_powerst])
	{
		ERROR(" power status has change form: %s to: %s ",power_status[powerst],power_status[_powerst]);
		powerst = _powerst;
		gl20_powerst = powerst_arry[_powerst];
		cantag = get_gl20_cantag();
		gl20_powerst_save_realtm(cantag);
		 _gl20->state.allow_sleep = 0;
		_gl20->state.rpttime = time_ms64() + GL20_POWERSTRPTTIME;/*make usre powerst_data report*/
	}
	return 0;
}

/* set suspend shell CMD */
static int
shcmd_power_status_test(unsigned argc, const char **argv)
{
     sh_print("power_status test\n");
     gl20_powerst_save_realtm(0);
     sh_leave(0);
}

DECLARE_SHCMD(power_status_test,
        "power status",
        "Usage:power status\n"
        "<gl20 power status\n");

