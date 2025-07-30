/*
 * @Author: your name
 * @Date: 2022-04-21 19:28:02
 * @LastEditTime: 2022-04-22 13:47:15
 * @LastEditors: Please set LastEditors
 * @Description: 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 * @FilePath: \PKI_futian28Pin\app\interface\fota\fota_sign_verify.c
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <errno.h>
#include <dirent.h>
#include "file.h"
#include "dir.h"
#include "fota.h"
#include "fota_prot.h"
#include "bcd.h"
#include "../pki/pki.h"
#include "../pki/ioTSecuSrv/include/cryptoBoxie.h"
#include "../pki/ioTSecuSrv/include/ioTSecuSrv_check_self.h"
#include "openssl/sha.h"
#include "cJSON.h"
#include "minizip.h"

#define MAX_DATA_LEN 1024

void fota_str_to_hex(uint8_t *str, int len, uint8_t *hex)
{
    int h1 = 0, h2 = 0;
    int i;

    for (i = 0; i < len; i=i+2)
    {

      if(str[i]>='0' && str[i]<='9') h1=str[i]-'0';
      else if(str[i]>='A' && str[i]<='Z') h1=str[i]-'A'+0x0A;
      else if(str[i]>='a' && str[i]<='z') h1=str[i]-'a'+0x0a; 
        
	 if(str[i+ 1]>='0' && str[i+1]<='9') h2=str[i+1]-'0';
     else if(str[ i+1]>='A' && str[i+1]<='Z') h2=str[ i+1]-'A'+0x0A;
	 else if(str[i+1]>='a' && str[i+1]<='z') h2=str[i+1]-'a'+0x0a; 

      hex[i/2] = h1 * 16 + h2;
    }
}

int fota_sha256(const char *path, uint8_t *sha256hex)
{
    SHA256_CTX sha256_ctx;
    FILE *fp = NULL;
    unsigned char SHA256result[SHA256_DIGEST_LENGTH];
    char DataBuff[MAX_DATA_LEN];
    int len;

    if (!path || !sha256hex)
    {
        ERROR("para path[0x%x] or sha256hex[0x%x] is NULL", path, sha256hex);
        return -1;
    }

    fp = fopen(path, "rb"); //打开文件
    if (fp)
    {
        SHA256_Init(&sha256_ctx);

        while (!feof(fp))
        {
            memset(DataBuff, 0x00, sizeof(DataBuff));

            len = fread(DataBuff, 1, MAX_DATA_LEN, fp);
            if (len)
            {
                SHA256_Update(&sha256_ctx, DataBuff, len); //将当前文件块加入并更新SHA256
            }
        }

        SHA256_Final(SHA256result, &sha256_ctx); //获取SHA256
        memcpy(sha256hex, SHA256result, SHA256_DIGEST_LENGTH);

        INFOR("SHA256 for file[%s]", path);
        IDUMP("file SHA256 1", (uint8_t *)SHA256result, SHA256_DIGEST_LENGTH);
        fclose(fp);
    }
    else
    {
        ERROR("file[%s] open failed.%s", path, strerror(errno));
        return -1;
    }

    return 0;
}

char *fota_sign_get_sha256(cJSON *jsign)
{
    cJSON *objp = NULL;
    cJSON *obj = NULL;

    if ((objp = cJSON_GetObjectItem(jsign, "parameter")) == NULL || (obj = cJSON_GetObjectItem(objp, "inData")) == NULL)
    {
        ERROR("get parameter[0x%x] or inData[0x%x] is NULL from jsign", objp, obj);
        return NULL;
    }
    if (obj->type != cJSON_String)
    {
        ERROR("get inData succeed but type isn't string", obj->type);
        return NULL;
    }

    return obj->valuestring;
}

int fota_sign_get_sha256hex(cJSON *jsign, uint8_t *sha256hex)
{
    int len = 0;
    char *sha256str = fota_sign_get_sha256(jsign);

    if (!sha256str)
    {
        ERROR("get sha256str error");
        return -1;
    }
    len = strlen(sha256str);
    if (len != 64)
    {
        ERROR("fota sign's sha256str len[%d] error", len);
    }
    len = (len > 64) ? 64 : len;
    fota_str_to_hex((uint8_t *)sha256str, len, sha256hex);

    return 0;
}

char *fota_sign_get_pubkey(cJSON *jsign)
{
    cJSON *obj = NULL;

    if ((obj = cJSON_GetObjectItem(jsign, "publickey")) == NULL)
    {
        ERROR("get publickey[0x%x] is NULL from jsign", obj);
        return NULL;
    }
    if (obj->type != cJSON_String)
    {
        ERROR("get publickey succeed but type isn't string", obj->type);
        return NULL;
    }

    return obj->valuestring;
}

char *fota_sign_get_sign(cJSON *jsign)
{
    cJSON *obj = NULL;

    if ((obj = cJSON_GetObjectItem(jsign, "sign")) == NULL)
    {
        ERROR("get sign[0x%x] is NULL from jsign", obj);
        return NULL;
    }
    if (obj->type != cJSON_String)
    {
        ERROR("get sign succeed but type isn't string", obj->type);
        return NULL;
    }

    return obj->valuestring;
}

int fota_sign_verify(const char *signpath, uint8_t *pkgsha256hex)
{
    int ret = 0;
    uint8_t *jsonbuf = NULL;
    unsigned int jsonlen = 0;
    int fsz = 0;

    if (!signpath || !pkgsha256hex)
    {
        ERROR("para signpath[0x%x] or pkgsha256hex[0x%x] is NULL", signpath, pkgsha256hex);
        return -1;
    }

    fsz = file_size(signpath);
    jsonlen = (fsz > 0) ? (32 + 4 * (fsz / 4)) : 0;
    if (jsonlen > 0 && (jsonbuf = calloc(1, jsonlen)))
    {
        if (!file_read(signpath, jsonbuf, &jsonlen))
        {
            cJSON *jsign = cJSON_Parse((const char *)jsonbuf);
            if (jsign)
            {
                int res = 0;
                char *signdat = fota_sign_get_sign(jsign);
                int signlen = 0;
                char *srcdat = fota_sign_get_sha256(jsign);
                int srclen = 0;
                char *certdat = fota_sign_get_pubkey(jsign);
                int certlen = 0;
                uint8_t sha256hex[64] = {0};

                if (srcdat)
                {
                    int len = strlen(srcdat);

                    if (len != 64)
                    {
                        ERROR("fota sign's sha256str len[%d] error", len);
                    }
                    len = (len > 64) ? 64 : len;
                    fota_str_to_hex((uint8_t *)srcdat, len, sha256hex);
                }

                if (memcmp(pkgsha256hex, sha256hex, 32))
                {
                    ERROR("pkg&sign sha256hex is not match");
                    IDUMP("pkgsha256hex", pkgsha256hex, 32);
                    IDUMP("sha256hex", sha256hex, 32);
                    ret = -1;
                }
                else if (signdat && srcdat && certdat)
                {
                    signlen = strlen(signdat);
                    srclen = strlen(srcdat);
                    certlen = strlen(certdat);
                    res = szitrus_verify("PKCS1#Padding", signdat, signlen, &srcdat, &srclen, "text", &certdat, &certlen);
                    if (res)
                    {
                        ERROR("szitrus_verify failed(%d)", res);
                        ret = -1;
                    }
                    else
                    {
                        INFOR("szitrus_verify succeed");
                    }
                }
                else
                {
                    ERROR("json get signdat[0x%x] or srcdat[0x%x] or certdat[0x%x] is NULL", signdat, srcdat, certdat);
                    ret = -1;
                }

                cJSON_Delete(jsign);
            }
            else
            {
                ERROR("sign data json parse failed");
                ret = -1;
            }
        }
        else
        {
            ERROR("file[%s] read error", signpath);
            ret = -1;
        }
        free(jsonbuf);
    }
    else
    {
        ERROR("file[%s] size[%d] or calloc size[%d] is error", signpath, fsz, jsonlen);
        return -1;
    }

    return ret;
}

int fota_pkg_sign_verify(const char *signpath, const char *pkgpath)
{
    uint8_t pkgsha256hex[64] = {0};

    if (!signpath || !pkgpath)
    {
        ERROR("para signpath[0x%x] or pkgpath[0x%s] is NULL", signpath, pkgpath);
        return -1;
    }

    if (!fota_sha256(pkgpath, pkgsha256hex))
    {
        return fota_sign_verify(signpath, pkgsha256hex);
    }

    return -1;
}

int fota_dir_file_read(const char *path, char *tbl, int tblsz, int tblno)
{
    int cnt = 0;
    DIR *dir;
    struct dirent *dent;
    char *fpath = tbl;

    if ((dir = opendir(path)) == NULL)
    {
        ERROR("open directory fail: %s", strerror(errno));
        return -1;
    }

    for (cnt = 0; (dent = readdir(dir)) != NULL && cnt < tblno;)
    {
        if (dent->d_type == DT_REG)
        {
            if (strlen(path) + strlen(dent->d_name) + 1 < tblsz)
            {
                struct stat fstat;

                strcpy(fpath, path);
                if (path[strlen(path) - 1] != '/')
                {
                    strcat(fpath, "/");
                }
                strcat(fpath, dent->d_name);

                if (stat(fpath, &fstat) < 0)
                {
                    ERROR("file %s stat error: %s", tbl, strerror(errno));
                    continue;
                }

                fpath += tblsz;
                cnt += 1;
                continue;
            }

            ERROR("file name '%s/%s' is too long, it's ignored", path, dent->d_name);
        }
    }

    closedir(dir);

    return cnt;
}

#define FOTA_REQ_DFR_SZ        256
#define FOTA_REQ_DFR_NO        4
int fota_upgpkg_sign_file_find(const char *path, char *pkg, char *sign)
{
    char ftbl[FOTA_REQ_DFR_NO * FOTA_REQ_DFR_SZ] = {0};
    int i, fno = 0;
    const char *sfxpkg = ".zip";
    const char *sfxsign = ".txt";

    if (!path || !pkg || !sign)
    {
        ERROR("para path[0x%x] or pkg[0x%x] or sign[0x%x] is NULL", path, pkg, sign);
        return -1;
    }

    pkg[0] = 0;
    sign[0] = 0;
    fno = fota_dir_file_read(path, ftbl, FOTA_REQ_DFR_SZ, FOTA_REQ_DFR_NO);
    for (i = 0; i < fno; i++)
    {
        INFOR("fota file[%d][%s]", i, ftbl + i * FOTA_REQ_DFR_SZ);
    }
    if (fno == 2)
    {
        for (i = 0; i < fno; i++)
        {
            char *pstr = ftbl + i * FOTA_REQ_DFR_SZ;
            // find pkg.zip
            if ((strlen(pstr) > strlen(sfxpkg)) && !pkg[0] &&
                (!strcmp(pstr + strlen(pstr) - strlen(sfxpkg), sfxpkg)))
            {
                strcpy(pkg, pstr);
            }
            // find sign.txt
            else if ((strlen(pstr) > strlen(sfxsign)) && !sign[0] &&
                     (!strcmp(pstr + strlen(pstr) - strlen(sfxsign), sfxsign)))
            {
                strcpy(sign, pstr);
            }
        }
        if (!pkg[0] || !sign[0])
        {
            ERROR("fota dir[%s] find pkg[%s] or sign[%s] is NULL", path, pkg, sign);
            return -1;
        }
    }
    else
    {
        ERROR("fota dir[%s] fileno[%d] isn't 2[zip&txt]", path, fno);
        return -1;
    }

    return 0;
}

int fota_pkg_pki_verify(const char *path, char *fpkg)
{
    char fsign[256] = {0};

    if (!path || !fpkg)
    {
        ERROR("para path[0x%x] or fpkg[0x%x] is NULL", path, fpkg);
        return -1;
    }

    if (!fota_upgpkg_sign_file_find(path, fpkg, fsign))
    {
        return fota_pkg_sign_verify(fsign, fpkg);
    }
    else
    {
        return -1;
    }

    return 0;
}

int fota_sha256_test(int argc, const char **argv)
{
    if (argc != 1)
    {
        shellprintf(" usage: fsha256 <file path>\r\n");
        return -1;
    }
    SHA256_CTX sha256_ctx;
    FILE *fp = NULL;
    char strFilePath[256] = {0};
    // const char *strFilePath = argv[0];
    unsigned char SHA256result[SHA256_DIGEST_LENGTH];
    char DataBuff[MAX_DATA_LEN];
    int len;

    strcpy(strFilePath, argv[0]);
    fp = fopen(strFilePath, "rb"); //打开文件
    shellprintf(" file path:%s\r\n", strFilePath);
    shellprintf(" file[%s][%d] %s exists. fp[%x]\r\n", strFilePath, file_size(strFilePath),
                file_exists(strFilePath) ? "is" : "isn't", fp ? fp : 0);

    if (fp)
    {
        SHA256_Init(&sha256_ctx);

        while (!feof(fp))
        {
            memset(DataBuff, 0x00, sizeof(DataBuff));

            len = fread(DataBuff, 1, MAX_DATA_LEN, fp);
            if (len)
            {
                SHA256_Update(&sha256_ctx, DataBuff, len); //将当前文件块加入并更新SHA256
            }
        }

        SHA256_Final(SHA256result, &sha256_ctx); //获取SHA256

        shellprintf(" SHA256 for file[%s]\r\n", strFilePath);
        IDUMP("file SHA256 1", (uint8_t *)SHA256result, SHA256_DIGEST_LENGTH);
        fclose(fp);
    }
    else
    {
        shellprintf(" file[%s] open failed.%s\r\n", strFilePath, strerror(errno));
    }

    return 0;
}

int fota_sign_load(int argc, const char **argv)
{
    if (argc != 1 && argc != 2)
    {
        shellprintf(" usage: fsignload <file path> <verify>\r\n");
        return -1;
    }
    uint8_t *jsonbuf = NULL;
    unsigned int jsonlen = 0;
    int fsz = file_size(argv[0]);
    shellprintf(" file[%s] size is %d\r\n", argv[0], fsz);
    jsonlen = (fsz > 0) ? (32 + 4 * (fsz / 4)) : 0;
    shellprintf(" calloc size is %d\r\n", jsonlen);
    if (jsonlen > 0 && (jsonbuf = calloc(1, jsonlen)))
    {
        if (!file_read(argv[0], jsonbuf, &jsonlen))
        {
            char *jsignstr = NULL, *pstr = NULL;
            cJSON *jsign = cJSON_Parse((const char *)jsonbuf);
            if(!jsign)
            {
                shellprintf(" sign data json parse failed\r\n");
            }
            else
            {
                int res = 0;
                char *signd = NULL;
                int signl = 0;
                char *src = NULL;
                int srclen = 0;
                char *certbuf = NULL;
                int certbuflen = 0;
                if ((jsignstr = cJSON_PrintBuffered(jsign, jsonlen * 2, 1)))
                {
                    shellprintf(" jsign data[%d]\r\n", strlen((const char *)jsignstr));
                    printf("%s\r\n", jsignstr);
                    shellprintf(" jsign data\r\n");
                    free(jsignstr);
                }
                if ((pstr = fota_sign_get_sha256(jsign)))
                {
                    src = pstr;
                    srclen = strlen(pstr);
                    shellprintf(" ----------------jsign sha256[%d]\r\n", strlen((const char *)pstr));
                    printf("%s\r\n", pstr);
                    uint8_t sha256hex[64] = {0};
                    int len = strlen(pstr);
                    len = (len > 64) ? 64 : len;
                    fota_str_to_hex((uint8_t *)pstr, len, sha256hex);
                    IDUMP("sign sha256 hex", sha256hex, 32);
                    shellprintf(" ----------------jsign sha256\r\n");
                }
                else
                {
                    shellprintf(" ----------------jsign sha256 get NULL\r\n");
                }
                if ((pstr = fota_sign_get_pubkey(jsign)))
                {
                    certbuf = pstr;
                    certbuflen = strlen(pstr);
                    shellprintf(" ----------------jsign pubkey[%d]\r\n", strlen((const char *)pstr));
                    printf("%s\r\n", pstr);
                    shellprintf(" ----------------jsign pubkey\r\n");
                }
                else
                {
                    shellprintf(" ----------------jsign pubkey get NULL\r\n");
                }
                if ((pstr = fota_sign_get_sign(jsign)))
                {
                    signd = pstr;
                    signl = strlen(pstr);
                    shellprintf(" ----------------jsign sign[%d]\r\n", strlen((const char *)pstr));
                    printf("%s\r\n", pstr);
                    shellprintf(" ----------------jsign sign\r\n");
                }
                else
                {
                    shellprintf(" ----------------jsign sign get NULL\r\n");
                }
                if (argc == 2 && argv[1][0] == '1' && signd && src && certbuf)
                {
                    res = szitrus_verify("PKCS1#Padding", signd, signl, &src, &srclen, "text", &certbuf, &certbuflen);
                    if (res)
                    {
                        shellprintf("shell cmd verify failed(%d)\r\n", res);
                    }
                    else
                    {
                        shellprintf("shell cmd verify succeed\r\n");
                    }
                }
                cJSON_Delete(jsign);
            }
        }
        else
        {
            shellprintf(" calloc[%d] is failed\r\n", jsonlen);
        }
        free(jsonbuf);
    }
    else
    {
        shellprintf(" file[%s] size is 0\r\n", argv[0]);
    }

    return 0;
}

#define FOTA_DFR_SZ            256
#define FOTA_DFR_NO            10
#include "minizip.h"
int fota_dfr_test(int argc, const char **argv)
{
    char ftbl[FOTA_DFR_NO * FOTA_DFR_SZ] = {0};
    int i, fno = 0;

    if (argc != 1)
    {
        shellprintf(" usage: fdfr <file path>\r\n");
        return -1;
    }

    shellprintf(" fota dir[%s]\r\n", argv[0]);
    fno = fota_dir_file_read(argv[0], ftbl, FOTA_DFR_SZ, FOTA_DFR_NO);
    shellprintf(" fota dir[%s] fileno[%d]\r\n", argv[0], fno);
    for (i = 0; i < fno; i++)
    {
        shellprintf(" fota file[%d][%s]\r\n", i, ftbl + i * FOTA_DFR_SZ);
    }
    {
        char pkg[256] = {0};
        char sign[256] = {0};
        if(!fota_upgpkg_sign_file_find(argv[0], pkg, sign))
        {
            if (miniunz(pkg, FOTA_REQ_ROOT) != 0)
            {
                ERROR("unzip fota file \"%s\" fail", pkg);
            }
            else
            {
                INFOR("unzip fota file \"%s\" succeed", pkg);
            }
        }
    }

    return 0;
}

int fota_sign_verify_init(void)
{
    int ret = 0;

    ret |= shell_cmd_register("fsha256", fota_sha256_test,  "fota SHA256 test");
    ret |= shell_cmd_register("fsignload", fota_sign_load,  "fota sign load test");
    ret |= shell_cmd_register("fdfr", fota_dfr_test,  "fota dir file read test");

    return ret;
}
