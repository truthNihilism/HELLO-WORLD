/*
 * @Author: Liu Binkui
 * @Date: 2021-11-24 10:07:02
 * @LastEditTime: 2021-11-24 10:26:02
 * @LastEditors: Liu Binkui
 * @Description:
 * @FilePath: \undefinedz:\test\popen_test\popen.c
 * Copyright © 2001-2015 WuHan INTEST Electronic Technology Co.,LTD. All rights reserved
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include "log.h"
#include "com_app_def.h"
#include <pthread.h>
#include "shell_api.h"
#include "pm_api.h"
#include "dev_api.h"
#include "file.h"

#define SET_UPGRADE_PACKAGE_DIR "fotainfo -p "
#define GET_UPGRADE_PACKAGE_DIR "fotainfo --get-package"
#define GET_UPGRADE_ST_CMD "fotainfo --get-stat"
#define GET_ACTIVE_BOOTIMG_ST_CMD "fotainfo --get-activepart"
#define START_UPGRADE_CMD "ab_full_update \"start-full-fota\""
#define CANEL_UP_FAILED_CMD "fotainfo --set-stat  0"
#define SET_AB_PART_TYPE "fotainfo -t 1"
static pthread_t fwu_tid;

/**
 * @brief 执行升级相关命令，获取结果字符串
 *
 * @param cmd 要执行的升级命令
 * @param res_buf 存放命令执行结果字符串
 * @param res_buf_len res_buf长度，必须大于0，具体大小根据要执行的命令的返回结果定
 * @return int >=0:结果字符串长度，<0 错误
 */
int fwupg_cmd_exec(const char *cmd, char *res_buf, int res_buf_len)
{
    FILE *ret_fp = NULL;
    char buf[4096];
    int ret = -1;
    int res_str_len;

    if (NULL == cmd || NULL == res_buf || res_buf_len <= 0) {
        log_e(LOG_DEV, "Para error!");
        return -2;
    }

    memset(buf, 0, sizeof(buf));
    log_e(LOG_DEV, "cmd popen:%s", cmd);
    ret_fp = popen(cmd, "r");
    if (NULL == ret_fp) {
        log_e(LOG_DEV, "Fail to popen:%s", strerror(errno));
        return -3;
    }

    if (fread(buf, 1, sizeof(buf), ret_fp) == 0) {
        if (ferror(ret_fp)) {
            log_e(LOG_DEV, "Read error:%s", strerror(errno));
            ret = -4;
            goto exit0;
        }
        else if (feof(ret_fp)) {
            log_e(LOG_DEV, "Read EOF");
            ret = 0;
            goto exit0;
        }
        else {
            log_e(LOG_DEV, "Unknown error!");
            ret = -5;
            goto exit0;
        }
    }

    log_o(LOG_DEV, "cmd res buf:%s", buf);

    /* res_buf_len最小为1，所以当命令执行返回结果长度为0时，
    拷贝0个字符，不需要做特殊异常处理 */
    res_str_len = strlen(buf);
    if (res_buf_len > res_str_len) {
        strcpy(res_buf, buf);
        ret = res_str_len;
    }
    else {
        strncpy(res_buf, buf, res_buf_len - 1);
        ret = res_buf_len - 1;
    }

exit0:
    pclose(ret_fp);

    return ret;
}

static int fwupg_set_fota_ab_type(void)
{
    char buff[256] = {0};
    int ret = 0;
    if ((ret = fwupg_cmd_exec(SET_AB_PART_TYPE, buff, sizeof(buff))) < 0) {
        log_e(LOG_DEV, "set fota type a/b, ret: %d", ret);
        return -1;
    }
    memset(buff, 0, sizeof(buff));
    if ((ret = fwupg_cmd_exec("fotainfo --get-type", buff, sizeof(buff))) < 0) {
        log_e(LOG_DEV, "get fotainfo --get-type ret: %d", ret);
        return -2;
    }
    log_o(LOG_DEV, "fotaifno --get-type: %s", buff);
    if (strncmp(buff, "FOTA TYPE:AB FOTA (1)", strlen("FOTA TYPE:AB FOTA (1)"))) {
        log_e(LOG_DEV, "set fota type a/b faild");
        return -3;
    }
    return 0;
}

static int fwupg_is_not_backup_state(void)
{
    char buff[256] = {0};
    int ret = 0;
    if ((ret = fwupg_cmd_exec("fotainfo --get-stat", buff, sizeof(buff))) < 0) {
        log_e(LOG_DEV, "fotainfo --get-stat: %d", ret);
        return -1;
    }
    log_o(LOG_DEV, "fotainfo --get-stat: %s", buff);
    if (strncmp(buff, "fotainfo --get-stat", strlen("FOTA STAT:BACKUP (2)")) == 0) {
        log_e(LOG_DEV, "fota is backup, please wait update");
        return -1;
    }

    return 0;
}

/**
 * @brief 获取升级状态
 *
 * @return int
 *      <0，错误
 *      0，"SUCCEED (0)", //初始状态/升级成功状态
        1，"UPDATE (1)",  //正在升级状态
        2，"BACKUP (2)",  //升级完成，进入更新镜像系统状态
        3，"FAILED (3)"   //升级失败状态
 */
int fwupg_get_upst(void)
{
    char buf[4096];
    int res;
    int st = -1;
    char st_str[32];

    if ((res = fwupg_cmd_exec(GET_UPGRADE_ST_CMD, buf, sizeof(buf))) <= 0) {
        log_e(LOG_DEV, "Fail to fwupg_cmd_exec:%d", res);
        return -1;
    }

    log_o(LOG_DEV, "buf:%s", buf);

    // FOTA STAT:SUCCEED (0)
    if (strlen(buf) < 11 || (strncmp(buf, "FOTA STAT:", strlen("FOTA STAT:")) != 0)) {
        log_e(LOG_DEV, "Resault error:%s", buf);
        return -2;
    }

    if (sscanf(buf + 10, "%s (%d)", st_str, &st) != 2) {
        log_e(LOG_DEV, "Fail to get FW upograde status:%s", buf);
        return -3;
    }

    return st;
}

void fwupg_canel_failed_stat(void)
{
    char buf[4096];
    int res;
    log_o(LOG_DEV, "fwupg is failed need clean");

    if ((res = fwupg_cmd_exec(CANEL_UP_FAILED_CMD, buf, sizeof(buf))) <= 0) {
        log_e(LOG_DEV, "Fail to fwupg_cmd_exec:%d", res);
        return;
    }
    return;
}

/**
 * @brief 查询重启后运行的分区
 *
 * @return int
 *      <0，错误
 *      0，"SUCCEED (0)", //A分区
        1，"UPDATE (1)",  //B分区
 */
int fwupg_get_active_bootimg(void)
{
    char buf[4096];
    int res;
    int bootimg_st = -1;
    char rootfs_str[32] = {0};
    char modem_str[32] = {0};
    char bootimg_str[32] = {0};

    if ((res = fwupg_cmd_exec(GET_ACTIVE_BOOTIMG_ST_CMD, buf, sizeof(buf))) <= 0) {
        log_e(LOG_DEV, "Fail to fwupg_cmd_exec:%d", res);
        return -1;
    }

    // log_o(LOG_DEV, "buf:%s\n", buf);

    // FOTA STAT:SUCCEED (0)
    if (strlen(buf) < 39 || (strncmp(buf, "activerootfs:", strlen("activerootfs:")) != 0)) {
        log_e(LOG_DEV, "Resault error:%s", buf);
        return -2;
    }

    if (sscanf(buf, "activerootfs:%s\r\nactivemodem:%s\r\nactivebootimg:%s\r\n", rootfs_str, modem_str, bootimg_str) != 3) {
        log_e(LOG_DEV, "Fail to get FW upograde status:%s", buf);
        return -3;
    }
    log_o(LOG_DEV, "============");
    log_o(LOG_DEV, "activerootfs:%s", rootfs_str);
    log_o(LOG_DEV, "activemodem:%s", modem_str);
    log_o(LOG_DEV, "activebootimg:%s", bootimg_str);
    log_o(LOG_DEV, "============");

    if (strlen(bootimg_str) == 4 && (strncmp(bootimg_str, "boot", strlen("boot")) == 0)) {
        bootimg_st = 0;
    }
    else if (strlen(bootimg_str) == 6 || (strncmp(bootimg_str, "b_boot", strlen("b_boot")) == 0)) {
        bootimg_st = 1;
    }
    else {
        log_e(LOG_DEV, "bootimg_str is error %s", bootimg_str);
        bootimg_st = -1;
    }

    log_o(LOG_DEV, "bootimg_st============%d", bootimg_st);
    return bootimg_st;
}

/**
 * @brief 设置升级包路径
 *
 * @param path 升级包路径，需绝对路径，可以以'/'结束，也可以不带'/'直接以最终文件夹名结束
 * @return int 0,success others,error
 */
int fwupg_set_pac_path(const char *path)
{
    char buf[4096];
    int res;
    char tmp_str[128] = {0};
    memset(buf, 0, sizeof(buf));

    if (NULL == path || strlen(path) == 0) {
        log_e(LOG_DEV, "Para error");
        return -1;
    }

    if (strlen(path) > sizeof(tmp_str) - 16) {
        log_e(LOG_DEV, "Path too long");
        return -2;
    }

    strcat(tmp_str, SET_UPGRADE_PACKAGE_DIR);
    strcat(tmp_str, path);

    /* set path */
    if ((res = fwupg_cmd_exec(tmp_str, buf, sizeof(buf))) < 0) {
        log_e(LOG_DEV, "Fail to exec cmd '%s':%d", tmp_str, res);
        return -3;
    }

    log_o(LOG_DEV, "FW upgrade set:%s", path);

    /* get path and verification */
    if ((res = fwupg_cmd_exec(GET_UPGRADE_PACKAGE_DIR, buf, sizeof(buf))) < 0) {
        log_e(LOG_DEV, "Fail to exec cmd '%s':%d", GET_UPGRADE_PACKAGE_DIR, res);
        return -4;
    }
    log_o(LOG_DEV, "FW upgrade get:%s", buf);

    // package path:/mnt/sdcard/
    tmp_str[0] = '\0';
    strcat(tmp_str, "package path:");
    strcat(tmp_str, path);
    strcat(tmp_str, "\n"); //命令执行结果以'\n'结尾

    if (strcmp(tmp_str, buf)) {
        log_e(LOG_DEV, "Fail to set upgrade package path:%s,%d %s,%d", tmp_str, strlen(tmp_str), buf, strlen(buf));
        return -5;
    }

    return 0;
}
static void *pth_fwu_start(void)
{
    char res_cmd_owner[256];
    memset(res_cmd_owner, '\0', sizeof(res_cmd_owner));
    if (fwupg_cmd_exec("ab_full_update \"start-full-fota\"", res_cmd_owner, 256) < 0) {
        log_e(LOG_DEV, "pth_fwu_start fwupg_cmd_exec failed");
    }
    else {
        log_e(LOG_DEV, "pth_fwu_start is success");
        system("reboot");
    }
    return NULL;
}

/**
 * @brief 启动升级
 *
 * @param path 升级包所在路径，升级包名字必须为update.zip，路径结尾不能带'/'
 * @return int
 *  0 -- 启动升级成功，另一分区刷写成功（如当前运行在A分区，则刷写B分区）
 *  1 -- SCRIPT_ARGUMENT_ERROR (升级程序启动参数错误，兼容code， AB不关注)
    2 -- SDCARD_NOEXIST (未外置flash等存储设备，兼容code， AB不关注)
    3 -- UPDATE_PACKAGE_NOEXIST (未检测到升级包)
    4 -- UNZIPFAILED (解压升级包出错)
    5 -- PARTITIONFLUSHERROR (写数据进flash或ubi卷出错)
    6 -- XMLPARSEERROR (解析升级包xml文件出错)
    7 -- DIFFUBIUNATTACH (UBI挂载失败)
    8 -- NOSPACELEFT (flash空间不足，无法完成升级)
    9 -- FILECHECKFAILED (升级包中升级文件校验不过)
    10 -- BSPATCHFAILED (差分升级，差分文件合成失败)
    11 -- NOTFINDPARTITION (试图升级不存在的分区)
    12 -- UBIVOLUMEERROR （差分升级，试图升级不存在的ubi卷）
    150 -- 升级包不存在
    151 -- 设置升级包路径失败
    155 -- upgdate.sh脚本不存在
    -1 -- 传入路径参数错误
    -2 -- 内部创建进程失败

 */
int fwupg_start_upgrade()
{
    int ret = 0;
    #ifdef FUNC_CAR_38
    if (!file_exists(UPG_FW_FPATH)) {
        log_e(LOG_DEV, "file \'%s\' is not exists", UPG_FW_FPATH);
        return -1;
    }else 
    #endif
    {
        if (fwupg_is_not_backup_state()) {
            log_e(LOG_DEV, "fota info is syncing, don't allowed update, ret: %d", ret);
            return -1;
        }
        
        if ((ret = fwupg_set_pac_path(COM_SDCARD_DIR"/FW_update")) != 0) {
            log_e(LOG_DEV, "set pac path failed, ret: %d", ret);
            return -1;
        }
        if ((ret = fwupg_set_fota_ab_type()) != 0) {
            log_e(LOG_DEV, "set fota ab type, ret: %d", ret);
            return -1;
        }
    }
    pthread_attr_t ta;
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);
    ret = pthread_create(&fwu_tid, &ta, (void *)pth_fwu_start, NULL);
    if (ret != 0) {
        log_e(LOG_DEV, "pthread create failed, ret: %d", ret);
        return -1;
    }
    return 0;
}