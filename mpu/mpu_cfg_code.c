#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <dirent.h>
#include <sys/types.h>
#include "shell.h"
#include "param.h"
#include "systime.h"
#include "rtc.h"
#include "gl20_carlock.h"
#include "gl20_rmtctl.h"
#include "VehicleParam.pb.h"
#include "MainParam.pb.h"
#include "gl_fun_config.h"
#include "gl20_ConfigCode.h"
#include "dbc.h"
#include "ble_key.h"
#include "log.h"
#include <errno.h>

//#define DBC_PATH            "/oemapp/current/data/dbc/"
#define DBC_PATH            "/usrdata/current/data/image/"
#define DBC_DBG_PATH        "/usrdata/current/data/dbc/"
#define DBC_DBG_FILEL5      "/usrdata/current/data/dbc/L5_0X32_FT_192_96_24_250_V1.5.15_X.dbc"
#define DBC_DBG_FILEP4      "/usrdata/current/data/dbc/P4_0X33_FT_192_96_24_250_V1.5.15_X.dbc"
#define PATH_HARD_TYPE_P4   "/mnt/sdcard/hardtypep4"
#define DBG_TAG_FILE        "/usrdata/current/data/image/debugmode.ini"
#define FUNCTION_CONFIG_STR_LEN16 (16)


static char configbyte_sync_success = 0;
static char vincode_sync_success = 0;
static char chargevol_sync_success = 0;
static char intechargvol_sync_success = 0;
static char eskcode_sync_success = 0;
static char msidn_sync_success = 0;
static char configbyte_sync_count = 0;
static char configbyte_sync_count_back = 0;

#define VINCODE_STRING_LEN  17
#define ESKCODE_STRING_LEN  16
#define DBC_PATHLEN         256

static char funconfig_str[FUNCTION_CONFIG_STR_LEN+1] = {0};

#define RECHARGE_VOL_12V (124)
#define RECHARGE_VOL_24V (230)


#define INTECHARG_VOL_12V (124)
#define INTECHARG_VOL_24V (247)

#define isDigit(c)             (((c) <= '9' && (c) >= '0') ? (1) : (0))

uint8_t hex2dec(char hex)
{
    if (isDigit(hex)) {
        return (hex - '0');
    }
    if (hex >= 'a' && hex <= 'f') {
        return (hex - 'a' + 10);
    }
    if (hex >= 'A' && hex <= 'F') {
        return (hex - 'A' + 10);
    }

    return 0;
}

int str2hex(char *input, int input_len, unsigned char *output, int max_len)
{
    int             i = 0;
    uint8_t         ch0, ch1;

    if (input_len % 2 != 0) {
        return -1;
    }

    while (i < input_len / 2 && i < max_len) {
        ch0 = hex2dec((char)input[2 * i]);
        ch1 = hex2dec((char)input[2 * i + 1]);
        output[i] = (ch0 << 4 | ch1);
        i++;
    }
    return i;
}


int hex2str(unsigned   char *input, int input_len, char *output, int max_len)
{
    int  i = 0, j = 0;


    if (input_len % 2 != 0) {
        return 0;
    }

    if(max_len <= input_len *2 ){
        return 0;
    }
    
    for( i = 0 ;i < input_len ; i++ ){
       j = 2 *i;
   	   sprintf(output+j,  "%X", input[i]& 0XF0);
	   sprintf(output+(j+1),"%X", input[i]& 0X0F);
    }

    return i;
}



static int funconfig_set_dbc(unsigned dbg)
{
    struct dirent *file;
    DIR *dir;
    char tarPath[DBC_PATHLEN] = {0};
    char dbcDir[DBC_PATHLEN] = {0};
    static char dbcPath[DBC_PATHLEN] = {0};
    char cfg_flag = 0;
    memset(dbcDir,0,sizeof(dbcDir));
    if(access(DBG_TAG_FILE, F_OK) == 0){
        if(access(PATH_HARD_TYPE_P4, F_OK) == 0){
            if(access(DBC_DBG_FILEP4, F_OK) == 0){
                strcpy(dbcDir,DBC_DBG_PATH);
                cfg_flag = 1;
            }
        }else if(access(DBC_DBG_FILEL5, F_OK) == 0){
            strcpy(dbcDir,DBC_DBG_PATH);
            cfg_flag = 1;
        }
    }
    if(cfg_flag == 0){
        strcpy(dbcDir,DBC_PATH);    
    }

    if ((dir = opendir(dbcDir)) == NULL)
    {
        if (dbg)ERROR("Fail to open dir, error:%s, path;%s", strerror(errno), dbcDir);
        else INIT_FAIL("Fail to open dir, error:%s, path;%s", strerror(errno), dbcDir);
        return -1;
    }

    char dbc_path[128] = {0};
    if(get_config_veh_func_info(VEH_FUNC_INFO_CFGFILENAME,dbc_path,sizeof(dbc_path)))
    {
         if (dbg)ERROR("Fail get  dir");
        else INIT_FAIL("Fail get  dir");
        return -2;
    }

    while ((file = readdir(dir)) != NULL)
    {
        if (strcmp(file->d_name, ".") == 0 || strcmp(file->d_name, "..") == 0)
        {
            continue;
        }

        /* 普通文件 */        
		if (DT_REG == file->d_type)
        {
            /* 判断为FSCK文件 */        
			if (strstr(file->d_name, dbc_path))
            {
                strcpy(tarPath, dbcDir);
                strcat(tarPath, file->d_name);
                if (dbg)INFOR("dbc file \"%s\"", tarPath);
                else INIT_INFO( "dbc file \"%s\"", tarPath);
                break;
            }
        }
    }

    if(tarPath[strlen(dbcDir)] && (strncmp(dbcPath,tarPath,DBC_PATHLEN)))
    {
        memset(dbcPath,0,DBC_PATHLEN);
        strncpy(dbcPath,tarPath,DBC_PATHLEN);
        if( param_set_by_id_string(PARA_CFG_DBC_PATH,tarPath,1))
        {
            if (dbg)ERROR("set DBC path error %s", tarPath);
            else INIT_FAIL("set DBC path error %s", tarPath);
        }
        else
        {
            if (dbg)INFOR("set DBC path OK %s", tarPath);
            else INIT_INFO("set DBC path OK %s", tarPath);
            
            if (!param_get_by_id_string(PARA_CFG_DBC_PATH, tarPath, sizeof(tarPath)))
            {
                INIT_INFO("get DBC path OK %s", tarPath);
            }
            else INIT_INFO("get DBC path fail ");
        }
    }
    closedir(dir);
    return 0;
}



static int funconfig_set_rechrvol_and_intechargvol(uint32_t *rechrvol, uint32_t *intechargvol, uint8_t *voltype)
{
    static uint32_t recharge_vol = RECHARGE_VOL_12V; //默认使用12V系统
    static uint32_t intecharg_vol = INTECHARG_VOL_12V; //默认使用12V系统
    static uint8_t  sysvol_type = 0;

    /*取得系统电压类型配置*/
 	sysvol_type = get_funconfig_value(FUNC_SYS_VOLTAGE);
	/*系统电压类型配置发生变化，需要重新配置低电压报警阈值*/
    if(*voltype && (sysvol_type != *voltype))
    {
        *voltype = sysvol_type;
		*rechrvol = 0;
        *intechargvol = 0;
    }

    if(sysvol_type ==  SYS_VOLTAGE_12V)
    {
        recharge_vol = RECHARGE_VOL_12V;         // (12.4v)
        intecharg_vol = INTECHARG_VOL_12V;      // (12.4v)
    }
    else if(sysvol_type ==  SYS_VOLTAGE_24V)
    {
        recharge_vol = RECHARGE_VOL_24V;         // (23.0v)
        intecharg_vol = INTECHARG_VOL_24V;      // (24.7v)
    }
	
    if(!*rechrvol)   //检查是否重新配置低电压报警阈值
    { 
        *rechrvol = recharge_vol;
        #ifdef GL_PARAM
		param_set_by_id_u64(PARA_CFG_GL20_RECHARGE_VOLVAL, recharge_vol, 1);
        #endif
        Synchronize_messages_rechargevol(); 
    	INFOR("recharge_vol set value is :%d\n",recharge_vol);
    }

    if(!*intechargvol)   //检查是否重新配置智能补电阈值
    { 
        *intechargvol = intecharg_vol;
        #ifdef GL_PARAM
		param_set_by_id_u64(PARA_CFG_GL20_INTECHARG_VOLVAL, intecharg_vol, 1);
        #endif
        Synchronize_messages_intechargvol(); 
    	INFOR("intecharg_vol set value is :%d\n",intecharg_vol);
    }
    
    return 0;
}

void configbyte_change_sync(void)
{
    configbyte_sync_count++;
    //INFOR("configbyte_sync_count=%d",configbyte_sync_count);
}

static int  configbyte_synconce_proc(gl20_prot_t *prot)
{
    uint8_t function_data_hex[FUNCTION_CONFIG_HEX_LEN+1] = {0};
    char function_data_str[FUNCTION_CONFIG_STR_LEN+1] = {0};
	uint8_t saveflag = 0;

    if(prot == NULL)
    {
    	return -1;
    }

    if(configbyte_sync_success == SYNC_HEXCHGE)
    {
        memset(function_data_str,0, sizeof(function_data_str));
        if(funconfig_data_get(HEX_TYPE, function_data_hex, sizeof(function_data_hex))) //获取16进制配置字内容
        {
            ERROR("Fail funconfig_data_get_hextype ");
            return -1; 
        }
        /*16进制数据转成字符串格式内容*/
        if(!hex2str(function_data_hex,FUNCTION_CONFIG_HEX_LEN,function_data_str,FUNCTION_CONFIG_STR_LEN+1))
        {
            ERROR("Fail function_data hex2str ");
            return -1; 
        }	
		saveflag = 1;
    }
    else if(configbyte_sync_success == SYNC_STRCHGE)
    {
     	memset(function_data_str,0, sizeof(function_data_str));
        if(funconfig_data_get(STR_TYPE, (uint8_t*)function_data_str, sizeof(function_data_str))) //获取16进制配置字内容
        {
            ERROR("Fail funconfig_data_get_hextype ");
            return -1; 
        }
        saveflag = 1;
    }
	else if(configbyte_sync_success ==  SYNC_PARCHGE)
	{
		memset(function_data_str,0, sizeof(function_data_str));
        char *config_str = prot->config_byte; /*取出内容*/
		uint8_t config_len = strlen(prot->config_byte);
		if(config_len == FUNCTION_CONFIG_STR_LEN || config_len == FUNCTION_CONFIG_STR_LEN16)
		{
			memcpy(function_data_str,config_str,config_len);	 //更新内容
		}
	}
	
    /*配置字配置生效接口*/
	ConfigCode_Init(function_data_str); 	
	
	ERROR("synctype: %d, function_data_str: %s",configbyte_sync_success, function_data_str);

    /*检查参数是否需要保存*/
	if(saveflag) 
	{
		memset(prot->config_byte, 0,sizeof(prot->config_byte));
		memcpy(prot->config_byte,function_data_str,FUNCTION_CONFIG_STR_LEN);
		if(param_set_by_id_string(PARA_CFG_ID_CONFIG_BYTE, function_data_str, 1)){
			ERROR("Fail to set PARA_CFG_ID_CONFIG_BYTE");
		} 
		else {
			INFOR("set onfigbyte ok");
		}
	}
	
	configbyte_sync_success = SYNC_INIT;
    return 0;
}




//同步配置字 
static int Synchronize_configbyte_mcu(void )
{
     int ret = 0;
     char configbuf[64] = {0};
     uint8_t function_hex[FUNCTION_CONFIG_HEX_LEN+1] = {0};
	 static uint8_t sysvol_type_last = 0;
	 static uint8_t vehicl_type_last = 0;
	 uint8_t vehicl_type = 0;
	 static uint8_t dbcset = 0;
     gl20_prot_t *prot_t = gl20_get_prot_ptr(); /*取出内容*/

    if(configbyte_sync_count_back != configbyte_sync_count){
        INFOR("configbyte_sync_count_back=%d to %d",configbyte_sync_count_back,configbyte_sync_count); 
        configbyte_sync_count_back = configbyte_sync_count;
        if (param_get_by_id_string(PARA_CFG_ID_CONFIG_BYTE,configbuf, sizeof(configbuf) - 1))
        {
            ERROR("syn Fail to get config_byte configfile"); 
            return -1;
        }
        str2hex(configbuf,sizeof(configbuf),function_hex,FUNCTION_CONFIG_HEX_LEN);
        IDUMP("funconfig_data_change",function_hex,FUNCTION_CONFIG_HEX_LEN);
        ret = gl20_xpc_send_msg(MPU_CMD_CFG, function_hex, FUNCTION_CONFIG_HEX_LEN);
        if(ret)
        {
            ERROR("configByte_sync_mcu error\n");
            return -1;
        }
    }
     if(configbyte_sync_success == SYNC_OK)
     {
	 	return 0;	//不需要同步
     }
     else if(configbyte_sync_success > SYNC_OK)
     {
		/*获取配置字更新之前系统电压、车型配置*/
		sysvol_type_last =  get_funconfig_value(FUNC_SYS_VOLTAGE);
		vehicl_type_last =  get_funconfig_value(FUNC_VEHICLE_TYPE);
		configbyte_synconce_proc(prot_t);
		return 0;  //此次不需要同步
     }

    if(funconfig_data_get(STR_TYPE, (uint8_t *)prot_t->config_byte, sizeof(prot_t->config_byte)))  //paramcb_gl20par TODO
    {
        ERROR("get config_byte string failed %02X-%02X\n",prot_t->config_byte[0],prot_t->config_byte[1]);
        return -1; 
    }

    INFOR("get config_byte string :%02X-%02X\n",prot_t->config_byte[0],prot_t->config_byte[1]);
    if(!prot_t->config_byte[0] || ((strlen(prot_t->config_byte) != FUNCTION_CONFIG_STR_LEN) && (strlen(prot_t->config_byte) != FUNCTION_CONFIG_HEX_LEN8*2)  ))
    {
        ERROR("config_byte is incorrect:%d byte0=%X len=%d\n",configbyte_sync_success,prot_t->config_byte[0],strlen(prot_t->config_byte));
        return -1;
    }

    vehicl_type =	get_funconfig_value(FUNC_VEHICLE_TYPE);

    if(vehicl_type_last && (vehicl_type_last != vehicl_type))
    {
        vehicl_type_last =  vehicl_type;
        dbcset = 0;
        ERROR("vehicl_type is change!\n");
    }
    
    //重新适配DBC
    if(!dbcset)
    {
        dbcset = 1;
        funconfig_set_dbc(1);  
    }
    
    //重新适配低电压报警阈值与智能补电阈值
    funconfig_set_rechrvol_and_intechargvol(&prot_t->recharge_vol,&prot_t->intecharg_vol, &sysvol_type_last);
    
    //获取16进制配置字内容并同步至MCU
    if(funconfig_data_get(HEX_TYPE, function_hex, sizeof(function_hex)))  //获取16进制配置字内容
    {
        ERROR("get config_byte hex failed\n");
        return -1; 
    }
    IDUMP("funconfig_data_HEX",function_hex,FUNCTION_CONFIG_HEX_LEN);
    ret = gl20_xpc_send_msg(MPU_CMD_CFG, function_hex, FUNCTION_CONFIG_HEX_LEN);
    if(ret)
    {
        ERROR("configByte_sync_mcu error\n");
        return -1;
    }
    
    configbyte_sync_success = SYNC_OK;
    INFOR("configByte_sync_mcu OK, configByte: %s\n", prot_t->config_byte);

    return 0;
} 


//同步VIN
static int Synchronize_vincode_mcu(void )
{
     int ret = 0;
     static char vin[VINCODE_STRING_LEN+1] = {0};

     if(vincode_sync_success)
     {
         return 0;
     }
     
     gl20_prot_t *prot_t = gl20_get_prot_ptr(); /*取出内容*/
     if(!prot_t->vin[0] || strlen(prot_t->vin)!= VINCODE_STRING_LEN)
     {
         ERROR("vin is invaild\n");
         return -1;
     }

     if(strncmp(vin,prot_t->vin,VINCODE_STRING_LEN)) //检查VIN内容
     {
         strcpy(vin,prot_t->vin); //同步成功才更新
         vin[VINCODE_STRING_LEN] = '\0';
         //return 0;
     }
 
     ret = gl20_xpc_send_msg(MPU_CMD_VIN, (uint8_t*)vin, VINCODE_STRING_LEN);
     if(ret)
     {
         ERROR("configByte_sync_mcu error\n");
         return -1;
     }
    
     vincode_sync_success = 1;
     INFOR("vincode_sync_mcu OK,vin: %s\n", vin);
     return 0;
} 



//同步补电电压
static int Synchronize_rechargevol_mcu(void )
{
     int ret = 0;
     static uint32_t rechrge_vol = 0;

     if(chargevol_sync_success)
     {
         return 0;
     }
     
    //  rechrge_vol =  gl20_get_Lowvol_threshold();

     if(!rechrge_vol)
     {
        return 0;
     }

     ret = gl20_xpc_send_msg(MPU_CHARG_VOL_SET, (uint8_t*)&rechrge_vol, sizeof(rechrge_vol));
     if(ret)
     {
         ERROR("rechargevol_sync_mcu error\n");
         return -1;
     }
    
     chargevol_sync_success = 1;
     INFOR("chargevol_sync_mcu OK,recharge_vol: %d mv\n", rechrge_vol);
     return 0;
} 

//同步智能补电阈值
static int Synchronize_intechargvol_mcu(void )
{
     int ret = 0;
     static uint32_t intechargvol_vol = 0;

     if(intechargvol_sync_success)
     {
         return 0;
     }
     
    //  intechargvol_vol =  gl20_get_intechargvol_threshold();

     if(!intechargvol_vol)
     {
        return 0;
     }

     ret = gl20_xpc_send_msg(MPU_INTECHARG_VOL_SET, (uint8_t*)&intechargvol_vol, sizeof(intechargvol_vol));
     if(ret)
     {
         ERROR("intechargvol_sync_mcu error\n");
         return -1;
     }
    
     intechargvol_sync_success = 1;
     INFOR("intechargvol_sync_mcu OK,intechargvol_vol: %d mv\n", intechargvol_vol);
     return 0;
} 


//同步esk码
static int Synchronize_eskcode_mcu(void )
{
     int ret = 0;
     static uint8_t eskcode[ESKCODE_STRING_LEN+1];
     gl20_prot_t *prot_t = gl20_get_prot_ptr(); /*取出内容*/

     if(eskcode_sync_success)
     {
         return 0;
     }

     if(!prot_t->eskcode[0] || strlen(prot_t->eskcode)!= ESKCODE_STRING_LEN*2)
     {
         ERROR("eskcode is invaild\n");
         return -1;
     }

     memset(eskcode, 0x0, sizeof(eskcode));
     str2hex((char*)prot_t->eskcode,ESKCODE_STRING_LEN*2, eskcode, ESKCODE_STRING_LEN+1);

     IDUMP("ESKCODE",eskcode,ESKCODE_STRING_LEN);
     ret = gl20_xpc_send_msg(MPU_SK128_SET, eskcode, ESKCODE_STRING_LEN);
     if(ret)
     {
         ERROR("eskcode_sync_mcu error\n");
         return -1;
     }
    
     eskcode_sync_success = 1;
     INFOR("eskcode_sync_mcu OK\n");
     return 0;
} 

//同步tel num PARA_CFG_SIM_MSISDN
static int Synchronize_msisdn_mcu(void )
{
     int ret = 0;
     static char msisdn[64] = {0};
     if(msidn_sync_success)
     {
         return 0;
     }

    if(param_get_by_id_string(PARA_CFG_SIM_MSISDN,msisdn,sizeof(msisdn)))
    {
        ERROR("Fail to get msisdn");
    }   

     if(strlen(msisdn) > 14)
     {
         ERROR("msisdn is invaild\n");
         return -1;
     }

     INFOR("msisdn:%s",msisdn);
     ret = gl20_xpc_send_msg(MPU_CMD_MSISDN, (unsigned char*)msisdn, 14);
     if(ret)
     {
         ERROR("msisdn_sync_mcu error\n");
         return -1;
     }
    
     msidn_sync_success = 1;
     INFOR("msisdn_sync_mcu OK\n");
     return 0;
} 


void Synchronize_messages_configbyte(void )
{
    configbyte_sync_success = 0;
    INFOR("Synchronize_messages configbyte\n");
}

void Synchronize_messages_configbyte_once(uint8_t synctype)             
{
    configbyte_sync_success = synctype;
    INFOR("Synchronize_messages synctype once: %d\n",synctype);
}

void Synchronize_messages_vincode(void )
{
    vincode_sync_success = 0;
    INFOR("Synchronize_messages vin\n");
}

void Synchronize_messages_intechargvol(void )
{
    intechargvol_sync_success = 0;
    INFOR("Synchronize_messages rechargevol\n");
}

void Synchronize_messages_rechargevol(void )
{
    chargevol_sync_success = 0;
    INFOR("Synchronize_messages rechargevol\n");
}


void Synchronize_messages_eskcode(void )
{
    eskcode_sync_success = 0;
    INFOR("Synchronize_messages eskcode\n");
}



void Synchronize_messages_reset(void )
{
    Synchronize_messages_configbyte();
    Synchronize_messages_vincode();
#if 0
    Synchronize_messages_rechargevol();
    Synchronize_messages_intechargvol();
    Synchronize_messages_eskcode();
    msidn_sync_success = 0;
#endif
    INFOR("Synchronize_messages reset\n");
}


void Synchronize_messages_proc(void )
{
    Synchronize_configbyte_mcu();
    //Synchronize_vincode_mcu();  //TBD
#if 0
    Synchronize_rechargevol_mcu();
    Synchronize_intechargvol_mcu();
    Synchronize_eskcode_mcu();
    Synchronize_left_lock_mcu();
    Synchronize_proximity_unlock_mcu();
    Synchronize_msisdn_mcu();
#endif
}



static int init_ConfigCode(void)
{
    configbyte_sync_success = 0;
    memset(funconfig_str, 0x0, sizeof(funconfig_str));
    if(param_get_by_id_string(PARA_CFG_ID_CONFIG_BYTE,funconfig_str,sizeof(funconfig_str) - 1))
    {
        INIT_WARN("Fail to get config_byte from configfile");
        return -1;
    }
    else 
    {
        ConfigCode_Init(funconfig_str);  //设置配置字
    }
    
    INIT_INFO("config_byte:%s", funconfig_str);
    
    funconfig_set_dbc(0); 
    
    return 0;
}
DECLARE_INIT(ConfigCode);


/* set suspend shell CMD */

static int
shcmd_gl20_dbc_test(unsigned argc, const char **argv)
{
     sh_print("set dbc\n");
     funconfig_set_dbc(1);
     sh_print("funconfig_set_dbc");
     sh_leave(0);
}
DECLARE_SHCMD(gl20_dbc_test,
        "set dbc",
        "Usage:suspend\n"
        "<dbc set\n");

