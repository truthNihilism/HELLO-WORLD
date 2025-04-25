#ifndef __EMMC__H__
#define __EMMC__H__


typedef enum _EMMC_ST_TYPE
{
    EMMC_ST_OK = 0,
    EMMC_ST_NOT_EXIST,
    EMMC_ST_NOT_FORMATED,
    EMMC_ST_MOUNT_POINT_NOT_EXIST,
    EMMC_ST_NOT_MOUNT,
    EMMC_ST_FULL,
    EMMC_ST_UNKNOWN,
    EMMC_ST_MAX,
}EMMC_ST_TYPE;

extern int emmc_st(void);
#endif
