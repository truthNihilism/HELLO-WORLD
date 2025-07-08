
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>
#include "dir.h"
#include "file.h"
#include "dev_api.h"
#include "diag.h"
#include "pm_api.h"
#include "drivebehave.h"

static int store_inited;
static int store_state;

static int emmc_exist(void)
{
    FILE * file;
    char   pBuf[256] = {0};
    
    file = popen(" df | grep \"/mnt/sdcard\"", "r");
    if (!file)
    {
        log_e(LOG_DRB, "df failed , error:%s", strerror(errno));
        return 0;
    }

    memset(pBuf, 0, sizeof(pBuf));
    fread(pBuf, 1, sizeof(pBuf), file);
    pclose(file);

    if(strstr(pBuf, "/mnt/sdcard"))
    {
        //log_o(LOG_DRB, " emmc.state, found media sdcard");
        return 1;
    }
    else
    {
        return 0;
    }
}

static DRB_RET drb_check_emmc(void)
{
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        return RET_FAILED;
    }

    return RET_SUCCESS;
}

static int32_t get_file_size(void)
{
    FILE *fp;
    long off;

    fp = fopen(DRB_STORE_ABSPATH, "r");
    if (fp == NULL)
    {
        printf("failed to fopen %s\n", DRB_STORE_FILE);
        return -1;
    }

    if (fseek(fp, 0, SEEK_END) == -1)
    {
        printf("failed to fseek %s\n", DRB_STORE_FILE);
        fclose(fp);
        return -1;
    }

    off = ftell(fp);
    if (off == -1)
    {
        printf("failed to ftell %s\n", DRB_STORE_FILE);
        fclose(fp);
        return -1;
    }

    if (fclose(fp) != 0)
    {
        printf("failed to fclose %s\n", DRB_STORE_FILE);
        return -1;
    }

    return off;
}

static int initialize_data(void)
{
    int fd, ii;
    off_t offset = 0;
    DRB_STORE_ITEM item;

    memset((char *)&item, 0, sizeof(item));
    item.item.magic = sizeof(DRB_TSP_ITEM);
    
    if ((fd = open(DRB_STORE_ABSPATH, O_RDWR | O_TRUNC |O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_DRB, " open %s fail (%s)", DRB_STORE_FILE, strerror(errno));
        return -1;
    }

    for(ii = 0; ii < DRB_STORE_NUM; ii++)
    {
        offset = ii * sizeof(DRB_STORE_ITEM);
        if(lseek(fd, offset, SEEK_SET) != offset)
        {
            log_e(LOG_DRB, " lseek failed on %u item", ii);
            close(fd);
            return -1;
        }        
        
        if(write(fd, (char *)&item, sizeof(DRB_STORE_ITEM)) != sizeof(DRB_STORE_ITEM))
        {
            log_e(LOG_DRB, " save item to storage failed");
            close(fd);
            return -1;
        }
    }

    fsync(fd);
    close(fd);
    
    return 0;
}

DRB_RET drb_store_init(void)
{
    if(!store_inited)
    {
        if((drb_check_emmc() == RET_SUCCESS) && (emmc_exist()))
        {
            int fd;
            int fileSize;
            
            /* to assure dst dir exist */
            if (!file_exists(DRB_STORE_PATH))
            {
                dir_make_path(DRB_STORE_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false);
            }

            /* to assure dst file exist */
            if ((fd = open(DRB_STORE_ABSPATH, O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
            {
                log_e(LOG_DRB, " open %s fail (%s)", DRB_STORE_FILE, strerror(errno));
                return RET_FAILED;
            }
            close(fd);

            /* to get file size */
            fileSize = get_file_size();
            if(fileSize < 0)
            {
                log_e(LOG_DRB, " get size of %s fail (%s)", DRB_STORE_FILE, strerror(errno));
                return RET_FAILED;
            }

            if(fileSize == DRB_STORE_NUM * sizeof(DRB_STORE_ITEM))
            {
                store_inited = 1;
                return RET_SUCCESS;
            }
            else
            {
                log_o(LOG_DRB, " correcting size of file (%s) from %u to %u", DRB_STORE_FILE, fileSize, DRB_STORE_NUM * sizeof(DRB_STORE_ITEM));
                if(!initialize_data())
                {
                    log_o(LOG_DRB, " drb store initialize success");
                    store_inited = 1;
                    return RET_SUCCESS;
                }
            }
        }

        return RET_FAILED;
    }
    else
    {
        return RET_SUCCESS;
    }
}

void drb_store_uninit(void)
{
    store_inited = 0;
}

DRB_RET drb_store_save(DRB_TSP_ITEM * pItem)
{
    int fd, ii;
    off_t offset = 0;
    DRB_STORE_ITEM item;

    if(!pItem)
    {
        return RET_FAILED;
    }
    
    store_state = 2;
    if ((fd = open(DRB_STORE_ABSPATH, O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_DRB, " open %s fail (%s)", DRB_STORE_FILE, strerror(errno));
        return RET_FAILED;
    }

    for(ii = 0; ii < DRB_STORE_NUM; ii++)
    {
        offset = ii * sizeof(DRB_STORE_ITEM);
        memset((char *)&item, 0, sizeof(item));

        if(lseek(fd, offset, SEEK_SET) != offset)
        {
            log_e(LOG_DRB, " lseek failed on %u item", ii);
            close(fd);
            return RET_FAILED;
        }
        
        if(read(fd, (char *)&item, sizeof(DRB_STORE_ITEM)) != sizeof(DRB_STORE_ITEM))
        {
            log_e(LOG_DRB, " read failed on %u item", ii);
            close(fd);
            return RET_FAILED;
        }

        if(lseek(fd, offset, SEEK_SET) != offset)
        {
            log_e(LOG_DRB, " lseek failed on %u item", ii);
            close(fd);
            return RET_FAILED;
        }

        if((item.item.flags != DATA_READY) && (item.item.flags != RPT_IN_PROGRESS))
        {
            memset((char *)&item, 0, sizeof(item));
            memcpy((char *)&item, (char *)pItem, sizeof(DRB_TSP_ITEM));
            if(write(fd, (char *)&item, sizeof(DRB_STORE_ITEM)) != sizeof(DRB_STORE_ITEM))
            {
                log_e(LOG_DRB, " write item into %s fail", DRB_STORE_FILE);
                close(fd);
                return RET_FAILED;
            }

            log_o(LOG_DRB, " write item(%u) into %s success", item.item.genTime, DRB_STORE_FILE);
            fsync(fd);
            close(fd);
            return RET_SUCCESS;
        }
    }

    log_e(LOG_DRB, " no free space in %s to store this item", DRB_STORE_FILE);
    fsync(fd);
    close(fd);
    return RET_FAILED;
}

DRB_RET drb_store_load_item(DRB_TSP_ITEM * pItem)
{
    int fd, ii;
    off_t offset = 0;
    DRB_STORE_ITEM item;

    if(store_state == 1)
    {
        //log_o(LOG_DRB, " no item in file %s", DRB_STORE_FILE);
        return RET_FAILED;
    }
    
    if ((fd = open(DRB_STORE_ABSPATH, O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_DRB, " open %s fail (%s)", DRB_STORE_FILE, strerror(errno));
        return RET_FAILED;
    }

    for(ii = 0; ii < DRB_STORE_NUM; ii++)
    {
        offset = ii * sizeof(DRB_STORE_ITEM);
        if(lseek(fd, offset, SEEK_SET) != offset)
        {
            log_e(LOG_DRB, " lseek failed on %u item", ii);
            close(fd);
            return RET_FAILED;
        }

        memset((char *)&item, 0, sizeof(item));
        if(read(fd, (char *)&item, sizeof(DRB_STORE_ITEM)) != sizeof(DRB_STORE_ITEM))
        {
            log_e(LOG_DRB, " read failed on %u item", ii);
            close(fd);
            return RET_FAILED;
        }
        
        if((item.item.flags == DATA_READY) || (item.item.flags == RPT_IN_PROGRESS))
        {
            memcpy((char *)pItem, (char *)&item, sizeof(DRB_TSP_ITEM));
        }
        else
        {
            continue;
        }

        /* clear this item since it has been read out */
        if(lseek(fd, offset, SEEK_SET) != offset)
        {
            log_e(LOG_DRB, " lseek failed on %u item", ii);
            close(fd);
            return RET_FAILED;
        }

        memset((char *)&item, 0, sizeof(item));
        if(write(fd, (char *)&item, sizeof(DRB_STORE_ITEM)) != sizeof(DRB_STORE_ITEM))
        {
            log_e(LOG_DRB, " write item into %s fail", DRB_STORE_FILE);
            close(fd);
            return RET_FAILED;
        }

        return RET_SUCCESS;
    }

    log_o(LOG_DRB, " no item in file %s", DRB_STORE_FILE);
    fsync(fd);
    close(fd);

    store_state = 1;
    return RET_FAILED;
}

void drb_store_dump(void)
{
    int fd, ii;
    off_t offset = 0;
    DRB_STORE_ITEM item;
    
    if ((fd = open(DRB_STORE_ABSPATH, O_RDWR | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        log_e(LOG_DRB, " open %s fail (%s)", DRB_STORE_FILE, strerror(errno));
        return;
    }

    for(ii = 0; ii < DRB_STORE_NUM; ii++)
    {        
        offset = ii * sizeof(DRB_STORE_ITEM);
        if(lseek(fd, offset, SEEK_SET) != offset)
        {
            log_e(LOG_DRB, " lseek failed on %u item", ii);
            close(fd);
            return;
        }

        memset((char *)&item, 0, sizeof(item));
        if(read(fd, (char *)&item, sizeof(DRB_STORE_ITEM)) != sizeof(DRB_STORE_ITEM))
        {
            log_e(LOG_DRB, " read failed on %u item", ii);
            close(fd);
            return;
        }

        log_o(LOG_DRB, " store idx %02u, flags %u, blkcnt %u, dataLen %u genTime %u rptcnt %u", \
                         ii, item.item.flags, item.item.blkCnt, item.item.dataLen, item.item.genTime, item.item.rptCnt);
    }

    close(fd);
    return;
}


