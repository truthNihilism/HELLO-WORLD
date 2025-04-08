/*
 * @Author: your name
 * @Date: 2021-10-14 10:21:32
 * @LastEditTime: 2022-04-12 11:44:37
 * @LastEditors: Please set LastEditors
 * @Description: In User Settings Edit
 * @FilePath: \ft_p203_ota_in_tbox_app_git62020c8_ecm\app\interface\fota\fota_param.h
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <ctype.h>
#include "fota.h"

#define STR_MIN(a, b)   ((a) < (b) ? (a) : ((b)-1))

#define FOTA_PARA_FPATH                         "/usrdata/current/data/fota_para_cfg.xml"
#define FOTA_PARA_FPATH_BKP                     "/usrapp/current/data/fota_para_cfg.xml"
#define FOTA_PARA_XML_FOTA_PARA                 "FOTA_PARA"
#define FOTA_PARA_XML_taskst                    "taskst"
#define FOTA_PARA_XML_hmitype                   "hmitype"
#define FOTA_PARA_XML_upgcnt                    "upgcnt"
#define FOTA_PARA_XML_mp5upgreqcnt              "mp5upgreqcnt"
#define FOTA_PARA_XML_bucket                    "bucket"
#define FOTA_PARA_XML_reqpath                   "reqpath"
#define FOTA_PARA_XML_kucket                    "kucket"
#define FOTA_PARA_XML_tboxid                    "tboxid"
#define FOTA_PARA_XML_pkglocalpath              "pkglocalpath"
#define FOTA_PARA_XML_taskno                    "taskno"
#define FOTA_PARA_XML_chkcode                   "chkcode"
#define FOTA_PARA_XML_sdate                     "sdate"
#define FOTA_PARA_XML_edate                     "edate"
#define FOTA_PARA_XML_cert                      "cert"
#define FOTA_PARA_XML_pkgsz                     "pkgsz"
#define FOTA_PARA_XML_md5                       "md5"
#define FOTA_PARA_XML_ecugroup                  "ecugroup"
#define FOTA_PARA_XML_ecu                       "ecu"
#define FOTA_PARA_XML_ecuname                   "ecuname"
#define FOTA_PARA_XML_ecupartno                 "ecupartno"
#define FOTA_PARA_XML_ecusupply                 "ecusupply"
#define FOTA_PARA_XML_ecuhw                     "ecuhw"
#define FOTA_PARA_XML_ecuswcur                  "ecuswcur"
#define FOTA_PARA_XML_ecuswtar                  "ecuswtar"
#define FOTA_PARA_XML_obsak                     "obsak"
#define FOTA_PARA_XML_obssk                     "obssk"
#define FOTA_PARA_XML_obsask                    "obsask"

typedef struct
{
    char ecuname[64];
    char ecupartno[64];
    char ecusupply[64];
    char ecuhw[64];
    char ecuswcur[64];
    char ecuswtar[64];
} fota_ecu_info_t;

typedef struct
{
    int      taskst;
    int      hmitype;
    // Upgrade times: one initial upgrade and three major cycles
    int      upgcnt;
    // No of upgrade requests when HMI is MP5. No more requests after 3 times. The MP5 can proactively query tasks
    int      mp5upgreqcnt;
    char     bucket[64];
    char     reqpath[256];
    char     kucket[256];
    char     tboxid[128];
    char     pkglocalpath[256];
    char     taskno[64];
    uint32_t chkcode;
    uint32_t sdate;
    uint32_t edate;
    int      cert;
    uint32_t pkgsz;
    char     md5[36];
    uint8_t  ecucnt;
    fota_ecu_info_t ecus[FOTA_MAX_ECU];
    char     obsak[64];
    char     obssk[64];
    char     obsask[64];
} fota_task_info_t;

extern fota_task_info_t fota_task_para;

extern int fota_file_read(const char *path, void *buf, size_t bufsz);
extern void fota_task_para_init(void);
extern int fota_para_sync(fota_task_info_t *para);
extern int fota_para_read(fota_task_info_t *para);
extern void fota_para_read_set(void);
extern void fota_para_recv_save(int show);
