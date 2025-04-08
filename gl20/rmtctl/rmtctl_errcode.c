#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "gl20_prot.h"
#include "rmtctl_errcode.h"


rmtctl_fail_code rmtctl_fail_code_TAB[RMTCTL_FAIL_MAX] =
{

   /*MCU*/
   {RMTCTL_FAIL_No_fai_reason,               0,          "NULL"},
   {RMTCTL_FAIL_Wrong_Command,               2009,       "Wrong command\0"},
   {RMTCTL_FAIL_Wrong_Param,                 2082,       "parameters invalid\0" },
   {RMTCTL_FAIL_PEPS_TimeOut,                2049,       "Remote control Timeout\0"},
   {RMTCTL_FAIL_PEPS_Fail,                   2029,       "Telematic authentication failure\r\n"}, 
   {RMTCTL_FAIL_PEPS_Response_Fail,          2041,       "PEPS not learnt\0"},
   {RMTCTL_FAIL_PEPS_CMD_Proging,            2041,       "PEPS not learnt\0"},
   {RMTCTL_FAIL_CMD_PROG_Fail,               2081,       "remote control failed\0" }, 
   {RMTCTL_FAIL_PowerMode_Fail,              2013,       "Vehicle Engine mode error\0"},
   {RMTCTL_FAIL_DrvDoor_No_Lock,             2014,       "Any door opened\0"}, 
   {RMTCTL_FAIL_Door_No_Lock,                2018,       "Any door not locked\0"},
   {RMTCTL_FAIL_RemoteMode_Fail,             2012,       "Transition to normal power mode\0"},
   {RMTCTL_FAIL_CMD_PROG_TimeOut,            2046,       "No response from vechile\0"},

   /*MPU*/
   {RMTCTL_FAIL_RemoteCTRL_DISENABLE,        2044,       "Remote control not enabled\0"},
   {RMTCTL_FAIL_SUBFUNCTION_DISEABLE,        2050,       "Remote control subfunction not enabled\0"},
   {RMTCTL_FAIL_RemoteCTRL_NOT_SETABLE,      2051,       "TeleOption not set\0 "},
   {RMTCTL_FAIL_MULTIPLE_COMMAND_RECEIVED,   2011,       "Multiple command received\0"},
   {RMTCTL_FAIL_COMMUNICATION_ERROR,         2042,       "Communication error\0"},
   {RMTCTL_FAIL_SIGN_VERIFICCATION_ERROR,    2454,       "Remote control command verification failed\0"},
   
   /*MCU*/
   {RMTCTL_FAIL_Engine_Off_Fail,             2151,       "RMT engine off fail\0"},
   {RMTCTL_FAIL_Engine_No_run,               2028,       "RMT Engine No run\0"},
   {RMTCTL_FAIL_CMD_PROG_CLOSE,              2080,       "RMT CMD CLOSE\0"},
};




