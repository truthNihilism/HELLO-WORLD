#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include <stdbool.h>
#include <sys/types.h>
#include "log.h"
#include "shell.h"
#include "file.h"
#include "dir.h"

#define PATH_HARD_TYPE_P4      "/mnt/sdcard/hardtypep4"

static void remove_trailing_cr(char * line)
{
    int dLen = strlen(line);

    if(strchr(line, '\n'))
    {
        line[dLen - 1] = '\0';
    }

    dLen = strlen(line);
    if(strchr(line, '\r'))
    {
        line[dLen - 1] = '\0';
    }
}

/*****************************************************************************
function:     inst_version_read
description:  build the data file path
input:        const char *path, file path;
output:       
              unsigned int *len, the length of ver;
              unsigned char *ver, version
return:       0 indicates success,
              others indicates failed
*****************************************************************************/
int inst_version_read(char* path,char *ver,unsigned len)
{
	FILE *fp;
	char line[256] = {0};
	unsigned int i = 0;

    if((!ver) || (len < 10)){ERROR("ver is null!");return -1;}
    if(!path){ERROR("path is null!");return -1;}
	if( (access(path,F_OK)) == -1 ){ERROR("file does not exist");return -1;}
    memset(ver,0,len);
	fp = fopen(path , "r");

	if( fp == NULL )
    {
      ERROR("open route file error!!!");
      return -1;
    }
	
	while (fgets(line, sizeof(line), fp))
	{
        i ++;
        INFOR("version info : %s",line);
		if(strncmp(line,"FOTON_L5_",strlen("FOTON_L5_")))
		{
            memset(line,0,sizeof(line));
			continue;
		}

        int ret = sscanf(line,"FOTON_L5_%9s",ver);
        //ERROR("nm_route_para_parse error,line(%u):%s!!!",i,line);
		if(ret != 1)
		{
			ERROR("version parse error,line(%u):%s!!!",i,line);
		}
        else INFOR("version parse OK,line(%u):%s!!!",i,ver);
	}
    
    fclose(fp);
	return 0;
}

int inst_mpuver_read(char* path,char *ver,unsigned len)
{
	FILE *fp;
	char line[256] = {0};
    char *sfx = NULL ;

    if((!ver) || (len < 5)){ERROR("ver is null!");return -1;}
    if(!path){ERROR("path is null!");return -1;}
	if( (access(path,F_OK)) == -1 ){ERROR("file does not exist");return -1;}
    memset(ver,0,len);
	fp = fopen(path , "r");

	if( fp == NULL )
    {
      ERROR("open route file error!!!");
      return -1;
    }
	
	while (fgets(line, sizeof(line), fp))
	{
        INFOR("version info : %s",line);
        if((sfx = strstr(line, "MPU")))
        {
            int dLen = strlen(line);

            if(strchr(line, '\r'))
            {
                dLen--;
            }

            if(strchr(line, '\n'))
            {
                dLen--;
            }
            
            strncpy(ver, line, (dLen > len-1) ? len-1 : dLen);
            break;
        }
        memset(line,0,sizeof(line));
	}
    
    fclose(fp);
	return 0;
}

int inst_mcuver_read(char* path,char *ver,unsigned len)
{
	FILE *fp;
	char line[256] = {0};
    char *sfx = NULL ;

    if((!ver) || (len < 5)){ERROR("ver is null!");return -1;}
    if(!path){ERROR("path is null!");return -1;}
	if( (access(path,F_OK)) == -1 ){ERROR("file does not exist");return -1;}
    memset(ver,0,len);
	fp = fopen(path , "r");

	if( fp == NULL )
    {
      ERROR("open route file error!!!");
      return -1;
    }
	
	while (fgets(line, sizeof(line), fp))
	{
        INFOR("version info : %s",line);
        if((sfx = strstr(line, "MCU")))
        {
            int dLen = strlen(line);

            if(strchr(line, '\r'))
            {
                dLen--;
            }

            if(strchr(line, '\n'))
            {
                dLen--;
            }
            
            strncpy(ver, line, (dLen > len-1) ? len-1 : dLen);
            break;
        }
        memset(line,0,sizeof(line));
	}
    
    fclose(fp);
	return 0;
}

int inst_fwver_read(char* path,char *ver,unsigned len)
{
	FILE *fp;
	char line[256] = {0};
	unsigned int i = 0;
    #define MARK '-'
    unsigned verlen = 0;

    if((!ver) || (len < 5)){ERROR("ver is null!");return -1;}
    if(!path){ERROR("path is null!");return -1;}
	if( (access(path,F_OK)) == -1 ){ERROR("file does not exist");return -1;}
    memset(ver,0,len);
	fp = fopen(path , "r");

	if( fp == NULL )
    {
      ERROR("open route file error!!!");
      return -1;
    }
	
	while (fgets(line, sizeof(line), fp))
	{
        i ++;
        remove_trailing_cr(line);
        
        if(i == 1)
        {   
            if(verlen + strlen(line) > len)
            {
               ERROR("len is over");
               break;
            }
            strcat(ver,line);
            verlen = strlen(ver);
            ver[verlen] = '-';
            INFOR("version info : %s",line);
        }
        else if( i == 2)
        {
            if(verlen + strlen(line) > len)
            {
               ERROR("len is over");
               break;
            }
            strcat(ver,line);
            verlen = strlen(ver);
            ver[verlen] = '-';
            INFOR("version info : %s",line);
        }
        else if(i == 3)
        {
            if(verlen + strlen(line) > len)
            {
               ERROR("len is over");
               break;
            }
            strcat(ver,line);
            INFOR("version info : %s",line);
        }
        memset(line,0,sizeof(line));
	}
    
    fclose(fp);
	return 0;
}

int inst_hw_ver_read(char* path,char *ver,unsigned len)
{
	FILE *fp;
	char line[256] = {0};
    char *sfx = NULL ;
    char *hwtag = NULL;
    if((!ver) || (len < 17)){ERROR("ver is null!");return -1;}
    if(!path){ERROR("path is null!");return -1;}
	if( (access(path,F_OK)) == -1 ){ERROR("file does not exist");return -1;}
    memset(ver,0,len);
	fp = fopen(path , "r");

	if( fp == NULL )
    {
      ERROR("open route file error!!!");
      return -1;
    }
    if (access(PATH_HARD_TYPE_P4, F_OK) == 0){
        hwtag = "P4HW";
    }else{
        hwtag = "L5HW";
    }
	while (fgets(line, sizeof(line), fp))
	{
        INFOR("version info : %s",line);
        if((sfx = strstr(line, hwtag)))
        {
            int dLen = strlen(line);

            if(strchr(line, '\r'))
            {
                dLen--;
            }

            if(strchr(line, '\n'))
            {
                dLen--;
            }
            
            strncpy(ver, line, (dLen > len-1) ? len-1 : dLen);
            break;
        }
        memset(line,0,sizeof(line));
	}
    
    fclose(fp);
	return 0;
}

int inst_sw_ver_read(char* path,char *ver,unsigned len)
{
	FILE *fp;
	char line[256] = {0};
    char *sfx = NULL ;
    char *swtag = NULL;
    if((!ver) || (len < 17)){ERROR("ver is null!");return -1;}
    if(!path){ERROR("path is null!");return -1;}
	if( (access(path,F_OK)) == -1 ){ERROR("file does not exist");return -1;}
    memset(ver,0,len);
	fp = fopen(path , "r");

	if( fp == NULL )
    {
      ERROR("open route file error!!!");
      return -1;
    }
    if (access(PATH_HARD_TYPE_P4, F_OK) == 0){
        swtag = "P4SW";
    }else{
        swtag = "L5SW";
    }
	while (fgets(line, sizeof(line), fp))
	{
        INFOR("version info : %s",line);
        if((sfx = strstr(line, swtag)))
        {
            int dLen = strlen(line);

            if(strchr(line, '\r'))
            {
                dLen--;
            }

            if(strchr(line, '\n'))
            {
                dLen--;
            }
            
            strncpy(ver, line, (dLen > len-1) ? len-1 : dLen);
            break;
        }
        memset(line,0,sizeof(line));
	}
    
    fclose(fp);
	return 0;
}


static int shcmd_FWversion(unsigned argc, const char **argv)
{
    char ver[10];
    if (argc != 1)
    {
        sh_leave(-1, "Invalid argument '%u'\n", argc);
    }

    if (strlen(argv[0]) > 256)
    {
        sh_leave(-2, "path length can't over 256 charactores\n");
    }

    if(!inst_version_read((char*)argv[0],ver,sizeof(ver)))
    {
        sh_print( "INST MPU VERSION: %s\n",ver);
    }
	sh_leave(0);

    return 0; 
}

DECLARE_SHCMD(FWversion,
    "get app version",
    "Usage: version\n");


