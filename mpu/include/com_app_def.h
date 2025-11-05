
/****************************************************************
file:         com_app_def.h
description:  the header file of tbox para definition
date:         2016/11/17
author        liuzhongwen
****************************************************************/

#ifndef __COM_APP_DEF_H__
#define __COM_APP_DEF_H__

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
#include <memory.h>
#include <stdbool.h>
#include <fcntl.h>
#include <pthread.h>
#include "mid_def.h"
#include "log_038.h"
#include "pwdg.h"
#include "shell_api.h"
#include "init_038.h"
#include "protocol_038.h"

// L5_INCLUDES
#include "init.h"
#include "task.h"
#include "dbc.h"
#include "log.h"
#include "gl20_ConfigCode.h"
#include "ModuleGNSSClientImpl.h"
#include "ModulePMClientImpl.h"
#include "param.h"
#include "app_version.h"
#include "icurl_api.h"
#include "rtc.h"

#define COM_APP_VER_LEN            (32)

#define CUSTOM_EXTENSION_MAJOR_VER    0x07  // protocol major version number of the user-defined communication protocol
#define CUSTOM_EXTENSION_MINOR_VER    0x04  // custom protocol revision number

#define CAN_BUS_DATA_OR_LC_DATA_MAJOR_VER     (CUSTOM_EXTENSION_MAJOR_VER * 10 + CUSTOM_EXTENSION_MINOR_VER)        //example : 6.2  report 60(0x3C)  
#define CAN_BUS_DATA_OR_LC_DATA_MINOR_VER     0x00                                                              //example : 6.2  report 2

#ifdef FOTON_BIGDATA
#ifdef FOTON_AUTO_REG 
#define COM_APP_MAIN_VER           "MPU_T106FT_AL5001[A_01]"
#else
#define COM_APP_MAIN_VER           "MPU_T106FT_UL5001[A_01]"
#endif
#else
#ifdef FOTON_AUTO_REG 
#define COM_APP_MAIN_VER           "MPU_T106FT_AL5001[A_01]"
#else
#define COM_APP_MAIN_VER           "MPU_T106FT_UL5001[A_01]"
#endif

#endif

#define REAL_TIME_INFO_UPDATE_PRO_VER           8

#define COM_APP_SYS_VER            (COM_APP_MAIN_VER "\\" __DATE__ "\\" __TIME__)



#define COM_APP_MAX_PATH_LEN       (256)

#define COM_APP_UPG_PROXY_NAME     "com_app_upg_proxy"
#define COM_APP_UPG_CTL_NAME       "com_app_upg_manager"

#define COM_APP_SHELL_CMD_NAME     "com_app_shell_cmd"
#define COM_APP_SHELL_CTL_NAME     "com_app_shell_manager"

#define COM_APP_IMAGE              "tbox_app.bin"
#define COM_SCRIPT                 "script.sh"
#define COM_APPL_IMAGE             "appl.bin"
#define COM_MCU_APP                "mcu_app.bin"
#define COM_MCU_BOOT               "mcu_boot.bin"
#define COM_FW_UPDATE              "update.zip"

#define COM_MCU_VER                "mcu_ver.dat"
#define COM_PKG_VER                "pkg_ver.dat"
#define COM_PKG_FILE               "TerminalUpdates.pkg"
#define COM_PKG_FILE_BAK           "TerminalUpdates.bak"


#define COM_FW_EX_VER_FILE         "/intest.ver"
#define COM_APP_STATUS_FILE        "status.conf"
#define COM_APP_STARTUP_FILE       "shm_tbox_start_up"

#define COM_APP_PRE_DIR            "/usrapp/previous"
#define COM_APP_CUR_DIR            "/usrapp/current"
#define COM_DATA_CUR_DIR           "/usrdata/current"

#define COM_USRDATA_DIR            "/usrdata"
#define COM_APP_DATA_DIR           "/usrdata/dev"
#define COM_APP_UPG_DIR            "/usrdata/upgrade"
#define COM_APP_PKG_DIR            "/usrdata/pkg"
#define COM_APP_UPLOAD_DIR         "/usrdata/upload"  /* if emmc is used, this dir is not used */
#define COM_APP_LOG_DIR            "/usrdata/log"     /* if emmc is used, this dir is not used */

#define COM_APP_PRE_IMAGE_DIR      COM_APP_PRE_DIR  "/data/image"
#define COM_APP_PRE_CFG_DIR        COM_APP_PRE_DIR  "/data/cfg"
#define COM_APP_PRE_DBC_DIR        COM_APP_PRE_DIR  "/data/dbc"
#define COM_APP_PRE_DATA_DIR       COM_APP_PRE_DIR  "/data/usrdata"

#define COM_APP_CUR_IMAGE_DIR      COM_APP_CUR_DIR  "/data/image"
#define COM_APP_CUR_CFG_DIR        COM_APP_CUR_DIR  "/data/cfg"
#define COM_APP_CUR_DBC_DIR        COM_APP_CUR_DIR  "/data/dbc"
#define COM_APP_CUR_DATA_DIR       COM_APP_DATA_DIR "/data/usrdata"

#define COM_DATA_CUR_IMAGE_DIR     COM_DATA_CUR_DIR "/data/image"
#define COM_DATA_CUR_CFG_DIR       COM_DATA_CUR_DIR "/data/cfg"
#define COM_DATA_CUR_DBC_DIR       COM_DATA_CUR_DIR "/data/dbc"
#define COM_DATA_CUR_DATA_DIR      COM_DATA_CUR_DIR "/data/usrdata"

#define COM_APP_UPG_IMAGE_DIR      COM_APP_UPG_DIR  "/data/image"
#define COM_APP_UPG_FW_DIR         COM_APP_UPG_DIR  "/data/fw"

#define COM_SDCARD_DIR             "/mnt/sdcard"

#define COM_LOG_DIR               COM_SDCARD_DIR"/tbox_log/"

#ifdef FOTON_AUTO_REG 
#define COM_BAK_CFG_DIR           COM_SDCARD_DIR"/cfg/"
#endif

#define COM_NULL_DIR 			   ""

void L5_check_version(void);
#define UnixSec_20000101         946656000l

#ifdef FUNC_CAR_38
#define COM_APP_PKG_DIR             COM_SDCARD_DIR"/pkg"
#define COM_APP_UPG_FW_ALL_DIR      COM_SDCARD_DIR"/fwupgrade"
#define COM_FW_UPDATE              "update.zip"
#define COM_PKG_FILE               "TerminalUpdates.pkg"
#define UPG_FPATH      COM_APP_PKG_DIR"/"COM_PKG_FILE
#define UPG_FW_FPATH   "/usrdata/"COM_FW_UPDATE
#endif

#define COM_LOG_DIR                COM_SDCARD_DIR"/tbox_log/"
#define COM_LOG_GZ_DIR             COM_SDCARD_DIR"/logupload"

#endif
