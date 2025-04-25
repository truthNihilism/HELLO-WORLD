 #include <stdio.h>
 #include <stdlib.h>
 #include <string.h>
#include <time.h>
#include <pthread.h>
 #include "error.h"
 #include "gl20_data.h"
 #include "shell.h"
#include "global.h"
#include "dbc.h"
#include "task.h"
#include "ble_key.h"

#define ST_RMT_ONLINE_TIMEOUTS     (60*1000)

static pthread_mutex_t gl20_status_datmtx = PTHREAD_MUTEX_INITIALIZER;
static uint8_t location_report_en = 0; 
#define GL20_STATUS_DAT_LOCK()          pthread_mutex_lock(&gl20_status_datmtx)
#define GL20_STATUS_DAT_UNLOCK()        pthread_mutex_unlock(&gl20_status_datmtx)

/*TBOX供电电压值 mv*/
uint32_t get_workvol_vol(void)
{
   uint32_t vol = 0;
   vol = gl20_get_mcustat(MCU_STAT_WORK_VOL);
   return vol;
}


/*ON线状态*/
uint8_t get_kl15_st(void)  
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_IGN);
   return st;
}

/*ACC线状态*/
uint8_t get_acc_st(void)  
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_ACC);
   return st;
}

/*kl30状态*/
uint8_t get_kl30_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_KL30_ST);
   return st;
}

/*供电电压高状态*/
uint8_t get_overvoltage_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_OVERVOL);
   return st;
}

/*供电电压低状态*/
uint8_t get_lowvoltage_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_LOWVOL);
   return st;
}


/*can1 busoff状态*/
uint8_t get_can1busoff_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_CAN1_BUSOFF);
   return st;
}

/*can2 busoff状态*/
uint8_t get_can2busoff_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_CAN2_BUSOFF);
   return st;
}

/*can3 busoff状态*/
uint8_t get_can3busoff_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_CAN3_BUSOFF);
   return st;
}

/*batt 内置电池状态*/
uint8_t get_batt_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_BATT_STAT);
   return st;
}

/*batt 内置电池电压值*/
uint32_t get_batt_vol(void)
{
   uint32_t vol = 0;
   vol = gl20_get_mcustat(MCU_STAT_BATT_VOL);
   return vol;
}

/*CAN网关状态*/
uint8_t get_cannm_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_NM_STATE);
   return st;
}

/*CAN1状态*/
uint8_t get_can1_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_CAN1_ST);
   return st;
}

/*CAN2状态*/
uint8_t get_can2_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_CAN2_ST);
   return st;
}

/*CAN3状态*/
uint8_t get_can3_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_CAN3_ST);
   return st;
}

/*唤醒源状态*/
uint8_t get_wakesrc_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_STAT_WAKESRC);
   return st;
}

/*gps天线状态*/
uint8_t get_gpsant_st(void)
{
   uint8_t status = 0;
   if(param_get_by_id_u8(PARA_CFG_GPS_ANT_ST, &status))
   {
      ERROR("Fail to gps_ant");
   }
   return status;
}
/*锁车认证结果状态*/
uint8_t get_carlock_result_st(void)
{
   uint8_t st = 0;
   st = gl20_get_mcustat(MCU_CARLOCK_RST);
   return st;
}
/*gps模块状态*/
uint8_t get_gps_modle_st(void)
{
   uint8_t status = 0;
   if(param_get_by_id_u8(PARA_CFG_GPS_MODLE_ST, &status))
   {
      ERROR("Fail to gps_modle");
   }

   return status;
}

/*1.0平台、G6平台在线状态*/
uint8_t get_rmt_online_st(void)
{
   uint8_t online_st = 0;
   uint8_t gl10_online = 0;
   uint8_t g6_online = 0;
   static uint64_t online_times = 0;
   if(param_get_by_id_u8(PARA_CFG_GL10_ONLINE_ST, &gl10_online))
   {
      ERROR("Fail to gl10_online");
   }

   if(param_get_by_id_u8(PARA_CFG_G6_ONLINE_ST, &g6_online))
   {
      ERROR("Fail to g6_online");
   }

   if(gl10_online || g6_online)
   {
        online_times = time_ms64(); //更新在线时间
   }

   if(time_ms64()- online_times <= ST_RMT_ONLINE_TIMEOUTS)
   {
       online_st = 1;
   }

   return online_st;
}


/*SIM卡状态*/
uint8_t get_sim_st(void)
{
   uint8_t status = 0;
   if(param_get_by_id_u8(PARA_CFG_SIM_ST, &status))
   {
      ERROR("Fail to sim_st");
   }
   return status;
}

uint8_t get_location_report_en(void)
{
   return location_report_en;
}

int get_times_str(uint64_t tm, char* tm_str, uint8_t strlen)
{
    if(strlen < 20)
    {
        return -1;
    }
    char time_str[20] = {0};
    struct tm *local_time;
    time_t dptime = tm/1000 + 28800;
    local_time = gmtime(&dptime);
    memset(tm_str,0,strlen);
    strftime(time_str, sizeof(time_str),"%Y-%m-%d %H:%M:%S", local_time);
    strcpy(tm_str,time_str);
    return 0;
}


int gl20_xcall_dtmf_str(unsigned val,char *dtmf)
{
    switch(val)
    {
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
            dtmf[0] = 0x30 + val;
        break;
        case 0x0A:
           dtmf[0] = 0x30;
        break;
        case 0x0B:
           dtmf[0] = '*';
        break;
        case 0x0C:
           dtmf[0] = '#';
        break;
        case 0:
        dtmf[0] = 0;
        break;
       default: return -1;
    }

    return 0;
}

void can_set_veh_status(gl20_info_t *gl20inf,unsigned sig,uint64_t curr_val)
{
   uint8_t tmp = 0;
   switch (sig)
         {
             case SIGID_VEH_DHU_ECALL_EVENT:
               {
                  if(!param_set_by_id_u64(PARAM_CFG_DHU_ECALL_EVENT,(uint64_t)curr_val,1))
                  {
                     INFOR("DHU_ECALL trip:(%ld)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[sig] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("DHU_ECALL triggered(%d) set param is failed!,curr(%ld)",sig,curr_val);
                  }
                  
               }
             break;
            case SIGID_VEH_DHU_BCALL_EVENT:
               {
                  if(!param_set_by_id_u64(PARAM_CFG_DHU_BCALL_EVENT,(uint64_t)curr_val,1))
                  {
                     INFOR("DHU_BCALL trip:(%ld)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[sig] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("DHU_BCALL triggered(%d) set param is failed!,curr(%ld)",sig,curr_val);
                  }
                  
               }
             break;
             case SIGID_VEH_DHU_ICALL_EVENT:
               {
                  if(!param_set_by_id_u64(PARAM_CFG_DHU_ICALL_EVENT,(uint64_t)curr_val,1))
                  {
                     INFOR("DHU_ICALL trip:(%ld)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[sig] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("DHU_ICALL triggered(%d) set param is failed!,curr(%ld)",sig,curr_val);
                  }
               }
             break;
             case SIGID_VEH_ACU_CRASH_EVENT:
               {
                  if(!param_set_by_id_u64(PARAM_CFG_ACU_CRASH_EVENT,(uint64_t)curr_val,1))
                  {
                     INFOR("ACU_CRASH_ECALL trip:(%ld)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[sig] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("ACU_CRASH_ECALL triggered(%d) set param is failed!,curr(%ld)",sig,curr_val);
                  }
               }
             break;
             case SIGID_VEH_PCC_LICENCE_REQ:
               {
                  if(1 == (uint64_t)curr_val)
                  {
                     if(!param_set_by_id_u64(PARAM_CFG_PCC_LICENCE_REQ,(uint64_t)curr_val,1))
                     {
                        INFOR("PCC_LICENCE_REQ trip:(%ld)",curr_val);
                     }
                     else 
                     {
                        GL20_STATUS_DAT_LOCK(); 
                        gl20inf->stat_param.chg[sig] = 1;
                        GL20_STATUS_DAT_UNLOCK(); 
                        ERROR("PCC_LICENCE_REQ triggered(%d) set param is failed!,curr(%ld)",sig,curr_val);
                     }
                  }
               }
             break;
             case SIGID_VEH_XCALL_Dial_REQ:
               {
                  char str[2]={0};
                  if(!gl20_xcall_dtmf_str((uint32_t)curr_val,str))
                  {
                      uint64_t temp =  str[0];
                     if(!param_set_by_id_u64(PARAM_CFG_XCALL_Dial_REQ,temp,1))
                     {
                        INFOR("PARAM_CFG_XCALL_Dial_REQ trip:(%ld),str = %s.",curr_val,str);
                     }
                     else 
                     {
                        GL20_STATUS_DAT_LOCK(); 
                        gl20inf->stat_param.chg[sig] = 1;
                        GL20_STATUS_DAT_UNLOCK(); 
                        ERROR("PARAM_CFG_XCALL_Dial_REQ triggered(%d) set param is failed!,curr(%ld),str = %s.",sig,curr_val,str);
                     }  
                  }
                  
               }
               break;
               case GL20_INFO_LOCATION_SERICES:
               {
                  //DHU:1:off;2:on;TBOX:0:off,1:on
                  if (((1 == (uint64_t)curr_val) || (2 == (uint64_t)curr_val)) && (location_report_en != ((uint64_t)curr_val - 1)))
                     {
                        location_report_en = (uint64_t)curr_val - 1;
                        if (!gl20_xpc_send_msg(MPU_LOCATION_SERICES_EN, &location_report_en, sizeof(location_report_en)))
                        {
                           INFOR("PARA_CFG_LOCATION_SERICES_ST xpc_send success");
                        }
                        else 
                        {
                           gl20inf->stat_param.chg[sig] = 1;
                           ERROR("PARA_CFG_LOCATION_SERICES_ST triggered(%d) xpc_send failed!,curr(%lf)",sig,curr_val);
                        }
                        
                        if (!param_set_by_id_u64(PARA_CFG_LOCATION_SERICES_ST, ((uint64_t)curr_val - 1), 1))
                        {
                           INFOR("PARA_CFG_LOCATION_SERICES_ST trip:(%lf)",curr_val);
                        }
                        else 
                        {
                           GL20_STATUS_DAT_LOCK(); 
                           gl20inf->stat_param.chg[sig] = 1;
                           GL20_STATUS_DAT_UNLOCK(); 
                           ERROR("PARA_CFG_LOCATION_SERICES_ST triggered(%d) set param is failed!,curr(%lf)",sig,curr_val);
                        }
                     }
               }
               break;
               case GL20_INFO_PROXIMITY_UNLOCK: 
               {
                  if (0 == (uint64_t)curr_val)break;
                  param_get_by_id_u8(PARA_CFG_GL20_DIGITALKEY_CONF,&tmp);
                  if ((2 == (uint64_t)curr_val))
                  {
                     tmp = tmp | 0x01;
                  }else {
                     tmp = tmp & 0xfe;
                  }
                  gl20_set_digitalkey_confifg(tmp);
                  if(!param_set_by_id_u64(PARA_CFG_GL20_DIGITALKEY_CONF,(uint64_t)tmp,1))
                  {
                     INFOR("GL20_INFO_PROXIMITY_UNLOCK trip:(%ld)",tmp);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[sig] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("PCC_LICENCE_REQ triggered(%d) set param is failed!,curr(%ld)",sig,curr_val);
                  }
                  
               }
               break;
               case GL20_INFO_LEFT_LOCK: 
               {
                  if (0 == (uint64_t)curr_val)break;
                  param_get_by_id_u8(PARA_CFG_GL20_DIGITALKEY_CONF,&tmp);
                  if ((2 == (uint64_t)curr_val))
                  {
                     tmp = tmp | 0x02;
                  }else {
                     tmp = tmp & 0xfd;
                  }
                  gl20_set_digitalkey_confifg(tmp);
                  if (!param_set_by_id_u64(PARA_CFG_GL20_DIGITALKEY_CONF, (uint64_t)tmp, 1))
                  {
                     INFOR("PCC_LICENCE_REQ trip:(%ld)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[sig] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("PCC_LICENCE_REQ triggered(%d) set param is failed!,curr(%ld)",sig,curr_val);
                  }
               }
             break;
   }
}

void can_data_inf_updata(gl20_info_t *gl20inf,int arg1)
{
   int i = 0;
   double curr_val,last_val; 
   const dbcsig_t* dbcSig;
   if(!gl20inf)return;
   dbcSig = dbc_getsig((int)arg1);
   if(!dbcSig)return;
   GL20_STATUS_DAT_LOCK(); 
   if (dbc_tstflag((int)arg1, DBC_FLAG(gl20_mcustatus), 0))
   {
      curr_val = dbcSig->hold_val;
      last_val = dbcSig->last_val;
     if (gl20inf->mcustat.info[MCU_BLE_M_RSSI] == (int)arg1 ||
         gl20inf->mcustat.info[MCU_BLE_S1_RSSI] == (int)arg1 ||
         gl20inf->mcustat.info[MCU_BLE_S2_RSSI] == (int)arg1)
      {
         
      }
      else if(gl20inf->mcustat.info[MCU_STAT_WORK_VOL] == (int)arg1)
      {
         double diff = (curr_val - last_val);
         
         if((diff > 500) || (diff < -500))
         {
            INFOR("kl30 volt(%lf),last(%lf), diff :%lf",curr_val,last_val,diff);
            gl20inf->mcustat.chg[MCU_STAT_WORK_VOL]  = 1;
            gl20inf->mcustat.value[MCU_STAT_WORK_VOL] = curr_val;
         }
      }
      else if(gl20inf->mcustat.info[MCU_STAT_BATT_VOL] == (int)arg1)
      {
         double diff = (curr_val - last_val);
         
         if((diff > 100) || (diff < -100))
         {
            INFOR("tbox battary volt(%lf),last(%lf), diff :%lf",curr_val,last_val,diff);
            gl20inf->mcustat.chg[MCU_STAT_BATT_VOL]  = 1;
            gl20inf->mcustat.value[MCU_STAT_BATT_VOL] = curr_val;
         }
      }
      else if(gl20inf->mcustat.info[MCU_STAT_BATT_TEMP] == (int)arg1)
      {
         double diff = (curr_val - last_val);
         
         if((diff > 1) || (diff < -1))
         {
            INFOR("tbox battary temp(%lf),last(%lf), diff :%lf",curr_val,last_val,diff);
            gl20inf->mcustat.chg[MCU_STAT_BATT_TEMP]  = 1;
            gl20inf->mcustat.value[MCU_STAT_BATT_TEMP] = curr_val;
         }
     }
      else if(gl20inf->mcustat.info[MCU_GPS_ANT_STS] == (int)arg1)
      {
         double diff = (curr_val - last_val);
         
         //if((diff > 1) || (diff < -1))
         {
            INFOR("tbox GPS_ANT temp(%lf),last(%lf), diff :%lf",curr_val,last_val,diff);
            gl20inf->mcustat.chg[MCU_GPS_ANT_STS]  = 1;
            gl20inf->mcustat.value[MCU_GPS_ANT_STS] = curr_val;
            

         }
      }
      else
      {
         for(i = 0; i < MCU_STAT_MAX;i++ )
         {
            if(gl20inf->mcustat.info[i] == (int)arg1)
            {
               gl20inf->mcustat.chg[i]  = 1;
               gl20inf->mcustat.value[i] = curr_val;
               INFOR("usr event triggered(%d,%u),curr(%lf),last(%lf) ",(int)arg1,i,dbcSig->curr_val ,dbcSig->last_val);
            }
         }
      }
   }
   else if(dbc_tstflag((int)arg1, DBC_FLAG(gl20_vehstat_param), 0))
   {
      for(i = 0; i < GL20_INFO_VEH_STATUS_PARAM_MAX;i++ )
      {
         if(gl20inf->stat_param.info[i] == (int)arg1)
         {
            //gl20inf->stat_param.chg[i]  = 1;
            gl20inf->stat_param.value[i] = dbcSig->hold_val;
            can_set_veh_status(gl20inf,i,dbcSig->hold_val);
            INFOR("veh event triggered(%d,%u),curr(%lf),last(%lf) ",(int)arg1,i,dbcSig->curr_val ,dbcSig->last_val);
         }
      }
   }

    GL20_STATUS_DAT_UNLOCK(); 
}

static void 
can_data_inf_save_param(gl20_info_t *gl20inf)
{
   int i = 0,flag;
   double curr_val;
   uint8_t tmp = 0;
   if (!gl20inf)return;

   for(i = 0; i < MCU_STAT_MAX;i++ )
   {
      GL20_STATUS_DAT_LOCK(); 
      flag = gl20inf->mcustat.chg[i];
      curr_val = gl20inf->mcustat.value[i];
      gl20inf->mcustat.chg[i] = 0;
      GL20_STATUS_DAT_UNLOCK(); 

      if(flag)
      {
         if(!param_set_by_id_u64(PARAM_CFG_ON + (i - MCU_STAT_IGN),(uint64_t)curr_val,1))
         {
            INFOR("mcu event triggered(%d),curr(%lf)",i,curr_val);
         }
         else 
         {
            GL20_STATUS_DAT_LOCK(); 
            gl20inf->mcustat.chg[i] = 1;
            GL20_STATUS_DAT_UNLOCK(); 
            ERROR("mcu event triggered(%d) set param is failed!,curr(%lf)",i,curr_val);
         }
      }
   }
    
   for(i = 0; i < GL20_INFO_VEH_STATUS_PARAM_MAX;i++ )
   {
      GL20_STATUS_DAT_LOCK(); 
      flag = gl20inf->stat_param.chg[i];
      curr_val = gl20inf->stat_param.value[i];
      gl20inf->stat_param.chg[i] = 0;
      GL20_STATUS_DAT_UNLOCK();

      if(flag)
      {
         switch(i)
         {
             case SIGID_VEH_DHU_ECALL_EVENT:
               {
                  if(!param_set_by_id_u64(PARAM_CFG_DHU_ECALL_EVENT,(uint64_t)curr_val,1))
                  {
                     INFOR("DHU_ECALL trip:(%lf)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[i] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("DHU_ECALL triggered(%d) set param is failed!,curr(%lf)",i,curr_val);
                  }
                  
               }
             break;
            case SIGID_VEH_DHU_BCALL_EVENT:
               {
                  if(!param_set_by_id_u64(PARAM_CFG_DHU_BCALL_EVENT,(uint64_t)curr_val,1))
                  {
                     INFOR("DHU_BCALL trip:(%lf)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[i] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("DHU_BCALL triggered(%d) set param is failed!,curr(%lf)",i,curr_val);
                  }
                  
               }
             break;
             case SIGID_VEH_DHU_ICALL_EVENT:
               {
                  if(!param_set_by_id_u64(PARAM_CFG_DHU_ICALL_EVENT,(uint64_t)curr_val,1))
                  {
                     INFOR("DHU_ICALL trip:(%lf)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[i] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("DHU_ICALL triggered(%d) set param is failed!,curr(%lf)",i,curr_val);
                  }
               }
             break;
             case SIGID_VEH_ACU_CRASH_EVENT:
               {
                  if(!param_set_by_id_u64(PARAM_CFG_ACU_CRASH_EVENT,(uint64_t)curr_val,1))
                  {
                     INFOR("ACU_CRASH_ECALL trip:(%lf)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[i] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("ACU_CRASH_ECALL triggered(%d) set param is failed!,curr(%lf)",i,curr_val);
                  }
               }
             break;
             case SIGID_VEH_PCC_LICENCE_REQ:
               {
                  if(1 == (uint64_t)curr_val)
                  {
                     if(!param_set_by_id_u64(PARAM_CFG_PCC_LICENCE_REQ,(uint64_t)curr_val,1))
                     {
                        INFOR("PCC_LICENCE_REQ trip:(%lf)",curr_val);
                     }
                     else 
                     {
                        GL20_STATUS_DAT_LOCK(); 
                        gl20inf->stat_param.chg[i] = 1;
                        GL20_STATUS_DAT_UNLOCK(); 
                        ERROR("PCC_LICENCE_REQ triggered(%d) set param is failed!,curr(%lf)",i,curr_val);
                     }
                  }
               }
             break;
             case SIGID_VEH_XCALL_Dial_REQ:
               {
                  char str[2]={0};
                  if(!gl20_xcall_dtmf_str((uint32_t)curr_val,str))
                  {
                      uint64_t temp =  str[0];
                     if(!param_set_by_id_u64(PARAM_CFG_XCALL_Dial_REQ,temp,1))
                     {
                        INFOR("PARAM_CFG_XCALL_Dial_REQ trip:(%lf),str = %s.",curr_val,str);
                     }
                     else 
                     {
                        GL20_STATUS_DAT_LOCK(); 
                        gl20inf->stat_param.chg[i] = 1;
                        GL20_STATUS_DAT_UNLOCK(); 
                        ERROR("PARAM_CFG_XCALL_Dial_REQ triggered(%d) set param is failed!,curr(%lf),str = %s.",i,curr_val,str);
                     }  
                  }
                  
               }
               break;
               case GL20_INFO_LOCATION_SERICES:
               {
                  //DHU:1:off;2:on;TBOX:0:off,1:on
                     if (((1 == (uint64_t)curr_val) || (2 == (uint64_t)curr_val)) && (location_report_en != ((uint64_t)curr_val - 1)))
                     {
                        location_report_en = (uint64_t)curr_val - 1;

                        if (!gl20_xpc_send_msg(MPU_LOCATION_SERICES_EN, &location_report_en, sizeof(location_report_en)))
                        {
                           INFOR("PARA_CFG_LOCATION_SERICES_ST xpc_send success");
                        }
                        else 
                        {
                           gl20inf->stat_param.chg[i] = 1;
                           ERROR("PARA_CFG_LOCATION_SERICES_ST triggered(%d) xpc_send failed!,curr(%lf)",i,curr_val);
                        }

                        if (!param_set_by_id_u64(PARA_CFG_LOCATION_SERICES_ST, ((uint64_t)curr_val - 1), 1))
                        {
                           INFOR("PARA_CFG_LOCATION_SERICES_ST trip:(%lf)",curr_val);
                        }
                        else 
                        {
                           GL20_STATUS_DAT_LOCK(); 
                           gl20inf->stat_param.chg[i] = 1;
                           GL20_STATUS_DAT_UNLOCK(); 
                           ERROR("PARA_CFG_LOCATION_SERICES_ST triggered(%d) set param is failed!,curr(%lf)",i,curr_val);
                        }
                     }
               }
               break;
               case GL20_INFO_PROXIMITY_UNLOCK: 
               {
                  if((2 == (uint64_t)curr_val)){
                     param_get_by_id_u8(PARA_CFG_GL20_DIGITALKEY_CONF,&tmp);
                     tmp = tmp | 0x01;
                  }else {
                     tmp = tmp & 0xfe;
                  }

                  if(!param_set_by_id_u64(PARA_CFG_GL20_DIGITALKEY_CONF,(uint64_t)tmp,1))
                  {
                     INFOR("GL20_INFO_PROXIMITY_UNLOCK trip:(%ld)",tmp);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[i] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("PCC_LICENCE_REQ triggered(%d) set param is failed!,curr(%ld)",i,curr_val);
                  }
                  
               }
               break;
               case GL20_INFO_LEFT_LOCK: 
               {
                  if((2 == (uint64_t)curr_val)){
                     param_get_by_id_u8(PARA_CFG_GL20_DIGITALKEY_CONF,&tmp);
                     tmp = tmp | 0x02;
                  }else {
                     tmp = tmp & 0xfd;
                  }
                  if(!param_set_by_id_u64(PARA_CFG_GL20_DIGITALKEY_CONF,(uint64_t)tmp,1))
                  {
                     INFOR("PCC_LICENCE_REQ trip:(%ld)",curr_val);
                  }
                  else 
                  {
                     GL20_STATUS_DAT_LOCK(); 
                     gl20inf->stat_param.chg[i] = 1;
                     GL20_STATUS_DAT_UNLOCK(); 
                     ERROR("PCC_LICENCE_REQ triggered(%d) set param is failed!,curr(%ld)",i,curr_val);
                  }
               }
               default:
             ERROR("unknow event triggered(%d).",i);
             break;

         }
      }
      
   }
}

static void task_VEH_STATUS_MGR(void)
{
   param_set_by_id_u64(PARAM_CFG_DHU_ECALL_EVENT, 0, 1);
    param_set_by_id_u64(PARAM_CFG_DHU_BCALL_EVENT,0,1);
    param_set_by_id_u64(PARAM_CFG_DHU_ICALL_EVENT,0,1);
    param_set_by_id_u64(PARAM_CFG_ACU_CRASH_EVENT,0,1);
    param_set_by_id_u64(PARAM_CFG_XCALL_Dial_REQ, 0, 1);
    uint64_t temp = 0;
    if (param_get_by_id_u64(PARA_CFG_LOCATION_SERICES_ST, &temp))
       INFOR("Fail to get  port from PARA_CFG_LOCATION_SERICES_ST ");
    location_report_en = temp;
    gl20_xpc_send_msg(MPU_LOCATION_SERICES_EN, &location_report_en, sizeof(location_report_en));
    while (1)
    {
         task_sleep(100);
         can_data_inf_save_param(get_gl20_info());
    }
}

DECLARE_TASK(VEH_STATUS_MGR, TASK_TYPE_EXTERN);


