
#ifndef EXCAN_FILE_H
#define EXCAN_FILE_H

#include "gl20_prot.h"


#define listFileNumMax     10
#define listFileNumMax_ms     100 //gl30使用
#define RtExDataMaxSize    1024 * 1024 * 100   //实时扩展数据文件大小阈值 100M
#define ExFileMaxSize      1024 * 1024 * 150   //实时压缩路径大小 150M


#define RtExDataSyncSize   1024 * 1024 * 2     //实时扩展数据文件同步大小


#define EX_CACHE_PATH           "/mnt/sdcard/excache/"
#define RT_EX_CACHE_PATH        "/mnt/sdcard/excache_rt/"    //实时扩展文件存放路径
#define RT_EX_ZIP_PATH          "/mnt/sdcard/excache_zip/"   //实时扩展压缩存放路径

/*文件夹路径*/
#define EX_CONFIG_BK_PATH      "/usrdata/current/data/exconfig/"


enum exData_upstate{
    exData_up_idle   = 0,       //空闲
    exData_up_ing    = 1,       //上传中
    exData_up_Stop    = 2       //停止
};

enum exData_zipstate{
    exData_zip_idle   = 0,       //空闲
    exData_zip_ing    = 1,       //上传中
    exData_zip_Stop    = 2       //停止
};

enum exFile_type{
    TSP_FILE_T  = 1,       //文件类型
    TSP_DIR_T,       	   //文件夹类型
};

extern int rwcan_open_file(char *f_path, FILE **fp_p);
extern int VehicleParam_Exfile_cfg(gl20_t *gl20);
extern int locExFile_cfgResp(gl20_t *gl20);
extern int set_excan_file_path(char *path);
extern char *get_excan_file_name(void);
extern int exfile_zip_proc(void);




#endif //EXCAN_FILE_H
