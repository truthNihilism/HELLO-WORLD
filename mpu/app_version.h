#ifndef   __APP_VERSION_H__
#define   __APP_VERSION_H__


#define APP_FW_VERSION_PATH            "/verInfo"


int inst_version_read(char* path,char *ver,unsigned len);
int inst_mpuver_read(char* path,char *ver,unsigned len);
int inst_mcuver_read(char* path,char *ver,unsigned len);
int inst_fwver_read(char* path,char *ver,unsigned len);
int inst_hw_ver_read(char* path,char *ver,unsigned len);
int inst_sw_ver_read(char* path,char *ver,unsigned len);
#endif
