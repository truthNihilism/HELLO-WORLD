#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "init.h"
#include "log_038.h"
#include "fota.h"
#include "fota_log.h"
#include "file.h"

#define GET_WORD(data)      GET_HWBE(data)
#define GET_DWORD(data)     GET_WDBE(data)

#define GET_BYTE(data)      (*(data))
#define GET_HWBE(data)      (GET_BYTE(data) * 0x100 + GET_BYTE((data) + 1))
#define GET_HWLE(data)      (GET_BYTE(data) + GET_BYTE((data) + 1) * 0x100)
#define GET_WDBE(data)      (GET_HWBE(data) * 0x10000 + GET_HWBE((data) + 2))
#define GET_WDLE(data)      (GET_HWLE(data) + GET_HWBE((data) + 2) * 0x10000)


static const uint32_t crc32_tbl[] =
{
    0x00000000L, 0x77073096L, 0xee0e612cL, 0x990951baL,
    0x076dc419L, 0x706af48fL, 0xe963a535L, 0x9e6495a3L,
    0x0edb8832L, 0x79dcb8a4L, 0xe0d5e91eL, 0x97d2d988L,
    0x09b64c2bL, 0x7eb17cbdL, 0xe7b82d07L, 0x90bf1d91L,
    0x1db71064L, 0x6ab020f2L, 0xf3b97148L, 0x84be41deL,
    0x1adad47dL, 0x6ddde4ebL, 0xf4d4b551L, 0x83d385c7L,
    0x136c9856L, 0x646ba8c0L, 0xfd62f97aL, 0x8a65c9ecL,
    0x14015c4fL, 0x63066cd9L, 0xfa0f3d63L, 0x8d080df5L,
    0x3b6e20c8L, 0x4c69105eL, 0xd56041e4L, 0xa2677172L,
    0x3c03e4d1L, 0x4b04d447L, 0xd20d85fdL, 0xa50ab56bL,
    0x35b5a8faL, 0x42b2986cL, 0xdbbbc9d6L, 0xacbcf940L,
    0x32d86ce3L, 0x45df5c75L, 0xdcd60dcfL, 0xabd13d59L,
    0x26d930acL, 0x51de003aL, 0xc8d75180L, 0xbfd06116L,
    0x21b4f4b5L, 0x56b3c423L, 0xcfba9599L, 0xb8bda50fL,
    0x2802b89eL, 0x5f058808L, 0xc60cd9b2L, 0xb10be924L,
    0x2f6f7c87L, 0x58684c11L, 0xc1611dabL, 0xb6662d3dL,
    0x76dc4190L, 0x01db7106L, 0x98d220bcL, 0xefd5102aL,
    0x71b18589L, 0x06b6b51fL, 0x9fbfe4a5L, 0xe8b8d433L,
    0x7807c9a2L, 0x0f00f934L, 0x9609a88eL, 0xe10e9818L,
    0x7f6a0dbbL, 0x086d3d2dL, 0x91646c97L, 0xe6635c01L,
    0x6b6b51f4L, 0x1c6c6162L, 0x856530d8L, 0xf262004eL,
    0x6c0695edL, 0x1b01a57bL, 0x8208f4c1L, 0xf50fc457L,
    0x65b0d9c6L, 0x12b7e950L, 0x8bbeb8eaL, 0xfcb9887cL,
    0x62dd1ddfL, 0x15da2d49L, 0x8cd37cf3L, 0xfbd44c65L,
    0x4db26158L, 0x3ab551ceL, 0xa3bc0074L, 0xd4bb30e2L,
    0x4adfa541L, 0x3dd895d7L, 0xa4d1c46dL, 0xd3d6f4fbL,
    0x4369e96aL, 0x346ed9fcL, 0xad678846L, 0xda60b8d0L,
    0x44042d73L, 0x33031de5L, 0xaa0a4c5fL, 0xdd0d7cc9L,
    0x5005713cL, 0x270241aaL, 0xbe0b1010L, 0xc90c2086L,
    0x5768b525L, 0x206f85b3L, 0xb966d409L, 0xce61e49fL,
    0x5edef90eL, 0x29d9c998L, 0xb0d09822L, 0xc7d7a8b4L,
    0x59b33d17L, 0x2eb40d81L, 0xb7bd5c3bL, 0xc0ba6cadL,
    0xedb88320L, 0x9abfb3b6L, 0x03b6e20cL, 0x74b1d29aL,
    0xead54739L, 0x9dd277afL, 0x04db2615L, 0x73dc1683L,
    0xe3630b12L, 0x94643b84L, 0x0d6d6a3eL, 0x7a6a5aa8L,
    0xe40ecf0bL, 0x9309ff9dL, 0x0a00ae27L, 0x7d079eb1L,
    0xf00f9344L, 0x8708a3d2L, 0x1e01f268L, 0x6906c2feL,
    0xf762575dL, 0x806567cbL, 0x196c3671L, 0x6e6b06e7L,
    0xfed41b76L, 0x89d32be0L, 0x10da7a5aL, 0x67dd4accL,
    0xf9b9df6fL, 0x8ebeeff9L, 0x17b7be43L, 0x60b08ed5L,
    0xd6d6a3e8L, 0xa1d1937eL, 0x38d8c2c4L, 0x4fdff252L,
    0xd1bb67f1L, 0xa6bc5767L, 0x3fb506ddL, 0x48b2364bL,
    0xd80d2bdaL, 0xaf0a1b4cL, 0x36034af6L, 0x41047a60L,
    0xdf60efc3L, 0xa867df55L, 0x316e8eefL, 0x4669be79L,
    0xcb61b38cL, 0xbc66831aL, 0x256fd2a0L, 0x5268e236L,
    0xcc0c7795L, 0xbb0b4703L, 0x220216b9L, 0x5505262fL,
    0xc5ba3bbeL, 0xb2bd0b28L, 0x2bb45a92L, 0x5cb36a04L,
    0xc2d7ffa7L, 0xb5d0cf31L, 0x2cd99e8bL, 0x5bdeae1dL,
    0x9b64c2b0L, 0xec63f226L, 0x756aa39cL, 0x026d930aL,
    0x9c0906a9L, 0xeb0e363fL, 0x72076785L, 0x05005713L,
    0x95bf4a82L, 0xe2b87a14L, 0x7bb12baeL, 0x0cb61b38L,
    0x92d28e9bL, 0xe5d5be0dL, 0x7cdcefb7L, 0x0bdbdf21L,
    0x86d3d2d4L, 0xf1d4e242L, 0x68ddb3f8L, 0x1fda836eL,
    0x81be16cdL, 0xf6b9265bL, 0x6fb077e1L, 0x18b74777L,
    0x88085ae6L, 0xff0f6a70L, 0x66063bcaL, 0x11010b5cL,
    0x8f659effL, 0xf862ae69L, 0x616bffd3L, 0x166ccf45L,
    0xa00ae278L, 0xd70dd2eeL, 0x4e048354L, 0x3903b3c2L,
    0xa7672661L, 0xd06016f7L, 0x4969474dL, 0x3e6e77dbL,
    0xaed16a4aL, 0xd9d65adcL, 0x40df0b66L, 0x37d83bf0L,
    0xa9bcae53L, 0xdebb9ec5L, 0x47b2cf7fL, 0x30b5ffe9L,
    0xbdbdf21cL, 0xcabac28aL, 0x53b39330L, 0x24b4a3a6L,
    0xbad03605L, 0xcdd70693L, 0x54de5729L, 0x23d967bfL,
    0xb3667a2eL, 0xc4614ab8L, 0x5d681b02L, 0x2a6f2b94L,
    0xb40bbe37L, 0xc30c8ea1L, 0x5a05df1bL, 0x2d02ef8dL
};

static int hex2bin(char *hex, uint8_t *bin)
{
    int cnt;
    
    for (cnt = 0; isxdigit(hex[0]) && isxdigit(hex[1]); cnt++, hex += 2)
    {
        uint8_t hi = isdigit(hex[0]) ? hex[0] - '0' : toupper(hex[0]) - 'A' + 10;
        uint8_t lo = isdigit(hex[1]) ? hex[1] - '0' : toupper(hex[1]) - 'A' + 10;
        *bin++ = hi * 16 + lo;
    }

    if (*hex != '\0' && *hex != ' ')
    {
        return -1;
    }

    return cnt;
}

static int hex2byt(char *hex)
{
    int hi, lo;
    
    if (!isxdigit(hex[0]) || !isxdigit(hex[1]))
    {
        return 0;
    }

    hi = isdigit(hex[0]) ? hex[0] - '0' : toupper(hex[0]) - 'A' + 10;
    lo = isdigit(hex[1]) ? hex[1] - '0' : toupper(hex[1]) - 'A' + 10;
    return hi * 16 + lo;
}

static int cutspace(char *str)
{
    char *h = str, *t = str + strlen(str);

    while (isspace(*h)) h++;
    while (isspace(*(t - 1))) t--;

    *t = 0;
    if (str != h && strlen(h) > 0)
    {
        strcpy(str, h);
    }

    return strlen(str);
}

static int checksum_hex(uint8_t *data, int len)
{
    int i, cs;

    for (cs = 0, i = 0; i < len - 1; i++)
    {
        cs += data[i];
    }

    cs = ((~cs) + 1) & 0xff;
    return data[i] - cs;
}

static int checksum_s19(uint8_t *data, int len)
{
    int i, cs;

    for (cs = 0, i = 0; i < len - 1; i++)
    {
        cs += data[i];
    }

    cs = (~cs) & 0xff;
    return data[i] - cs;
}



int fota_load_s19(const char *fpath, fota_img_t *img, int wsize)
{
    FILE *file;    
    uint8_t *mpos = img->buff;
    char line_buf[255 * 2 + 4 + 1];
    int  line_num, sect_num = 0;

    if ((file = fopen(fpath, "r")) == NULL)
    {
        fota_error("load S19 file: \"%s\" fail", fpath);
        return -1;
    }
   
    memset(img->sect, 0, sizeof(img->sect));

    for (line_num = 1; fgets(line_buf, sizeof(line_buf), file); line_num++)
    {
        uint32_t base, type, dlen;
        uint8_t  data[255 + 1], *dpos;
        img_sect_t *sect = img->sect + sect_num;
        
        if (cutspace(line_buf) <= 0)
        {
            continue;
        }

        type = GET_HWBE(line_buf) - 0x5330;
        
        if (line_buf[0] != 'S' || type < 1 || type > 3)
        {
            fota_error("unsupported line(%d): \"%s\"", line_num, line_buf);
            continue;
        }

        dlen = hex2bin(line_buf + 2, data);

        if (dlen <= 0 || dlen != GET_BYTE(data) + 1)
        {
            fota_error("error format at line(%d): \"%s\"", line_num, line_buf);
            fclose(file);
            return -1;;
        }

        if (checksum_s19(data, dlen) != 0)
        {
            fota_error("checksum error at line(%d): \"%s\"", line_num, line_buf);
            fclose(file);
            return -1;
        }
        
        for (base = 0, dlen -= 2, dpos = data + 1; type + 1 > 0; type--, dlen--, dpos++)
        {
            base = base * 256 + GET_BYTE(dpos);
        }

        if (dlen & ((1 << wsize) - 1))
        {
            fota_error("data length(%d) is not matched with word size %d", dlen - 2, 1 << wsize);
            fclose(file);
            return -1;
        }

        if (mpos + dlen > img->buff + sizeof(img->buff))
        {
            fota_error("image size overflow(max=%dKB) at line(%d): \"%s\"", 
                IMAGE_MAX_SIZE, line_num, line_buf);
            fclose(file);
            return -1;
        }

        if (sect->size != 0)
        {
            if (sect->base + (sect->size >> wsize) == base)
            {
                sect->size += dlen;                
            }
            else if (sect_num + 1 < IMAGE_MAX_SECT)
            {
                sect++;
                sect_num++;                
            }
            else
            {
                fota_error("too many sections(max=%d) at line(%d): \"%s\"", 
                    IMAGE_MAX_SECT, line_num, line_buf);
                fclose(file);
                return -1;
            }
        }

        if (sect->size == 0)
        {
            sect->base = base;
            sect->size = dlen;
            sect->data = mpos;            
        }

        memcpy(mpos, dpos, dlen);
        mpos += dlen;
    }


    if (!feof(file))
    {
        fota_error( "access error in file %s", fpath);
        fclose(file);
        return -1;
    }
    
    fclose(file);
    return 0;
}

#if FOTON_UPG_MCUBTL
uint32_t calccrc(uint32_t base, const uint8_t *data, int len)
#else
static uint32_t calccrc(uint32_t base, const uint8_t *data, int len)
#endif
{
    int i;
    uint32_t crc = base;

    for (i = 0; i < len; i++)
    {
        crc = crc32_tbl[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
    }

    return crc;
}

int32_t ud_Img_LoadS19ToFile(const char *fpath, ud_ImgLtf_t *img, uint8_t wsize)
{
    FILE *pS19File;
    FILE *pTempFile;

    int32_t RetVal;
    // wsize = 0;
    char line_buf[255 * 2 + 4 + 1];
    uint32_t line_num, seg_num = 0;
    uint32_t fpath_len;
    uint32_t wCtr;
  
  //  uint64_t SysTickStart;
   // uint64_t SysTickEnd;

   // SysTickStart = ud_gettickcount();
    fota_info("222");
    fpath_len = strlen(fpath);
    if(fpath_len + strlen(UD_IMG_TEMPFILE_SUFFIX) >= UD_IMG_TEMPFILE_PATH_MAX)
    {
        fota_error("file name length(%d) overflow.", fpath_len);
        return -1;
    }
    fota_info("333");
    strcpy(img->tmpfpath, fpath);
    strcat(img->tmpfpath, UD_IMG_TEMPFILE_SUFFIX);

    if ((pS19File = fopen(fpath, "r")) == NULL)
    {
        fota_error("load S19 file: \"%s\" fail", fpath);
        return -1;
    }
	fota_info("444");

    if((pTempFile = fopen(img->tmpfpath, "wb")) == NULL)
    {
        fota_error("Open temp file: \"%s\" fail", img->tmpfpath);
        fclose(pS19File);
        return -1;
    }
    fota_info("555");
    RetVal = 0;
    wCtr = 0;
    memset(img->segs, 0, sizeof(img->segs));
    img->crc32 = 0xffffffff;
    fota_info("666");
    for (line_num = 1; fgets(line_buf, sizeof(line_buf), pS19File); line_num++)
    {
        uint32_t base, type, dlen, i;
        uint8_t  data[255 + 1], *dpos;
        ud_ImgSegLtf_t *pSeg = img->segs + seg_num;
        
        if (cutspace(line_buf) <= 0)
        {
            continue;
        }

        type = GET_HWBE(line_buf) - 0x5330;

        if(type == 0x0 || type == 0x5 ||
            type == 0x7 || type == 0x8 || type == 0x9)
        {
            /* Ignore S0 S5 S7 S8 S9 */
            continue;
        }
        else if(type == 0x1 || type == 0x2 || type == 0x3)
        {
            /* Accept S1 S2 S3 */
        }
        else
        {
            /* Warning others */
            fota_error("unsupported line(%d): \"%s\"", line_num, line_buf);
            continue;
        }

        /* data = (sect_len + sect_addr + sect_data + sect_cd) */
        dlen = hex2bin(line_buf + 2, data);

        if (dlen <= 0 || dlen != GET_BYTE(data) + 1)
        {
            fota_error("error format at line(%d): \"%s\"", line_num, line_buf);
            RetVal = -1;
            break;
        }

        if (checksum_s19(data, dlen) != 0)
        {
            fota_error("checksum error at line(%d): \"%s\"", line_num, line_buf);
            RetVal = -1;
            break;
        }

        /* Calc S-Record addr info */
        base = 0;
        dpos = data + 1;
        for (i = type + 1; i > 0; i --)
        {
            base = (base << 8) | GET_BYTE(dpos);
            dpos ++;
        }

        /* Calc S-Record data len */
        dlen = dlen - (1 + type + 1 + 1);   /* sect_len(1) + sect_addr(type + 1) + sect_cs(1)*/

        if (dlen & ((1 << wsize) - 1))
        {
            fota_error("data length(%d) is not matched with word size %d", dlen - 2, 1 << wsize);
            RetVal = -1;
            break;;
        }

        if (pSeg->size != 0)
        {
            if (pSeg->base + (pSeg->size >> wsize) == base)
            {
                pSeg->size += dlen;
            }
            else if (seg_num + 1 < UD_IMG_SEG_MAX)
            {
                pSeg++;
                seg_num++;
            }
            else
            {
                fota_error("too many segments(max=%d) at line(%d): \"%s\"", 
                    UD_IMG_SEG_MAX, line_num, line_buf);
                RetVal = -1;
                break;
            }
        }

        if (pSeg->size == 0)
        {
            pSeg->base = base;
            pSeg->size = dlen;
            pSeg->offset = wCtr;
        }

        if(fwrite(dpos, dlen, 1, pTempFile) != 1)
        {
            fota_error("write temp file error.");
            RetVal = -1;
            break;
        }

        img->crc32 = calccrc(img->crc32, dpos, dlen);
        wCtr += dlen;
    }
    fota_info("7777");
    if(!feof(pS19File))
    {
        fota_error("access error in file %s", fpath);
        RetVal = -1;
    }

    fclose(pS19File);
    fclose(pTempFile);

    if(RetVal != 0)
    {
        /* Error detected, remove temp file. */
        file_delete(img->tmpfpath);
    }

   // SysTickEnd = ud_gettickcount();

   // ud_log_i("Tstart=%lld, Tend=%lld, Telapse=%lld.", SysTickStart, SysTickEnd, SysTickEnd - SysTickStart);

    return RetVal;
}





int fota_calc_s19(const char *fpath)
{
    FILE *file;
    char line_buf[255 * 2 + 4 + 1];
    int  size = 0;

    if ((file = fopen(fpath, "r")) == NULL)
    {
        fota_error("load S19 file: \"%s\" fail", fpath);
        return -1;
    }

    for (size = 0; fgets(line_buf, sizeof(line_buf), file);)
    {
        if (cutspace(line_buf) <= 0)
        {
            continue;
        }
        
        if (line_buf[0] != 'S' || line_buf[1] < '1' || line_buf[1] > '3')
        {
            continue;
        }

        /* excluding address & check sum */
        if (hex2byt(line_buf + 2) - (line_buf[1] - '0' + 1) - 1 <= 0)
        {
            continue;
        }

        size += hex2byt(line_buf + 2) - (line_buf[1] - '0' + 1) - 1;
    }


    if (!feof(file))
    {
        fota_error("access error in file %s", fpath);
        fclose(file);
        return -1;
    }

    fclose(file);
    return size;
}


int fota_load_bin(const char *fpath, fota_img_t *img, uint32_t base)
{
    FILE *file;
    uint8_t *mpos;

    if ((file = fopen(fpath, "r")) == NULL)
    {
        fota_error("load BIN file: \"%s\" fail", fpath);
        return -1;
    }

    memset(img->sect, 0, sizeof(img->sect));
    mpos = img->buff;
    img->sect[0].base = base;
    
    while (!feof(file))
    {
        int len = fread(mpos, 1, 1024, file);

        if (ferror(file))
        {
            fota_error("load BIN file: \"%s\" fail", fpath);
            fclose(file);
            return -1;
        }

        if (img->sect[0].size + len > IMAGE_MAX_SIZE * 1024)
        {
            fota_error("BIN file: \"%s\" is too large to load(max %d KB)", fpath, IMAGE_MAX_SIZE);
            fclose(file);
            return -1;
        }

        img->sect[0].size += len;
        mpos += len;
    }

    fclose(file);
    return 0;
}

int fota_calc_bin(const char *fpath)
{
    FILE *file;
    int size;

    if ((file = fopen(fpath, "r")) == NULL)
    {
        fota_error("load BIN file: \"%s\" fail", fpath);
        return -1;
    }

    if (fseek(file, 0, SEEK_SET) != 0 || (size = ftell(file)) < 0)
    {
        fota_error("access error in file %s", fpath);
        fclose(file);
        return -1;
    }

    fclose(file);
    return size;
}

int fota_load_hex(const char *fpath, fota_img_t *img)
{
    FILE *file;
    char line_buf[255 * 2 + 6 * 2 + 1];
    int  line_num, sect_num = 0;
    uint8_t *mpos = img->buff;
    uint32_t seg = 0;

    if ((file = fopen(fpath, "r")) == NULL)
    {
        fota_error("load HEX file: \"%s\" fail", fpath);
        return -1;
    }

    memset(img->sect, 0, sizeof(img->sect));

    for (line_num = 1; fgets(line_buf, sizeof(line_buf), file); line_num++)
    {
        int type, dlen, off;
        uint8_t data[255 + 5], *dpos;
        img_sect_t *sect = img->sect + sect_num;

        if (cutspace(line_buf) <= 0)
        {
            continue;
        }

        type = line_buf[8] - '0';
        
        if (line_buf[0] != ':' || (type != 2 && type != 4 && type != 0))
        {
            fota_error("unsupported line(%d): \"%s\"", line_num, line_buf);
            continue;
        }
        
        dlen = hex2bin(line_buf + 1, data);

        if (dlen <= 0 || dlen != GET_BYTE(data) + 5)
        {
            fota_error("error format at line(%d): \"%s\"", line_num, line_buf);
            fclose(file);
            return -1;;
        }

        if (checksum_hex(data, dlen) != 0)
        {
            fota_error("checksum error at line(%d): \"%s\"", line_num, line_buf);
            fclose(file);
            return -1;
        }

        if (type != 0)
        {
            seg = GET_HWBE(data + 4) << (1 << type);
            continue;
        }

        off  = GET_HWBE(data + 1);
        dlen = GET_BYTE(data);
        dpos = data + 4;

        if (mpos + dlen > img->buff + sizeof(img->buff))
        {
            fota_error("image size overflow(max=%dKB) at line(%d): \"%s\"", 
                IMAGE_MAX_SIZE, line_num, line_buf);
            fclose(file);
            return -1;
        }
        
        if (sect->size != 0)
        {
            if (sect->base + sect->size == seg + off)
            {
                sect->size += dlen;                
            }
            else if (sect_num + 1 < IMAGE_MAX_SECT)
            {
                sect++;
                sect_num++;                
            }
            else
            {
                fota_error("too many sections(max=%d) at line(%d): \"%s\"", 
                    IMAGE_MAX_SECT, line_num, line_buf);
                fclose(file);
                return -1;
            }
        }

        if (sect->size == 0)
        {
            sect->base = seg + off;
            sect->size = dlen;
            sect->data = mpos;            
        }

        memcpy(mpos, dpos, dlen);
        mpos += dlen;
    }


    if (!feof(file))
    {
        fota_error("access error in file %s", fpath);
        fclose(file);
        return -1;
    }
        
    fclose(file);
    return 0;
}


int32_t ud_Img_LoadHexToFile(const char *fpath, ud_ImgLtf_t *img)
{
    FILE *pHexFile;
    FILE *pTempFile;
    
    int32_t RetVal;
  
    char line_buf[255 * 2 + 6 * 2 + 1];
    int  line_num, seg_num = 0;
    uint32_t fpath_len;
    uint32_t wCtr;
    uint32_t seg = 0;

 //   uint64_t SysTickStart;
  //  uint64_t SysTickEnd;

 //   SysTickStart = ud_gettickcount();

    fpath_len = strlen(fpath);
    if(fpath_len + strlen(UD_IMG_TEMPFILE_SUFFIX) >= UD_IMG_TEMPFILE_PATH_MAX)
    {
        fota_error("file name length(%d) overflow.", fpath_len);
        return -1;
    }

    strcpy(img->tmpfpath, fpath);
    strcat(img->tmpfpath, UD_IMG_TEMPFILE_SUFFIX);

    if ((pHexFile = fopen(fpath, "r")) == NULL)
    {
        fota_error("load HEX pHexFile: \"%s\" fail", fpath);
        return -1;
    }

    if((pTempFile = fopen(img->tmpfpath, "wb")) == NULL)
    {
        fota_error("Open temp file: \"%s\" fail", img->tmpfpath);
        fclose(pHexFile);
        return -1;
    }

    RetVal = 0;
    wCtr = 0;
    memset(img->segs, 0, sizeof(img->segs));
    img->crc32 = 0xffffffff;

    for (line_num = 1; fgets(line_buf, sizeof(line_buf), pHexFile); line_num++)
    {
        int type, dlen, off;
        uint8_t data[255 + 5], *dpos;
        ud_ImgSegLtf_t *pSeg = img->segs + seg_num;

        if (cutspace(line_buf) <= 0)
        {
            continue;
        }

        type = line_buf[8] - '0';
        
        if (line_buf[0] != ':' || (type != 2 && type != 4 && type != 0))
        {
            fota_error("ignored line(%d): \"%s\"", line_num, line_buf);
            continue;
        }
        
        dlen = hex2bin(line_buf + 1, data);

        if (dlen <= 0 || dlen != GET_BYTE(data) + 5)
        {
            fota_error("error format at line(%d): \"%s\"", line_num, line_buf);
            RetVal = -1;
            break;
        }

        if (checksum_hex(data, dlen) != 0)
        {
            fota_error("checksum error at line(%d): \"%s\"", line_num, line_buf);
            RetVal = -1;
            break;
        }

        if (type != 0)
        {
            seg = GET_HWBE(data + 4) << (1 << type);
            continue;
        }

        off  = GET_HWBE(data + 1);
        dlen = GET_BYTE(data);
        dpos = data + 4;
        
        if (pSeg->size != 0)
        {
           #if 1
            if (pSeg->base + pSeg->size == seg + off)
            {
                pSeg->size += dlen;
            }
            else if (seg_num + 1 < UD_IMG_SEG_MAX)
            {
                pSeg++;
                seg_num++;
            }
            else
            {
                fota_error("too many sections(max=%d) at line(%d): \"%s\"", 
                    UD_IMG_SEG_MAX, line_num, line_buf);
                RetVal = -1;
                break;
            }
			#endif
        }

        if (pSeg->size == 0)
        {
            pSeg->base = seg + off;
            pSeg->size = dlen;
            pSeg->offset = wCtr;
        }

        if(fwrite(dpos, dlen, 1, pTempFile) != 1)
        {
            fota_error("write temp file error.");
            RetVal = -1;
            break;
        }

        img->crc32 = calccrc(img->crc32, dpos, dlen);
        wCtr += dlen;
    }

    if (!feof(pHexFile))
    {
        fota_error("access error in pHexFile %s", fpath);
        RetVal = -1;
    }
        
    fclose(pHexFile);
    fclose(pTempFile);

    if(RetVal != 0)
    {
        /* Error detected, remove temp file. */
        file_delete(img->tmpfpath);
    }

  //  SysTickEnd = ud_gettickcount();

   // ud_log_i("Tstart=%lld, Tend=%lld, Telapse=%lld.", SysTickStart, SysTickEnd, SysTickEnd - SysTickStart);
    
    return RetVal;
}

int fota_calc_hex(const char *fpath)
{
    FILE *file;
    char line_buf[255 * 2 + 6 * 2 + 1];
    int size;

    if ((file = fopen(fpath, "r")) == NULL)
    {
        fota_error("load HEX file: \"%s\" fail", fpath);
        return -1;
    }
    
    for (size = 0; fgets(line_buf, sizeof(line_buf), file);)
    {
        if (cutspace(line_buf) <= 0)
        {
            continue;
        }
        
        if (line_buf[0] != ':' || line_buf[8] != '0')
        {
            continue;
        }
        
        /* excluding address & check sum */
        if (hex2byt(line_buf + 1) <= 0)
        {
            continue;
        }

        size += hex2byt(line_buf + 1);
    }


    if (!feof(file))
    {
        fota_error("access error in file %s", fpath);
        fclose(file);
        return -1;
    }
        
    fclose(file);
    return size;
}

void fota_show_img(ud_ImgLtf_t *pImg, int cnt)
{
   // img_sect_t *sect;
   ud_ImgSegLtf_t *pSeg;
    int i = 0;
    int m = 0;

    for (pSeg = (pImg)->segs, m = 0;
         (m < cnt || pSeg->size) && pSeg < (pImg)->segs + IMAGE_MAX_SECT;
         pSeg++, m++)
    {
        fota_info("image section %d, base=%08X, size=%08X(%d), offset=%08X(%d)",
                   ++i, pSeg->base, pSeg->size, pSeg->size, pSeg->offset, pSeg->offset);
    }
}


