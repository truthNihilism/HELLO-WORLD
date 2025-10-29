
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include "ccs.h"
#include "ccs_priv.h"
#include "diag.h"

/* 
*  data file size
*  consider highest sampling rate of 1Hz, to retain datasets of one day,
*  N should be 3600 * 12, so the estimated length of one file equals to 3600 * 12 * 1600 = 65 MB
*
*/

extern uint32_t calccrc(uint32_t base, const uint8_t *data, int len);

static int store_inited;
static FILE_DESC file;

static int emmc_exist(void)
{
    FILE * file;
    char   pBuf[256] = {0};
    
    file = popen(" df | grep \"/mnt/sdcard\"", "r");
    if (!file)
    {
        ccslog_e(LOG_CCS, "df failed , error:%s", strerror(errno));
        return 0;
    }

    memset(pBuf, 0, sizeof(pBuf));
    fread(pBuf, 1, sizeof(pBuf), file);
    pclose(file);

    if(strstr(pBuf, "/mnt/sdcard"))
    {
        //log_o(LOG_CCS, " emmc.state, found media sdcard");
        return 1;
    }
    else
    {
        return 0;
    }
}

static CCS_RET ccs_check_emmc(void)
{
    if (DIAG_EMMC_OK != get_emmc_status())
    {
        return R_FAILED;
    }

    return R_SUCCESS;
}

static int file_load(void)
{
    int fd, ii, jj, holes = 0;
    off_t offset = 0;
    CCS_HDR * pHeader;
    FILE_DESC desc;
    SAMPLE_DATA_STATE lastState = CONSECUTIVE_EMPTY;
    char readbuf[1024];
       
    /* load from file */
    memset((char *)&desc, 0, sizeof(FILE_DESC));
    
    if ((fd = open(CCS_STORE_HPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        ccslog_e(LOG_CCS, " open %s fail (%s)", CCS_STORE_HPATH, strerror(errno));
        return -1;
    }
    
    for(ii = 0; ii < CCS_MAX_HDR_NUM; ii += (sizeof(readbuf)/sizeof(CCS_HDR)))
    {
        offset = ii * sizeof(CCS_HDR);
        if(lseek(fd, offset, SEEK_SET) != offset)
        {
            ccslog_e(LOG_CCS, " lseek failed on %u item", ii);
            close(fd);
            return -1;
        }

        if(read(fd, (char *)readbuf, sizeof(readbuf)) != sizeof(readbuf))
        {
            ccslog_e(LOG_CCS, " read headers failed on %u item", ii);
            close(fd);
            return -1;
        }

        for(jj = ii; jj < ii + (sizeof(readbuf)/sizeof(CCS_HDR)); jj++)
        {
            pHeader = (CCS_HDR *)(readbuf + (jj - ii) * sizeof(CCS_HDR));
                    
            if(pHeader->is_new)
            {
                if(pHeader->crc_hdr != calccrc(0xFFFFFFFF, ((uint8_t *)pHeader) + 4, sizeof(CCS_HDR) - 4))
                {
                    ccslog_e(LOG_CCS, " hdr crc incorrect on %u item", jj);
                    close(fd);
                    return -1;
                }

                if(lastState == CONSECUTIVE_EMPTY)
                {
                    desc.read_pos = jj;
                }
                lastState = CONSECUTIVE_DATA;

                desc.samples++;
            }
            else
            {
                if(lastState == CONSECUTIVE_DATA)
                {
                    desc.write_pos = jj;
                    holes++;
                }
                lastState = CONSECUTIVE_EMPTY;
            }
        }
    }
    
    close(fd);

    if(holes > 1)
    {
        ccslog_e(LOG_CCS, " data corrupted (too many holes), rebuild required");
        return -1;
    }

    if(desc.samples >= CCS_MAX_HDR_NUM)
    {
        ccslog_e(LOG_CCS, " data corrupted (all possessed), rebuild required");
        return -1;
    }

    /* assigning */
    memcpy((char *)&file, (char *)&desc, sizeof(file));

    log_o(LOG_CCS, " [SEQ] read_pos %u, write_pos %u", file.read_pos, file.write_pos);
    
    return 0;
}

static int initialize_file(char * path)
{
    int fd, ii;
    off_t offset = 0;
    CCS_SAMPLE sample;

    memset((char *)&sample, 0, sizeof(sample));

    /* create hdr file for samples */
    if ((fd = open(path, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        //ccslog_e(LOG_CCS, " open %s fail (%s)", path, strerror(errno));
        return -1;
    }

    for(ii = 0; ii < CCS_MAX_HDR_NUM; ii++)
    {
        offset = ii * sizeof(CCS_HDR);
        if(lseek(fd, offset, SEEK_SET) != offset)
        {
            //ccslog_e(LOG_CCS, " lseek failed on %u item", ii);
            close(fd);
            return -1;
        }        
        
        if(write(fd, (char *)&sample, sizeof(CCS_HDR)) != sizeof(CCS_HDR))
        {
            //ccslog_e(LOG_CCS, " save item to storage failed");
            close(fd);
            return -1;
        }
    }

    fsync(fd);
    close(fd);

    /* create data file for samples */
    if ((fd = open(CCS_STORE_DPATH, O_RDWR | O_TRUNC | O_CREAT, S_IRUSR | S_IWUSR)) < 0)
    {
        return -1;
    }

#if 0
    for(ii = 0; ii < CCS_MAX_HDR_NUM; ii++)
    {
        offset = ii * sizeof(CAN_SAMPLE);
        if(lseek(fd, offset, SEEK_SET) != offset)
        {
            close(fd);
            return -1;
        }        
        
        if(write(fd, (char *)&sample, sizeof(CAN_SAMPLE)) != sizeof(CAN_SAMPLE))
        {
            close(fd);
            return -1;
        }
    }
#endif

    fsync(fd);
    close(fd);
    
    return 0;
}

static CCS_RET file_rb_init(void)
{
    if(file_exists(CCS_STORE_HPATH) && \
       (file_size(CCS_STORE_HPATH) == CCS_MAX_HDR_NUM * sizeof(CCS_HDR)))
    {
        /* load from existing files */
        if(file_load())
        {
            goto rebuild;
        }
        
        return R_SUCCESS;
    }
    else
    {
rebuild:
        /* create file from scratch */
        if(!initialize_file(CCS_STORE_HPATH))
        {
            /* load from newly created file */
            if(file_load())
            {
                return R_FAILED;
            }
        
            return R_SUCCESS;
        }
        else
        {
            return R_FAILED;
        }
    }
}

static CCS_RET file_rb_put(CCS_SAMPLE * pSample, uint32_t index)
{
    int fd;
    off_t offset;

    if ((fd = open(CCS_STORE_HPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        ccslog_e(LOG_CCS, " open %s fail (%s)", CCS_STORE_HPATH, strerror(errno));
        return R_FAILED;
    }

    offset = index * sizeof(CCS_HDR);
    if(lseek(fd, offset, SEEK_SET) != offset)
    {
        ccslog_e(LOG_CCS, " lseek failed on %u item", index);
        close(fd);
        return R_FAILED;
    }

    if(write(fd, (char *)pSample, sizeof(CCS_HDR)) != sizeof(CCS_HDR))
    {
        ccslog_e(LOG_CCS, " write sample failed on %u", index);
        close(fd);
        return R_FAILED;
    }

    fsync(fd);
    close(fd);

    if ((fd = open(CCS_STORE_DPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        ccslog_e(LOG_CCS, " open %s fail (%s)", CCS_STORE_DPATH, strerror(errno));
        return R_FAILED;
    }

    offset = index * sizeof(CAN_SAMPLE);
    if(lseek(fd, offset, SEEK_SET) != offset)
    {
        ccslog_e(LOG_CCS, " lseek failed on %u item", index);
        close(fd);
        return R_FAILED;
    }

    if(write(fd, ((char *)pSample) + sizeof(CCS_HDR), sizeof(CAN_SAMPLE)) != sizeof(CAN_SAMPLE))
    {
        ccslog_e(LOG_CCS, " write sample failed on %u", index);
        close(fd);
        return R_FAILED;
    }

    fsync(fd);
    close(fd);

    file.write_pos = (index + 1) % CCS_MAX_HDR_NUM;
    file.samples++;
    
    return R_SUCCESS;
}

static CCS_RET file_rb_get(CCS_SAMPLE * pSample, uint32_t * pIndex)
{
    int fd;
    off_t offset;
    
    if(!file.samples)
    {
        ccslog_e(LOG_CCS, " get when no samples");
        return R_FAILED;
    }

    if ((fd = open(CCS_STORE_HPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        ccslog_e(LOG_CCS, " open %s fail (%s)", CCS_STORE_HPATH, strerror(errno));
        return R_FAILED;
    }

    offset = file.read_pos * sizeof(CCS_HDR);
    if(lseek(fd, offset, SEEK_SET) != offset)
    {
        ccslog_e(LOG_CCS, " lseek failed on %u item", file.read_pos);
        close(fd);
        return R_FAILED;
    }

    if(read(fd, (char *)pSample, sizeof(CCS_HDR)) != sizeof(CCS_HDR))
    {
        ccslog_e(LOG_CCS, " read sample failed on %u", file.read_pos);
        close(fd);
        return R_FAILED;
    }

    close(fd);

    if ((fd = open(CCS_STORE_DPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        ccslog_e(LOG_CCS, " open %s fail (%s)", CCS_STORE_DPATH, strerror(errno));
        return R_FAILED;
    }

    offset = file.read_pos * sizeof(CAN_SAMPLE);
    if(lseek(fd, offset, SEEK_SET) != offset)
    {
        ccslog_e(LOG_CCS, " lseek failed on %u item", index);
        close(fd);
        return R_FAILED;
    }

    if(read(fd, ((char *)pSample) + sizeof(CCS_HDR), sizeof(CAN_SAMPLE)) != sizeof(CAN_SAMPLE))
    {
        ccslog_e(LOG_CCS, " read sample failed on %u", file.read_pos);
        close(fd);
        return R_FAILED;
    }

    close(fd);
    
    if(pIndex)
    {
        *pIndex = file.read_pos;
    }
    
    file.read_pos = (file.read_pos + 1) % CCS_MAX_HDR_NUM;
    file.samples--;
    
    return R_SUCCESS;
}

static CCS_RET file_rb_peek(CCS_SAMPLE * pSample, uint32_t index)
{
    int fd;
    off_t offset;

    if ((fd = open(CCS_STORE_HPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        ccslog_e(LOG_CCS, " open %s fail (%s)", CCS_STORE_HPATH, strerror(errno));
        return R_FAILED;
    }

    offset = index * sizeof(CCS_HDR);
    if(lseek(fd, offset, SEEK_SET) != offset)
    {
        ccslog_e(LOG_CCS, " lseek failed on %u item", file.read_pos);
        close(fd);
        return R_FAILED;
    }

    if(read(fd, (char *)pSample, sizeof(CCS_HDR)) != sizeof(CCS_HDR))
    {
        ccslog_e(LOG_CCS, " read sample failed on %u", file.read_pos);
        close(fd);
        return R_FAILED;
    }

    close(fd);

    if ((fd = open(CCS_STORE_DPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        ccslog_e(LOG_CCS, " open %s fail (%s)", CCS_STORE_DPATH, strerror(errno));
        return R_FAILED;
    }

    offset = index * sizeof(CAN_SAMPLE);
    if(lseek(fd, offset, SEEK_SET) != offset)
    {
        ccslog_e(LOG_CCS, " lseek failed on %u item", index);
        close(fd);
        return R_FAILED;
    }

    if(read(fd, ((char *)pSample) + sizeof(CCS_HDR), sizeof(CAN_SAMPLE)) != sizeof(CAN_SAMPLE))
    {
        ccslog_e(LOG_CCS, " read sample failed on %u", file.read_pos);
        close(fd);
        return R_FAILED;
    }

    close(fd);
    
    return R_SUCCESS;
}

static CCS_RET file_rb_clear(uint32_t index)
{
    int fd;
    off_t offset;
    CCS_HDR hdr = {0};
    
    if ((fd = open(CCS_STORE_HPATH, O_RDWR, S_IRUSR | S_IWUSR)) < 0)
    {
        ccslog_e(LOG_CCS, " open %s fail (%s)", CCS_STORE_HPATH, strerror(errno));
        return R_FAILED;
    }

    offset = index * sizeof(CCS_HDR);
    if(lseek(fd, offset, SEEK_SET) != offset)
    {
        ccslog_e(LOG_CCS, " lseek failed on %u item", index);
        close(fd);
        return R_FAILED;
    }

    if(write(fd, (char *)&hdr, sizeof(CCS_HDR)) != sizeof(CCS_HDR))
    {
        ccslog_e(LOG_CCS, " clear hdr failed on %u", index);
        close(fd);
        return R_FAILED;
    }

    fsync(fd);
    close(fd);
    
    return R_SUCCESS;
}

static bool file_rb_full(void)
{
    if(((file.write_pos + 1) % CCS_MAX_HDR_NUM) == file.read_pos)
    {
        return true;
    }

    return false;
}

static bool file_rb_empty(void)
{
    if(file.write_pos == file.read_pos)
    {
        return true;
    }

    return false;
}

static uint32_t file_rb_getIndex(void)
{
    return (file.write_pos) % CCS_MAX_HDR_NUM;
}

CCS_RET ccs_storage_init(void)
{    
    if(!store_inited)
    {
        if((ccs_check_emmc() == R_SUCCESS) && (emmc_exist()))
        {            
            /* to assure dst dir exist */
            if (!file_exists(CCS_STORE_PATH))
            {
                dir_make_path(CCS_STORE_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false);
            }

            if(file_rb_init() == R_SUCCESS)
            {
                printf(" [L5_STARTUP] ccs store init success\n");
                store_inited = 1;
                return R_SUCCESS;
            }            
        }

        return R_FAILED;
    }
    else
    {
        return R_SUCCESS;
    }
}

static uint8_t slot_flag;
CCS_RET ccs_storage_save(CCS_SAMPLE * pSample)
{
    if(!store_inited)
    {
        ccs_storage_init();
    }
    
    if(store_inited)
    {
        if(!file_rb_full())
        {
            pSample->hdr.is_new = 1;
            pSample->hdr.in_emmc = 1;
            pSample->hdr.index = file_rb_getIndex();
            pSample->hdr.reserved0 = slot_flag++;
            pSample->hdr.reserved1 = 0x99;
            pSample->hdr.crc_ds  = calccrc(0xFFFFFFFF, (uint8_t *)(&pSample->data_set), sizeof(CAN_SAMPLE));
            pSample->hdr.crc_hdr = calccrc(0xFFFFFFFF, ((uint8_t *)pSample) + 4, sizeof(CCS_HDR) - 4);
            
            if(file_rb_put(pSample, pSample->hdr.index) == R_SUCCESS)
            {
                return R_SUCCESS;
            }

            store_inited = 0;
        }
        else
        {
            return R_FULL;
        }
    }

    return R_FAILED;
}

CCS_RET ccs_storage_get(CCS_SAMPLE * pSample)
{
    uint32_t index;
    
    if(!store_inited)
    {
        ccs_storage_init();
    }
    
    if(store_inited)
    {
        if(!file_rb_empty())
        {            
            if(file_rb_get(pSample, &index) != R_SUCCESS)
            {
                store_inited = 0;
            }
            else
            {
                if(pSample->hdr.is_new)
                {
                    /* if header part corrupted then do a clear */
                    if(pSample->hdr.crc_hdr != calccrc(0xFFFFFFFF, ((uint8_t *)pSample) + 4, sizeof(CCS_HDR) - 4))
                    {
                        file_rb_clear(index);
                        return R_CORRUPTED;
                    }

                    /* if dataset part corrupted then do a clear */
                    if(pSample->hdr.crc_ds != calccrc(0xFFFFFFFF, (uint8_t *)(&pSample->data_set), sizeof(CAN_SAMPLE)))
                    {
                        file_rb_clear(index);
                        return R_CORRUPTED;
                    }

                    return R_SUCCESS;
                }
            }
        }
        else
        {
            return R_EMPTY;
        }
    }

    return R_FAILED;
}

CCS_RET ccs_storage_confirm(CCS_SAMPLE * pSample)
{
    if(!store_inited)
    {
        ccs_storage_init();
    }
    
    if(store_inited)
    {
        CCS_SAMPLE sample;

        memset((char *)&sample, 0, sizeof(sample));
        file_rb_peek(&sample, pSample->hdr.index);
        
        if( pSample->hdr.is_new && pSample->hdr.in_emmc && \
            sample.hdr.index == pSample->hdr.index && \
            (!memcmp((char *)&sample.data_set.sample_time, (char *)&pSample->data_set.sample_time, sizeof(CCS_TIME))) && \
            (sample.data_set.table_idx == pSample->data_set.table_idx))
        {
            return file_rb_clear(pSample->hdr.index);
        }
        else
        {
            ccslog_e(LOG_CCS, " [SEQ] index %u to be cleared is absent (tbl:%u) (%02u:%02u:%02u)", pSample->hdr.index, \
                                                        pSample->data_set.table_idx, \
                                                        pSample->data_set.sample_time.hour, \
                                                        pSample->data_set.sample_time.minute, \
                                                        pSample->data_set.sample_time.second);
        }
    }

    return R_FAILED;
}

CCS_RET ccs_storage_peek(CCS_SAMPLE * pSample, uint32_t index)
{    
    if(!store_inited)
    {
        ccs_storage_init();
    }
    
    if(store_inited)
    {
        return file_rb_peek(pSample, index);
    }

    return R_FAILED;
}

uint32_t ccs_storage_getcnt(void)
{
    if(!store_inited)
    {
        ccs_storage_init();
    }

    if(store_inited)
    {
        return ((file.write_pos + CCS_MAX_HDR_NUM) - file.read_pos) % CCS_MAX_HDR_NUM;
    }
    else
    {
        return 0;
    }
}

int ccs_storage_getinit(void)
{
    return store_inited;
}

void ccs_storage_clear(void)
{
    unlink(CCS_STORE_HPATH);
    unlink(CCS_STORE_DPATH);
    memset((char *)&file, 0, sizeof(file));
    store_inited = 0;
}

void dump_all_slots_in_emmc(void)
{
    CCS_SAMPLE sample;
    uint32_t ii;

    printf("\r\n");
    printf(" [SEQ] read_pos %u, write_pos %u samples %u\r\n", file.read_pos, file.write_pos, file.samples);
    for(ii = 0; ii < ((CCS_MAX_HDR_NUM < 30)?CCS_MAX_HDR_NUM:30); ii++)
    {
        memset((char *)&sample, 0, sizeof(sample));
        if(R_SUCCESS == ccs_storage_peek(&sample, ii))
        {
            printf(" [%02u] new(%u) in_emmc(%u) idx(%02u) crchdr(%02x) crcds(%02x) tbl(%u) %02u:%02u:%02u \r\n", ii, \
                                   sample.hdr.is_new, sample.hdr.in_emmc, sample.hdr.index, \
                                   sample.hdr.crc_hdr, sample.hdr.crc_ds, \
                                   sample.data_set.table_idx, \
                                   sample.data_set.sample_time.hour, \
                                   sample.data_set.sample_time.minute, \
                                   sample.data_set.sample_time.second);
        }
    }
    printf("\r\n");
}

