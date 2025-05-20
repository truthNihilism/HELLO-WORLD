
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/times.h>
#include <ctype.h>
#include "init.h"
#include "log_038.h"
#include "shell_api.h"
#include "fota.h"
#include "xml.h"
#include "fota_foton.h"
#include "fota_api.h"
#include "com_app_def.h"
#include "file.h"
#include "fota_log.h"
#include "fota_prot.h"
#include "fota_upgst_dat.h"
#include "dev_api.h"
#include "cfg_api.h"
#include "minizip.h"
#include "bcd.h"

#define FOR_EACH_FOTAECU(ecu, fota) \
    for (ecu = (fota)->ecu; ecu->fota && ecu < (fota)->ecu + FOTA_MAX_ECU; ecu++)
#define FOR_EACH_VEROFLST(ver, lst, max) \
    for (ver = (lst); ver->ecu && ver < (lst) + (max); ver++)
#define FOR_EACH_FOTABUS(bus, fota) \
    for (bus = (fota)->bus; bus->port && bus < (fota)->bus + FOTA_MAX_BUS; bus++)
#define FOR_EACH_BUSECU(ecu, bus) \
    for (ecu = (bus)->ecu; ecu->name[0] && ecu < (bus)->ecu + FOTA_MAX_ECU; ecu++)
#define FOR_EACH_FOTAITEM(item, fota) \
    for (item = (fota)->item; item->port && item < (fota)->item + FOTA_MAX_ECU; item++)

#define ECU_VALID(ecu)  ((ecu)->fota)
#define VER_VALID(ver)  ((ver)->ecu)
int ecu_percent = 0;
int ecu_load_size = 0;
int ecu_is_rollback = 0;
extern int rollback_flag;
extern void fota_hmi_upgrade_status_set(int status);

int ecu_count = 0;
unsigned char fota_upg_done = 0;
unsigned char tbox_selfupgrade_flag = 0 ;
int cgw_31flag = 0;
extern unsigned char fota_ecu_uds_err_code;
int sizeofcgw = 0;

/**
 * @brief for ECM_PDV1
 * The pre-programming and post-programming steps differ from the standard brush specification
 * Programming steps differ from standard brush specifications
 */
#define ECU_NAME_ECM_PDV1       "ECM4F20TCCN6"
//plaintext from Core_Tprot_SymmetricAuth_customer_P_2046.pdf
#define HASH_PLAINTEXT_ECM_PDV1 "\x46\x96\x51\xFB\xA0\x54\xAB\x4D\x9B\x86\x84\xD8\xBA\x4E\xF3\x21"

/**
 * @brief for ECM 8AT
 * The pre-programming and post-programming steps are the same as standard brush specifications
 * Programming steps differ from standard brush specifications
 */
#define ECU_NAME_ECM_8AT        "E04F20TC17CN6"//"E4F20TC12CN6"
//plaintext from Core_Tprot_SymmetricAuth_customer_p2256.pdf
#define HASH_PLAINTEXT_ECM_8AT  "\x73\x0B\x64\x34\xF2\xC3\x91\xBD\x1D\x39\x0A\x66\xD3\x89\x8E\x5C"
int block_size[5] = {0x1C000, 0x200000, 0x180000, 0x200000, 0x40000};
int ecm_8at_app_size = 0x5DC000;

#if 1
static int fota_ecu_match(fota_ecu_t *ecu, item_info_t *item)
{
    char ver[128] = {0};
    int len = 0;
    const char *verstr = NULL;
    char *pstr = NULL;
    int pidx = 0;

    if ((len = ecu->fota->hwver((uint8_t *)ver, sizeof(ver), item->system_hw_did, item->vendor_hw_did)) <= 0)
    {
        fota_error("get HW version of ECU(%s) fail", ecu->name);
        return -1;
    }

    verstr = ecu->fota->verstr((uint8_t *)ver, len);

    // Compare the hardware version numbers read from THE XML and UDS
    if (strcmp(ecu->hw_ver, verstr) != 0)
    {
        fota_info("ecu %s src hw version:%s, ecu %s real hw version:%s", ecu->name, ecu->hw_ver, ecu->name, verstr);

        if ((pstr = strchr((const char *)verstr, '*')) != NULL)
        {
            pidx = (int)(pstr - verstr);
            if (pidx > 0 && pidx < strlen(verstr))
            {
                if (strncmp((const char *)ecu->hw_ver, (const char *)verstr, pidx) == 0 ||
                    strcmp((const char *)ecu->hw_ver, (const char *)verstr + pidx + 1) == 0)
                {
                    fota_info("hw re-check success");
                    goto swver_check;
                }
            }
            else if (pidx == 0)
            {
                if (strcmp((const char *)ecu->hw_ver, (const char *)verstr + 1) == 0)
                {
                    fota_info("hw re-check success");
                    goto swver_check;
                }
            }
        }

        fota_error("can't match HW version of ECU(%s), need: %s, read: %s",
                   ecu->name, ecu->hw_ver, verstr);
        return -1;
    }

swver_check:
    // if ecu not support rollback,don't need match SW version
    if (rollback_flag != 0)
    {
        return 0;
    }

    memset(ver, 0, sizeof(ver));
    if ((len = ecu->fota->swver((uint8_t *)ver, sizeof(ver), item->system_sw_did, item->vendor_sw_did)) <= 0)
    {
        fota_error("get SW version of ECU(%s) fail", ecu->name);
        return -1;
    }

    verstr = ecu->fota->verstr((uint8_t *)ver, len);
    // Matches the ECU name of XML and UDS, and compares the current software version number of UDS and XML
    if (strcmp((const char *)ecu->src.ver, (const char *)verstr) != 0)
    {
        fota_info("ecu %s src sw version:%s, ecu %s real sw version:%s", ecu->name, ecu->src.ver, ecu->name, verstr);

        if ((pstr = strchr((const char *)verstr, '*')) != NULL)
        {
            pidx = (int)(pstr - verstr);
            if (pidx > 0 && pidx < strlen(verstr))
            {
                if (strncmp((const char *)ecu->src.ver, (const char *)verstr, pidx) == 0 ||
                    strcmp((const char *)ecu->src.ver, (const char *)verstr + pidx + 1) == 0)
                {
                    fota_info("sw re-check success");
                    return 0;
                }
            }
            else if (pidx == 0)
            {
                if (strcmp((const char *)ecu->src.ver, (const char *)verstr + 1) == 0)
                {
                    fota_info("sw re-check success");
                    return 0;
                }
            }
        }

        fota_error("can't match SW version of ECU(%s), need: %s, read: %s",
                   ecu->name, ecu->src.ver, verstr);
        return -1;
    }

    return 0;
}
#endif

int foton_ecm_percent_proc(fota_ecu_t *ecu, int txlen, int *load_size)
{
    int total_percent = 0;
    static int tmp_per = -1;
    double temp = 0;

    *load_size += txlen;
    temp = (*load_size) * 1.0 /ecu->fota->hex_size[ecu_count] *100;
    ecu_percent = (int)temp;

    if (ecu_load_size == 0 || *load_size > ecu_load_size)
    {
        ecu_load_size = *load_size;
        ecu->fota->curr += (ecu_is_rollback ? 0 : txlen);
    }
    temp = ecu->fota->curr * 1.0 / ecu->fota->total *100;
    total_percent = (int)temp;
    if (tmp_per != ecu_percent)
    {
        fota_info("percent show ecu_per:%d--%d total_per:%d ecu_size[%d]:%d-%d total_size:%d-%d",
                  tmp_per, ecu_percent,
                  total_percent,
                  ecu_count, *load_size, ecu->fota->hex_size[ecu_count],
                  ecu->fota->curr, ecu->fota->total);
        tmp_per = ecu_percent == 100 ? -1 : ecu_percent;
    }

    if (tbox_selfupgrade_flag == 1)
    {
        if (total_percent >= 90)
        {
            total_percent = 90;
        }
    }

    if (ecu->fota->callback && ecu->fota->callback(FOTA_EVENT_PROCESS, total_percent))
    {
        fota_error("transfer is canceled by call back");
        return -1;
    }

    return 0;
}
int foton_ecm_upgrade(fota_ecu_t *ecu, FILE *pTempFile, ud_ImgLtf_t *pImg)
{
    int blk_idx = 0;
    int load_size = 0;
    ud_ImgSegLtf_t *pSeg = NULL;

    fota_info("ECM flash start");

    for (blk_idx = 0; blk_idx < 5; blk_idx++)
    {
        int file_offset;
        int FF_len;
        int dlen;
        int plen;
        int cmd_len = 0;
        uint8_t cmd_data[32] = {0};

        pSeg = pImg->segs + blk_idx;

        if (blk_idx == 0)
        {
            fota_info("block CB flash start");
            cmd_len = 0;
            cmd_data[cmd_len++] = 0xFF;
            cmd_data[cmd_len++] = 0x00;
            cmd_data[cmd_len++] = 0x01;
            cmd_data[cmd_len++] = 0x00;
            //step 4
            if (fota_uds_request(0, 0x31, 0x01, cmd_data, cmd_len, 60) != 0 ||
                fota_uds_result(cmd_data, sizeof(cmd_data)) != 3 ||
                cmd_data[0] != 0xff || cmd_data[1] != 0 || cmd_data[2] != 0)
            {
                fota_error("block CB earse error");
                return -1;
            }
            ecu->rback = 1;
            //step 5
            if ((plen = fota_uds_req_download(pSeg->base, pSeg->size, 0)) <= 0)
            {
                fota_error("request download for section %d fail", blk_idx);
                return -1;
            }
            //step 6
            file_offset = pSeg->offset;
            dlen = pSeg->size;
            while (dlen > 0)
            {
                int tlen = dlen > plen ? plen : dlen;

                fota_debug("transfering data, length = %d...", tlen);

                // if(fota_uds_trans_data_file(pTempFile,pSeg->offset,tlen) != 0)
                if (fota_uds_trans_data_file(pTempFile, file_offset, tlen) != 0)
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
                dlen -= tlen;
                file_offset += tlen;
                if (foton_ecm_percent_proc(ecu, tlen, &load_size))
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
            }
            //step 7
            if (fota_uds_trans_exit() != 0)
            {
                fota_error("transfer exit for section %d fail", blk_idx);
                return -1;
            }
            //step 8
            cmd_len = 0;
            cmd_data[cmd_len++] = 0x02;
            cmd_data[cmd_len++] = 0x02;
            cmd_data[cmd_len++] = 0x01;
            cmd_data[cmd_len++] = 0x00;
            if (fota_uds_request(0, 0x31, 0x01, cmd_data, cmd_len, 60) != 0 ||
                fota_uds_result(cmd_data, sizeof(cmd_data)) != 3 ||
                cmd_data[0] != 0x02 || cmd_data[1] != 0x02 || cmd_data[2] != 0x00)
            {
                fota_error("block CB checksum error");
                return -1;
            }
            fota_info("block CB flash succeed");
        }
        else if (blk_idx == 1)
        {
            cmd_len = 0;
            cmd_data[cmd_len++] = 0xFF;
            cmd_data[cmd_len++] = 0x00;
            cmd_data[cmd_len++] = 0x01;
            cmd_data[cmd_len++] = 0x01;
            //step 9
            if (fota_uds_request(0, 0x31, 0x01, cmd_data, cmd_len, 60) != 0 ||
                fota_uds_result(cmd_data, sizeof(cmd_data)) != 3 ||
                cmd_data[0] != 0xff || cmd_data[1] != 0 || cmd_data[2] != 0)
            {
                fota_error("block ASW earse error");
                return -1;
            }
            fota_info("block ASW0 flash start");
            //step 10
            FF_len = block_size[blk_idx] > pSeg->size ? block_size[blk_idx] - pSeg->size : 0;
            if ((plen = fota_uds_req_download(pSeg->base, block_size[blk_idx], 0)) <= 0)
            {
                fota_error("request download for section %d fail", blk_idx);
                return -1;
            }
            //step 11
            file_offset = pSeg->offset;
            dlen = pSeg->size;
            while (dlen > 0)
            {
                int tlen = dlen > plen ? plen : dlen;

                fota_debug("transfering data, length = %d...", tlen);

                // if(fota_uds_trans_data_file(pTempFile,pSeg->offset,tlen) != 0)
                if (fota_uds_trans_data_file(pTempFile, file_offset, tlen) != 0)
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
                dlen -= tlen;
                file_offset += tlen;
                if (foton_ecm_percent_proc(ecu, tlen, &load_size))
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
            }
            while (FF_len)
            {
                int tlen = FF_len > plen ? plen : FF_len;

                fota_debug("transfering data, length = %d...", tlen);

                if (fota_uds_trans_data_0xFF(tlen) != 0)
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
                FF_len -= tlen;
                if (foton_ecm_percent_proc(ecu, tlen, &load_size))
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
            }
            //step 12
            if (fota_uds_trans_exit() != 0)
            {
                fota_error("transfer exit for section %d fail", blk_idx);
                return -1;
            }
            fota_info("block ASW0 flash succeed");
        }
        else if (blk_idx == 2)
        {
            fota_info("block ASW1 flash start");
            //step 13
            FF_len = block_size[blk_idx] > pSeg->size ? block_size[blk_idx] - pSeg->size : 0;
            if ((plen = fota_uds_req_download(pSeg->base, block_size[blk_idx], 0)) <= 0)
            {
                fota_error("request download for section %d fail", blk_idx);
                return -1;
            }
            //step 14
            file_offset = pSeg->offset;
            dlen = pSeg->size;
            while (dlen > 0)
            {
                int tlen = dlen > plen ? plen : dlen;

                fota_debug("transfering data, length = %d...", tlen);

                // if(fota_uds_trans_data_file(pTempFile,pSeg->offset,tlen) != 0)
                if (fota_uds_trans_data_file(pTempFile, file_offset, tlen) != 0)
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
                dlen -= tlen;
                file_offset += tlen;
                if (foton_ecm_percent_proc(ecu, tlen, &load_size))
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
            }
            while (FF_len)
            {
                int tlen = FF_len > plen ? plen : FF_len;

                fota_debug("transfering data, length = %d...", tlen);

                if (fota_uds_trans_data_0xFF(tlen) != 0)
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
                FF_len -= tlen;
                if (foton_ecm_percent_proc(ecu, tlen, &load_size))
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
            }
            //step 15
            if (fota_uds_trans_exit() != 0)
            {
                fota_error("transfer exit for section %d fail", blk_idx);
                return -1;
            }
            //step 16
            cmd_len = 0;
            cmd_data[cmd_len++] = 0x02;
            cmd_data[cmd_len++] = 0x02;
            cmd_data[cmd_len++] = 0x01;
            cmd_data[cmd_len++] = 0x01;
            if (fota_uds_request(0, 0x31, 0x01, cmd_data, cmd_len, 60) != 0 ||
                fota_uds_result(cmd_data, sizeof(cmd_data)) != 3 ||
                cmd_data[0] != 0x02 || cmd_data[1] != 0x02 || cmd_data[2] != 0x00)
            {
                fota_error("block ASW1 checksum error");
                return -1;
            }
            fota_info("block ASW1 flash succeed");
        }
        else if (blk_idx == 3)
        {
            cmd_len = 0;
            cmd_data[cmd_len++] = 0xFF;
            cmd_data[cmd_len++] = 0x00;
            cmd_data[cmd_len++] = 0x01;
            cmd_data[cmd_len++] = 0x02;
            //step 17
            if (fota_uds_request(0, 0x31, 0x01, cmd_data, cmd_len, 60) != 0 ||
                fota_uds_result(cmd_data, sizeof(cmd_data)) != 3 ||
                cmd_data[0] != 0xff || cmd_data[1] != 0 || cmd_data[2] != 0)
            {
                fota_error("block DS0+VDS earse error");
                return -1;
            }
            fota_info("block DS0 flash start");
            //step 18
            FF_len = block_size[blk_idx] > pSeg->size ? block_size[blk_idx] - pSeg->size : 0;
            if ((plen = fota_uds_req_download(pSeg->base, block_size[blk_idx], 0)) <= 0)
            {
                fota_error("request download for section %d fail", blk_idx);
                return -1;
            }
            //step 19
            file_offset = pSeg->offset;
            dlen = pSeg->size;
            while (dlen > 0)
            {
                int tlen = dlen > plen ? plen : dlen;

                fota_debug("transfering data, length = %d...", tlen);

                // if(fota_uds_trans_data_file(pTempFile,pSeg->offset,tlen) != 0)
                if (fota_uds_trans_data_file(pTempFile, file_offset, tlen) != 0)
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
                dlen -= tlen;
                file_offset += tlen;
                if (foton_ecm_percent_proc(ecu, tlen, &load_size))
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
            }
            while (FF_len)
            {
                int tlen = FF_len > plen ? plen : FF_len;

                fota_debug("transfering data, length = %d...", tlen);

                if (fota_uds_trans_data_0xFF(tlen) != 0)
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
                FF_len -= tlen;
                if (foton_ecm_percent_proc(ecu, tlen, &load_size))
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
            }
            //step 20
            if (fota_uds_trans_exit() != 0)
            {
                fota_error("transfer exit for section %d fail", blk_idx);
                return -1;
            }
            fota_info("block DS0 flash succeed");
        }
        else
        {
            fota_info("block VDS flash start");
            //step 21
            FF_len = block_size[blk_idx] > pSeg->size ? block_size[blk_idx] - pSeg->size : 0;
            if ((plen = fota_uds_req_download(pSeg->base, block_size[blk_idx], 0)) <= 0)
            {
                fota_error("request download for section %d fail", blk_idx);
                return -1;
            }
            //step 22
            file_offset = pSeg->offset;
            dlen = pSeg->size;
            while (dlen > 0)
            {
                int tlen = dlen > plen ? plen : dlen;

                fota_debug("transfering data, length = %d...", tlen);

                // if(fota_uds_trans_data_file(pTempFile,pSeg->offset,tlen) != 0)
                if (fota_uds_trans_data_file(pTempFile, file_offset, tlen) != 0)
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
                dlen -= tlen;
                file_offset += tlen;
            }
            while (FF_len)
            {
                int tlen = FF_len > plen ? plen : FF_len;

                fota_debug("transfering data, length = %d...", tlen);

                if (fota_uds_trans_data_0xFF(tlen) != 0)
                {
                    fota_error("transfer data for section %d fail", blk_idx);
                    return -1;
                }
                FF_len -= tlen;
            }
            //step 23
            if (fota_uds_trans_exit() != 0)
            {
                fota_error("transfer exit for section %d fail", blk_idx);
                return -1;
            }
            //step 24
            cmd_len = 0;
            cmd_data[cmd_len++] = 0x02;
            cmd_data[cmd_len++] = 0x02;
            cmd_data[cmd_len++] = 0x01;
            cmd_data[cmd_len++] = 0x02;
            if (fota_uds_request(0, 0x31, 0x01, cmd_data, cmd_len, 60) != 0 ||
                fota_uds_result(cmd_data, sizeof(cmd_data)) != 3 ||
                cmd_data[0] != 0x02 || cmd_data[1] != 0x02 || cmd_data[2] != 0x00)
            {
                fota_error("block VDS checksum error");
                return -1;
            }
            fota_info("block VDS flash succeed");
        }
    }

    fota_info("ECM flash succeed");

    return 0;
}
void fota_ecm_seg_proc(ud_ImgLtf_t *pImg)
{
    ud_ImgLtf_t ud_img;
    ud_ImgSegLtf_t *pSeg;
    int idx = 0, i;

    memset(&ud_img, 0, sizeof(ud_img));
    ud_img.crc32 = pImg->crc32;
    strcpy(ud_img.tmpfpath, pImg->tmpfpath);
    ud_img.segs[0].base = 0x8001C000;
    ud_img.segs[1].base = 0x80200000;
    ud_img.segs[2].base = 0x80080000;
    ud_img.segs[3].base = 0x80400000;
    ud_img.segs[4].base = 0x80680000;

    fota_info("show img before find");
    fota_show_img(pImg, 5);
    for (i = 0; i < 5; i++)
    {
        idx = 0;
        FOR_EACH_IMGSECT(pSeg, pImg, 1)
        {
            idx++;
            if (ud_img.segs[i].base >= pSeg->base && ud_img.segs[i].base < (pSeg->base + pSeg->size))
            {
                ud_img.segs[i].size = pSeg->base + pSeg->size - ud_img.segs[i].base;
                ud_img.segs[i].size = ud_img.segs[i].size <= block_size[i] ? ud_img.segs[i].size : block_size[i];
                ud_img.segs[i].offset = ud_img.segs[i].base - pSeg->base + pSeg->offset;
                fota_info("ud_img.segs[%d] find in pImg->segs[%d]", i, idx);
                break;
            }
        }
    }
    memset(pImg, 0, sizeof(ud_ImgLtf_t));
    memcpy(pImg, &ud_img, sizeof(ud_img));
    fota_info("show img after find");
    fota_show_img(pImg, 5);
}
extern unsigned short check_sum_check;
static int fota_ecu_program(fota_ecu_t *ecu, fota_ver_t *ver, int erase, int *load_size)
{
    int ret = 0;
    //static fota_img_t img;
	static ud_ImgLtf_t pImg;
    static char fpath[256];
    int i;
   // img_sect_t *sect;
    FILE *pTempFile;
    ud_ImgSegLtf_t *pSeg;
    unsigned int offset_ecm = 0;
    double temp = 0;
    
    if (strlen(ecu->fota->root) + strlen(ver->fpath) >= sizeof(fpath))
    {
	    fota_error("file path \"%s\" + \"%s\" is too long(max %d)",
            ecu->fota->root, ver->fpath, sizeof(fpath) - 1);
		
        return -1;
    }
   
    strcpy(fpath, ecu->fota->root);
    strcat(fpath, ver->fpath);
    
    if (ver->img_load(fpath, &pImg, ver->img_attr) != 0)
    {
	    fota_error("load image file \"%s\" fail", fpath);
        return -1;
    }

    if ((pTempFile = fopen(pImg.tmpfpath, "r")) == NULL)
    {
        fota_error("load temp file: \"%s\" fail", pImg.tmpfpath);
        return -1;
    }

    fota_show_img(&pImg, 0);


    i = 0;
    FOR_EACH_IMGSECT(pSeg, &pImg, erase && ecu->fota->erase)
    {
        fota_info("erasing section %d, base=%X, size=%d...", ++i, 
            pSeg->base, pSeg->size);
        ecu->rback = 1;
        if(strcmp(ecu->name, "CGW") == 0)
        {
            cgw_31flag = 1;
            fota_info("CGW 31 NEED DELAED!");
        }
        if (ecu->fota->erase(pSeg->base, pSeg->size,0) != 0)
        {
            fota_error("erase fail");
            ret = -1;
            goto ecu_exit;
        }
    }

    i = 0;
    FOR_EACH_IMGSECT(pSeg, &pImg, 1)
    {
       // uint8_t *data = sect->data;
        int dlen = pSeg->size;
        int plen;

        fota_info("programing section %d, base=%X, size=%d...", ++i, 
            pSeg->base, pSeg->size);

        if ((plen = fota_uds_req_download(pSeg->base, pSeg->size,0)) <= 0)
        {
            fota_error("request download for section %d fail", i);
            ret = -1;
            goto ecu_exit;
        }

        check_sum_check = 0;
		fota_info("wxw  pSeg->offset = 0x%x",pSeg->offset);
		offset_ecm =  pSeg->offset;
        while (dlen > 0)
        {
            int tlen = dlen > plen ? plen : dlen, total_percent;
            static int tmp_per = -1;
         
            fota_debug("transfering data, length = %d...load size:%d", tlen, *load_size);

		    // if(fota_uds_trans_data_file(pTempFile,pSeg->offset,tlen) != 0)
		    if(fota_uds_trans_data_file(pTempFile,offset_ecm,tlen) != 0)
		    {
		        fota_error("transfer data for section %d fail", i);
                ret = -1;
                goto ecu_exit;
			}
            dlen -= tlen;
            offset_ecm += tlen ;
			*load_size += tlen;
			temp = (*load_size) * 1.0 /ecu->fota->hex_size[ecu_count] *100;
            ecu_percent  = (int)temp;
            if (ecu_load_size == 0 || *load_size > ecu_load_size)
            {
                ecu_load_size = *load_size;
                ecu->fota->curr += (ecu_is_rollback ? 0 : tlen);
            }
            temp = ecu->fota->curr * 1.0 / ecu->fota->total *100;
            total_percent = (int)temp;
            if (tmp_per != ecu_percent)
            {
                fota_info("percent show ecu_per:%d--%d total_per:%d ecu_size[%d]:%d-%d total_size:%d-%d",
                          tmp_per, ecu_percent,
                          total_percent,
                          ecu_count, *load_size, ecu->fota->hex_size[ecu_count],
                          ecu->fota->curr, ecu->fota->total);
                tmp_per = ecu_percent == 100 ? -1 : ecu_percent;
            }
           if(tbox_selfupgrade_flag == 1)
           {
               if(total_percent >= 90)
               {
                   total_percent = 90;
               }
           }
 
            if (ecu->fota->callback && ecu->fota->callback(FOTA_EVENT_PROCESS, total_percent))
            {
				fota_error( "transfer is canceled by call back");
                ret = -1;
                goto ecu_exit;
            }
        }

        if (fota_uds_trans_exit() != 0)
        {
			fota_error("transfer exit for section %d fail", i);
            ret = -1;
            goto ecu_exit;
        }
    }

    if (ecu->fota->check[1] && ecu->fota->check[1](0) != 0)
    {
        fota_error("1st check fail");
        ret = -1;
        goto ecu_exit;
    }

    if (ecu->fota->check[2] && ecu->fota->check[2](0) != 0)
    {
        fota_error("2nd check fail");
        ret = -1;
        goto ecu_exit;
    }

ecu_exit:
    fclose(pTempFile);

    return ret;
}
extern void uds_enable_session_maintenance(void);
extern void uds_disable_session_maintenance(void);
extern int fota_open_cgw(void);

//aodpc 原始函数定义在uds_cgw 中定义，K1 UDS 中无此函数定义，这里写一个空函数，只为编译通过，后续进一步讨论 just for TEST
int fota_open_cgw()
{
    return 0;
}

static int fota_ecu_write_fingerprints(void)
{
    time_t tmsec;
    struct tm tmnow;
    uint8_t udsData[16];

    time(&tmsec);
    localtime_r(&tmsec, &tmnow);
    tmnow.tm_year += 1900;
    tmnow.tm_mon += 1;
    fota_info("local time: %04d-%02d-%02d %02d:%02d:%02d", tmnow.tm_year, tmnow.tm_mon, tmnow.tm_mday, tmnow.tm_hour, tmnow.tm_min, tmnow.tm_sec);

    udsData[0]  = 0xf1;
    udsData[1]  = 0x84;
    udsData[2]  = bin2bcd_2dit(tmnow.tm_year / 100);
    udsData[3]  = bin2bcd_2dit(tmnow.tm_year);
    udsData[4]  = bin2bcd_2dit(tmnow.tm_mon);
    udsData[5]  = bin2bcd_2dit(tmnow.tm_mday);
    udsData[6]  = 0x66;
    udsData[7]  = 0x6F;
    udsData[8]  = 0x74;
    udsData[9]  = 0x6F;
    udsData[10] = 0x6E;
    udsData[11] = 0x33;
    udsData[12] = 0x32;
    udsData[13] = 0x76;
    udsData[14] = 0x63;
    udsData[15] = 0x75;

    if (fota_uds_request(0, 0x2E, 0, (uint8_t *)udsData, 16, 20) != 0)
    {
        return -1;
    }

    return 0;
}

static int fota_upgrade_prepare(fota_ecu_t *ecu)
{
    return (fota_uds_request(1, 0x10, 0x81, NULL, 0, 2) != 0 ||
        fota_uds_request(1, 0x10, 0x83, NULL, 0, 2) != 0 ||
        (ecu->fota->check[0] && ecu->fota->check[0](0) != 0) ||
    fota_uds_request(1, 0x85, 0x82, NULL, 0, 2) != 0 ||
    fota_uds_request(1, 0x28, 0x83, (uint8_t*)"\x01", 1, 2) != 0 ) ||
    fota_open_cgw();
}

static int fota_upgrade_excute(fota_ecu_t *ecu, fota_ver_t *ver)
{
    uint8_t seed[128], key[128];
    int key_size = 0, seed_size;
    int load_size = 0;
    
    if (fota_uds_request(0, 0x10, 0x02, NULL, 0, 3) != 0)
    {
		fota_error("enter program session for ECU(%s) fail", ecu->name);
        return -1;
    }
	sleep(3);

    if (fota_uds_request(0, 0x27, ecu->key_lvl, NULL, 0, 3) != 0 ||
        (seed_size = fota_uds_result(seed, sizeof(seed))) <= 0)
    {
        fota_error("request seed in level %d failed", ecu->key_lvl);
        return -1;
    }
    
    sleep(3);
    if (ecu->fota->security && 
    (key_size = ecu->fota->security(seed, ecu->key_par, key, sizeof(key),0)) <= 0)
    {
        fota_error("calculate key for ECU(%s) fail", ecu->name);
        return -1;
    }
    
    if (fota_uds_request(0, 0x27, ecu->key_lvl + 1, key, key_size, 3) != 0)
    {
        fota_error("send key to ECU(%s) fail", ecu->name);
        return -1;
    }

    // 添加 2E F1 84 (写指纹) 前六位: F1 84 YY YY MM DD; 后十位: 设备序列号(暂自定义，待福田输入需求)
    if (fota_ecu_write_fingerprints())
    {
        fota_error("write fingerprints to ECU(%s) fail", ecu->name);
        return -1;
    }

    if (VER_VALID(&ecu->drv) && fota_ecu_program(ecu, &ecu->drv, 0, &load_size) != 0)
    {
        fota_error("download flash driver to ECU(%s) fail", ecu->name);
        return -1;
    }

    if (fota_ecu_program(ecu, ver, 1, &load_size) != 0)
    {
        fota_error("download file \"%s\" to ECU(%s) fail", ver->fpath, ecu->name);
        return -1;
    }

    return 0;
}

static int fota_upgrade_finish(fota_ecu_t *ecu)
{
      fota_uds_request(0, 0x11, 0x01, NULL, 0, 10);
	  sleep(3);
	  return (fota_uds_request(1, 0x10, 0x83, NULL, 0, 2) != 0 ||
        fota_uds_request(1, 0x28, 0x80, (uint8_t*)"\x01", 1, 2) != 0 ||
        fota_uds_request(1, 0x85, 0x81, NULL, 0, 2) != 0 ||
        fota_uds_request(1, 0x10, 0x81, NULL, 0, 2) != 0 ||
        fota_uds_request(0, 0x14, 0, (uint8_t *)"\xff\xff\xff", 3, 3) != 0);
}

static int fota_ecu_upgrade(fota_ecu_t *ecu, fota_ver_t *ver)
{

    uds_enable_session_maintenance();

	fota_upg_done = 0;
    fota_ecu_uds_err_code = 1;

    if (fota_upgrade_prepare(ecu) != 0)
    {
        fota_ecu_uds_err_code = 0;
        fota_error("upgrade step 1 for ECU(%s) fail", ecu->name);
        fota_upgrade_finish(ecu);
        uds_disable_session_maintenance();
        return -1;
    }

	sleep(1);
    if (fota_upgrade_excute(ecu, ver) != 0)
    {
        fota_error("upgrade step 2 for ECU(%s) fail", ecu->name);
        fota_ecu_uds_err_code = 0;
        fota_upgrade_finish(ecu);
        uds_disable_session_maintenance();
        return -1;
    }

    if (fota_upgrade_finish(ecu) != 0)
    {
        fota_error("upgrade step 3  for ECU(%s) fail", ecu->name);
        //fota_upgrade_finish(ecu);
        uds_disable_session_maintenance();
        return -1;
    }

	uds_disable_session_maintenance();

	fota_upg_done = 1;
    return 0;
    
}

static int fota_sw_check(fota_ecu_t *ecu, item_info_t *item)
{
    char swbuf[128] = {0};
    int i = 0;
    char *pstr = NULL;
    int pidx = 0;

    fota_info("fota_upg_task.ecucnt:%d, check ecu:%s", fota_upg_task.ecucnt, (const char *)ecu->name);
    for (; i < fota_upg_task.ecucnt; i++)
    {
        if (strcmp((const char *)fota_upg_task.ecuinf[i].name, (const char *)ecu->name) == 0)
        {
            foton_swver((uint8_t *)swbuf, sizeof(swbuf), item->system_sw_did, item->vendor_sw_did);
            fota_info("target ecu %s target sw version:%s, ecu %s real sw version:%s", fota_upg_task.ecuinf[i].name, fota_upg_task.ecuinf[i].tarswver, ecu->name, swbuf);

            if (strcmp((const char *)fota_upg_task.ecuinf[i].tarswver, (const char *)swbuf) == 0)
            {
                fota_info("sw check success");
                break;
            }
            else
            {
                if ((pstr = strchr((const char *)swbuf, '*')) != NULL)
                {
                    pidx = (int)(pstr - swbuf);
                    if (pidx > 0 && pidx < strlen(swbuf))
                    {
                        if (strncmp((const char *)fota_upg_task.ecuinf[i].tarswver, (const char *)swbuf, pidx) == 0 ||
                            strcmp((const char *)fota_upg_task.ecuinf[i].tarswver, (const char *)swbuf + pidx + 1) == 0)
                        {
                            fota_info("sw re-check success");
                            break;
                        }
                    }
                    else if (pidx == 0)
                    {
                        if (strcmp((const char *)fota_upg_task.ecuinf[i].tarswver, (const char *)swbuf + 1) == 0)
                        {
                            fota_info("sw re-check success");
                            break;
                        }
                    }
                }

                fota_error("sw check fail!!");
                return -1;
            }
        }
    }

    return 0;
}

#if 1
static int fota_ecu_resolve(fota_ecu_t *ecu, item_info_t *item)
{
    char ver[128] = {0};
    int  len = 0;
    fota_ver_t *relv;
    const char *verstr = NULL;
    char *pstr = NULL;
    int pidx = 0;

    if ((len = ecu->fota->swver((uint8_t *)ver, sizeof(ver), item->system_sw_did, item->vendor_sw_did)) <= 0)
    {
        fota_error("get SW version of ECU(%s) fail", ecu->name);
        return -1;
    }

    verstr = ecu->fota->verstr((uint8_t*)ver, len);

    FOR_EACH_VEROFLST(relv, ecu->rel, FOTA_MAX_REL_VER)
    {
        fota_info("upgrade ECU(%s) check \"%s\" to \"%s\"", ecu->name, verstr, relv->ver);

        if ((pstr = strchr((const char *)verstr, '*')) != NULL)
        {
            pidx = (int)(pstr - verstr);
            if (pidx > 0 && pidx < strlen(verstr))
            {
                if (strncmp((const char *)verstr, (const char *)relv->ver, pidx) >= 0 &&
                    strcmp((const char *)verstr + pidx + 1, (const char *)relv->ver) >= 0)
                {
                    continue;
                }
            }
            else if (pidx == 0)
            {
                if (strcmp((const char *)verstr + 1, (const char *)relv->ver) >= 0)
                {
                    continue;
                }
            }
        }
        else
        {
            if (strcmp(verstr, relv->ver) >= 0)
            {
                continue;
            }
        }

        fota_info( "upgrade ECU(%s) from \"%s\" to \"%s\"", ecu->name, verstr, relv->ver);

        if (fota_ecu_upgrade(ecu, relv) != 0)
        {
            fota_error("upgrade ECU(%s) to \"%s\" fail", ecu->name, relv->ver);
            return -1;
        }
    }
    
    return 0;
}

#endif
void fota_show_bus(fota_t *fota)
{
    bus_inf_t *bus;
    int i = 0;

    FOR_EACH_FOTABUS(bus, fota)
    {
        ecu_inf_t *ecu;
        int j = 0;
        
        shellprintf(" BUS %d\r\n", ++i);
        shellprintf("   port        : %d\r\n", bus->port);
        shellprintf("   baud rate   : %d\r\n", bus->baud);
        shellprintf("   function id : %X\r\n", bus->fid);
        
        FOR_EACH_BUSECU(ecu, bus)
        {
            shellprintf("   ECU %d\r\n", ++j);
            shellprintf("     name        : %s\r\n", ecu->name);
            shellprintf("     physical id : %X\r\n", ecu->pid);
            shellprintf("     response id : %X\r\n", ecu->rid);
        }
    }
}

void fota_show_item(fota_t *fota)
{
    item_info_t *item;
    int i = 0;

    FOR_EACH_FOTAITEM(item, fota)
    {
        shellprintf(" ITEM[%d]\r\n", ++i);
        shellprintf("     pid          : %X\r\n", item->pid);
        shellprintf("     rid          : %X\r\n", item->rid);
        shellprintf("     fid          : %X\r\n", item->fid);
        shellprintf("     port         : %d\r\n", item->port);
        shellprintf("     partno_did   : %X\r\n", item->partno_did);
        shellprintf("     name_did     : %X\r\n", item->name_did);
        shellprintf("     supply_did   : %X\r\n", item->supply_did);
        shellprintf("     system_hw_did: %X\r\n", item->system_hw_did);
        shellprintf("     vendor_hw_did: %X\r\n", item->vendor_hw_did);
        shellprintf("     system_sw_did: %X\r\n", item->system_sw_did);
        shellprintf("     vendor_sw_did: %X\r\n", item->vendor_sw_did);
    }
}

void fota_show(fota_t *fota)
{
    int i = 0;
    fota_ecu_t *ecu;
    
    shellprintf(" FOTA\r\n");
    shellprintf("   name        : %s\r\n", fota->name);
    shellprintf("   vehicle     : %s\r\n", fota->vehi);
    shellprintf("   descrip     : %s\r\n", fota->desc);
    shellprintf("   version     : %s\r\n", fota->ver);
    
    FOR_EACH_FOTAECU(ecu, fota)
    {
        fota_ver_t *ver;
        
        shellprintf("   ECU %d\r\n", ++i);
        shellprintf("     name            : %s\r\n", ecu->name);
        shellprintf("     source version  : %s\r\n", ecu->src.ver);
        shellprintf("     flash version   : %s\r\n", ecu->tar.ver);
        shellprintf("     flash driver    : %s\r\n", ecu->drv.ver);

        FOR_EACH_VEROFLST(ver, ecu->rel, FOTA_MAX_REL_VER)
        {
            shellprintf("     related version : %s\r\n", ver->ver);
        }
        shellprintf("     security level  : %d\r\n", ecu->key_lvl);
    }
        
}

// static ecu_inf_t* fota_find_ecu_info(fota_t *fota, const char *name)
// {
//     bus_inf_t *bus;
    
//     FOR_EACH_FOTABUS(bus, fota)
//     {
//         ecu_inf_t *ecu;
        
//         FOR_EACH_BUSECU(ecu, bus)
//         {
//             if (strcmp(ecu->name, name) == 0)
//             {
//                 return ecu;
//             }
//         }
//     }

//     return NULL;
// }

// static bus_inf_t* fota_find_ecu_bus(fota_t *fota, const char *name)
// {
//     bus_inf_t *bus;
    
//     FOR_EACH_FOTABUS(bus, fota)
//     {
//         ecu_inf_t *ecu;
        
//         FOR_EACH_BUSECU(ecu, bus)
//         {
//             if (strcmp(ecu->name, name) == 0)
//             {
//                 return bus;
//             }
//         }
//     }

//     return NULL;
// }

static item_info_t *fota_find_ecu_item(fota_t *fota, int pid)
{
    item_info_t *item;

    FOR_EACH_FOTAITEM(item, fota)
    {
        if (item->pid == pid)
        {
            return item;
        }
    }

    return NULL;
}

static int fota_ver_size(fota_ver_t *ver)
{
    static char fpath[256];

    if (strlen(ver->ecu->fota->root) + strlen(ver->fpath) >= sizeof(fpath))
    {
        fota_error("file path \"%s\" + \"%s\" is too long(max %d)",
            ver->ecu->fota->root, ver->fpath, sizeof(fpath) - 1);
        return -1;
    }
    
    strcpy(fpath, ver->ecu->fota->root);
    strcat(fpath, ver->fpath);

    return ver->img_calc(fpath);
}


static int fota_rel_size(fota_ecu_t *ecu)
{
    int size, total = 0;
    fota_ver_t *relv;

    FOR_EACH_VEROFLST(relv, ecu->rel, FOTA_MAX_REL_VER)
    {
        if (strcmp(ecu->src.ver, relv->ver) >= 0)
        {
            continue;
        }

        if ((size = fota_ver_size(relv)) <= 0)
        {
            fota_error("can't calculate size of \"%s\"", relv->fpath);
            return -1;
        }

        total += size;
    }

    return total;
}

int fota_calc_workload(fota_t *fota)
{
    int size,i=0;
    int tbox_selfupgrade = 0;
    fota_ecu_t *ecu;

    fota->total = 0;
    sizeofcgw = 0;
    FOR_EACH_FOTAECU(ecu, fota)
    {
        if (strcmp(ecu->name, "TBOX") == 0)
        {
            tbox_selfupgrade = 1;
            tbox_selfupgrade_flag = 1;
            continue;
        }
        
        size = 0;
        if (VER_VALID(&ecu->drv) && (size = fota_ver_size(&ecu->drv)) <= 0)
        {
            fota_error("can't calculate size of \"%s\"", ecu->drv.fpath);
            return -1;
        }
        fota->total += size;
        fota->hex_size[i] += size;
		if(strcmp(ecu->name, "CGW") == 0)
		{
			sizeofcgw += size;
		}
        fota_info("get calculate size[%d] cgwsz[%d] of %s drv, total[%d]", size, sizeofcgw, ecu->name, fota->total);
        size = 0;
        if (VER_VALID(&ecu->tar) && (size = fota_ver_size(&ecu->tar)) <= 0)
        {
            fota_error("can't calculate size of \"%s\"", ecu->tar.fpath);
            return -1;
        }
        if (!strcmp(ecu->name, ECU_NAME_ECM_8AT))
        {
            fota->total += ecm_8at_app_size;
            fota->hex_size[i] += ecm_8at_app_size;
        }
        else
        {
            fota->total += size;
            fota->hex_size[i] += size;
        }
        if(strcmp(ecu->name, "CGW") == 0)
		{
			sizeofcgw += size;
		}
        fota_info("get calculate size[%d] cgwsz[%d] of %s tar, total[%d]", size, sizeofcgw, ecu->name, fota->total);

        if ((size = fota_rel_size(ecu)) < 0)
        {
            return -1;
        }
        fota->total += size;
		fota->hex_size[i] += size;
		if(strcmp(ecu->name, "CGW") == 0)
		{
			sizeofcgw += size;
		}
        fota_info("get calculate size[%d] cgwsz[%d] of %s rel, total[%d]", size, sizeofcgw, ecu->name, fota->total);
		i++;
		fota_info("name 111 %s size %d",ecu->name,fota->hex_size[i-1]);
    }

    if (fota->total == 0)
    {
        fota_error("work load is zero");
    }
    else
    {
        fota_info("get calculate cgwsz[%d], total[%d]", sizeofcgw, fota->total);
    }

    return fota->total+tbox_selfupgrade;
}
unsigned char fota_send_hu_upgrade_result_flag = 0;
void fota_rollback(fota_t *fota)
{
    int error = 0;
    fota_ecu_t *ecu;

    fota_info("starting FOTA rollback");
    fota->callback = NULL;
    
    FOR_EACH_FOTAECU(ecu, fota)
    {
        fota_info("ecu->rback: %d, upgcnt: %d", ecu->rback, fota_upg_task_upgcnt_get());
        if (ecu->rback || fota_upg_task_upgcnt_get() > 0)
        {
            // bus_inf_t *bus  = fota_find_ecu_bus(fota, ecu->name);
            // ecu_inf_t *info = fota_find_ecu_info(fota, ecu->name);
            item_info_t *item = fota_find_ecu_item(fota, ecu->uds_id.pid);

            if (strcmp(ecu->name, "TBOX") == 0)
            {
                continue;
            }
            
            fota_info("starting to rollback ECU(%s) to \"%s\"", ecu->name, ecu->src.ver);        
            sleep(2);

            if (fota_uds_open(item->port - 1, item->fid, item->rid, item->pid, 0x00) != 0)
            {
                fota_error("open UDS for ECU(%s) fail", ecu->name);
                error++;
                continue;;
            }

            if (fota_ecu_upgrade(ecu, &ecu->src) != 0)
            {
                fota_error("program ECU(%s) fail", ecu->name);
                fota_uds_close();
                error++;
                break;
            }

            fota_uds_close();
            fota_info("ECU(%s) rollback done!", ecu->name);
        }
    }
    if (error)
    {
        fota_error("warnning: rollback failed for some ECU!");
    }

    if(error)
    {
      fota_send_hu_upgrade_result_flag = 3;
	}
	else
	{
      fota_send_hu_upgrade_result_flag = 2;
	}
	sleep(1);
}

void fota_set_tbox_precent(fota_t *fota, int progress, int total)
{
    if (fota->callback)
    {
        ecu_percent = progress;
        if (total >= 100 || progress == 100)
            total = 100;
        else
            total = progress;
        fota->callback(FOTA_EVENT_PROCESS, total);
    }
}

static void fota_tbox_rpt_progress(fota_ecu_t *ecu, int progress, int total)
{
    if (ecu->fota->callback)
    {
        ecu_percent = progress;
        if (total >= 100 || progress == 100)
            total = 100;
        else
            total = progress;
        ecu->fota->callback(FOTA_EVENT_PROCESS, total);
    }
}

static int fota_tbox_upgrade(fota_ecu_t *ecu, fota_ver_t *ver)
{
    static char fpath[256];
    int ret = 0;
    int total = fota_upgst_totalprog();
    if (total < 0) total = 0;
    if (total > 90) total = 90;
    fota_upgst_set_ecu_name(ecu->name, strlen(ecu->name));
    fota_tbox_rpt_progress(ecu, 5, total);
    sleep(5);
    if (strlen(ver->ecu->fota->root) + strlen(ver->fpath) >= sizeof(fpath))
    {
        fota_error("file path \"%s\" + \"%s\" is too long(max %d)",
            ver->ecu->fota->root, ver->fpath, sizeof(fpath) - 1);
        return -1;
    }
    strcpy(fpath, ver->ecu->fota->root);
    strcat(fpath, ver->fpath);
    fota_tbox_rpt_progress(ecu, 30, total);
    sleep(5);
    fota_tbox_rpt_progress(ecu, 50, total);
    fota_self_upgst_save();
    fota_self_upgst_backup();
    //TODO
    /* 需要完善自升级流程，需要将zip压缩包解压出pkg文件，再调用升级接口。
     * 需要增加自生级进度回调处理，需要上报升级进度值到平台。
     */
    fota_info("upg tbox fpath: %s", fpath);
    remove("/usrdata/pkg/tbox/");
    ret = miniunz(fpath, "/usrdata/pkg/tbox/");
    if (ret)
    {
        fota_error("upg tbox unzip failed");
        fota_self_upgst_del_file();
        return -1;
    }

    ret = upg_app_start("/usrdata/pkg/tbox/TerminalUpdates.pkg");
    //ret = upg_app_start("/usrdata/pkg_bak/TerminalUpdates.pkg");
    if (ret)
    {
        fota_error("upg tbox failed");
        fota_self_upgst_del_file();
        return -1;
    }
    int tmo = tm_get_systick();
    while(tm_get_systick() < tmo + 120000)
    {
        sleep(2);
        fota_info("upg tbox wait for reboot.");
    }
    fota_error("upg tbox timeout");
    fota_self_upgst_del_file();
    return -1;
#if 0
    static char fpath[256];

    if (strlen(ver->ecu->fota->root) + strlen(ver->fpath) >= sizeof(fpath))
    {
        fota_error("file path \"%s\" + \"%s\" is too long(max %d)",
            ver->ecu->fota->root, ver->fpath, sizeof(fpath) - 1);
        return -1;
    }
    
    strcpy(fpath, ver->ecu->fota->root);
    strcat(fpath, ver->fpath);

    if (file_copy(fpath, COM_APP_PKG_DIR"/"COM_PKG_FILE) != 0)
    {
        fota_error("copy \"%s\" to \"%s\" fail", fpath, COM_APP_PKG_DIR);
        return -1;
    }

    return shell_cmd_exec("pkgupgrade", NULL, 0);
#endif
}

static int fota_tbox_upgrade_continue(fota_ecu_t *ecu, fota_ver_t *ver)
{
    foton_ecu_info_t tbxinfo;
    int total = fota_upgst_totalprog();
    if (total < 0) total = 0;
    if (total > 90) total = 90;
    fota_tbox_rpt_progress(ecu, 90, total);
    sleep(5);

    int tmo = tm_get_systick();
    while(tm_get_systick() < tmo + 900000)
    {
        if(fota_get_tbox_info((void*)&tbxinfo))
        {
            fota_error("Get tbox info error!!!");
            return -1;
        }
        fota_info("fota ecu[%s]'s present! cur:%s, tar:%s", 
            ecu->name, tbxinfo.swver, ver->ver);
        //if (!strcmp(ecu->src.ver, tbxinfo.swver))
        {
            sleep(1);
            cfg_set_para(CFG_ITEM_FTEOL_SW_VERSION, ver->ver, 17);
            fota_tbox_rpt_progress(ecu, 100, total);
            return 0;                        
        }
        sleep(1);
    }

    fota_error("upg tbox timeout");
    return -1;
}

unsigned char ecu_version_compare = 0;
int cgw_percent = 0;
extern void hmi_install_cgw_flag_set(int flag);

int fota_excute(fota_t *fota, int (*cb)(int , int))
{
    int error = 0;
    fota_ecu_t *ecu;
    fota_ecu_t *tbox = NULL;
    int count = 0;//Ë¢Ð´»Ø¹öÊ§°ÜÖØÊÔÈý´Î
    fota_info("starting FOTA work");
    
    if (fota_calc_workload(fota) <= 0)
	 //if (fota_calc_workload(fota) < 0)  
    {
        fota_error("calculate workload fail");
        return -1;
    }
    
    fota_info("workload: %d Bytes", fota->total);
	fota_info("ecu1_size:%d ecu2_size:%d",fota->hex_size[0],fota->hex_size[1]);

    fota->callback = cb;
	ecu_count = 0;
    fota_send_hu_upgrade_result_flag = 3;
    fota_upgst_set_ecu_name(fota->ecu[0].name, strlen(fota->ecu[0].name));
    fota_upgst_rpt_upg_ecu_start();
    FOR_EACH_FOTAECU(ecu, fota)
    {
        // bus_inf_t *bus  = fota_find_ecu_bus(fota, ecu->name);
        // ecu_inf_t *info = fota_find_ecu_info(fota, ecu->name);
        item_info_t *item = fota_find_ecu_item(fota, ecu->uds_id.pid);
        fota_upgst_set_ecust(0);
        fota_info("starting upgrade ECU(%s) to \"%s\"", ecu->name, ecu->tar.ver);

		if(strcmp(ecu->name,"CGW") == 0)
		{
			cgw_percent = (sizeofcgw * 100)/fota->total;
            fota_info("size of cgw:%d total:%d cgw_per:%d\n", sizeofcgw, fota->total, cgw_percent);
        }
        if (strcmp(ecu->name, "TBOX") == 0)
        {
            tbox = ecu;
            continue;
        }

        if (!item)
        {
            fota_error("can't find ECU(%s) in item", ecu->name);
            error++;
            break;
        }
        fota_upgst_set_ecu_name(ecu->name, strlen(ecu->name));
        if (!VER_VALID(&ecu->tar))
        {
            fota_error("target version of ECU(%s) is not found", ecu->name);
            error++;
            break;
        }

        if (fota_uds_open(item->port - 1, item->fid, item->rid, item->pid, 0x00) != 0)
        {
            fota_error("open UDS for ECU(%s) fail", ecu->name);
            error++;
            break;
        }
        fota_info("ecu_version_compare: %d, upgcnt: %d", ecu_version_compare, fota_upg_task_upgcnt_get());
        if (ecu_version_compare == 0 && fota_upg_task_upgcnt_get() == 0)
        {
            fota_info("do ecu match");
            if (fota_ecu_match(ecu, item) != 0)
            {
                fota_uds_close();
                error++;
                fota_upgst_errcode_set((uint8_t *)"\xFF\x02\x13\xFF\xFF\xFF\xFF");
                fota_error("program ECU(%s) upgrade fail!!! because of curswver&curhwver of UDS and xml", ecu->name);
                return -1;
            }

            fota_info("do ecu resolve");
            if (fota_ecu_resolve(ecu, item) != 0)
            {
                fota_error("resolve version-relative of ECU(%s) fail", ecu->name);
                fota_uds_close();
                error++;
                break;
            }
        }

        //0x3A5 send scale value when flash CGW
        if (strcmp(ecu->name, "CGW") == 0)
        {
            //aodpc hmi_install_cgw_flag_set(1);人机交互未移植
            sleep(3);
        }
        ecu_load_size = 0;
        for(count = 0;count<3;count++)
		{
	        if (fota_ecu_upgrade(ecu, &ecu->tar) != 0)
	        {
                fota_error("program ECU(%s) fail, then retry the %d time", ecu->name, count + 1);
                //检测到掉电不重试，置count=3，直接失败
                if (!fota_power_kl15_is_ok())
                {
                    fota_uds_close();
                    fota_error("upgrade failed because of power off or kl15 is off");
                    fota_error("program ECU(%s) upgrade fail!!!", ecu->name);
                    return -1;
                }
                continue;
	        }
			else
			{
				break;
			}
		}
        if (strcmp(ecu->name, "CGW") == 0)
        {
          //aodpc   hmi_install_cgw_flag_set(0);人机交互未移植
        }
		if(count >= 3)
		{
            fota_uds_close();
			fota_error("program ECU(%s) upgrade fail!!!", ecu->name);
			fota_upgst_rpt_upg_fail();
            error++;
            break;
        }

		if(fota_upg_done == 1)
		{
            if (ecu_version_compare == 0 && fota_sw_check(ecu, item) != 0)
            {
                fota_uds_close();
            	error++;
				fota_error("ecu version not match, error code num:1");
                // fota_upgst_rpt_errcode((uint8_t *)"\xFF\x02\x51\xFF\xFF\xFF\xFF", 1);
                fota_upgst_rpt_ver_not_match();
				break;
            }
            fota_uds_close();
			ecu_count++;
	        sleep(2);
			ecu->rback = 0;
	        fota_info("ECU(%s) upgrading done!", ecu->name);
            fota_upgst_set_ecu_num(ecu_count, fota->ecu_cnt);
			fota_upgst_rpt_ecu_upgsuc();
		}
    }

    if (!error && tbox && (error = fota_tbox_upgrade(tbox, &tbox->tar)))
    {
        fota_error("upgrade ECU(tbox) fail");
    }
    
    if (error && rollback_flag == 0)
    {
        ecu_load_size = 0;
        fota_upgst_set_otast_upging();
        fota_upgst_set_ecust(0);
        fota_upgst_set_prog(0, -1);
        ecu_is_rollback = 1;
    	for(count = 0;count < 3;count++)
    	{
            //检测到掉电不回滚
            if (!fota_power_kl15_is_ok())
            {
                fota_error("rollback failed because of power off or kl15 is off");
                count = 3;
                continue;
            }
	    	if(rollback_flag == 0)
	    	{
				fota_send_hu_upgrade_result_flag = 0;
        		fota_rollback(fota);
	    	}
			else
			{
				fota_info("not suport roll back\n");
				fota_send_hu_upgrade_result_flag = 3;
				break;
			}

			if(fota_send_hu_upgrade_result_flag == 2)
			{
				fota_info("roll back ok\n");
				break;
			}
			else if(fota_send_hu_upgrade_result_flag == 3)
			{
				fota_info("roll back %d fail\n",count);
				continue;
			}

    	}
        ecu_is_rollback = 0;
		if((count >= 3||rollback_flag == 1)&&fota_send_hu_upgrade_result_flag == 3)
		{
			fota_send_hu_upgrade_result_flag = 3;
			fota_upgst_rpt_upg_fail();
			fota_error("upgrade fail!");
			rollback_flag = 0;
			return -1;
		}
		if(fota_send_hu_upgrade_result_flag == 2)
		{
			fota_info("roll back success!!\n");
			fota_upgst_rpt_ecu_rollsuc();
			rollback_flag = 0;
			return -1;
		}
    }
    else if(error && rollback_flag == 1)
    {
        fota_error("upgrade fail! ECU not support rollback");
        fota_hmi_upgrade_status_set(FOTA_STATUS_UPGRADE_FAILED_END);
        return -2;
    }
    else    
    {
        fota_info("FOTA work done!");
    }
    
    return error;
}

int fota_excute_continue(fota_t *fota)
{
    int error = 0;
    fota_ecu_t *ecu;
    fota_ecu_t *tbox = NULL;
    fota_info("continuing FOTA work");

	ecu_count = 0;
    fota_send_hu_upgrade_result_flag = 3;

    FOR_EACH_FOTAECU(ecu, fota)
    {
        if (strcmp(ecu->name, "TBOX") == 0)
        {
            fota_upgst_set_ecu_name(ecu->name, strlen(ecu->name));
            tbox = ecu;
            break;
        }
    }

    if (tbox == NULL) error = -1;
    else
    {
        fota_upgst_errcode_reset();
        //fota_upgst_period_rpt_set(1);
        fota_info("tbox upgrade task src:%s, tag:%s", tbox->src.ver, tbox->tar.ver);
        error = fota_tbox_upgrade_continue(tbox, &tbox->tar);
        fota_upgst_errcode_reset();
        //fota_upgst_period_rpt_set(0);
    }

    if (error)
    {
        fota_upgst_rpt_upg_fail();
    }
    else
    {
        //避免升级成功结果重复上报
        //fota_upgst_rpt_upg_suc();
    }
    //fota_upgst_rpt_task_end();
    fota_self_upgst_del_file();
    fota_info("fota upg res(%d) %s", error, error ? "failed" : "succeed");
    return error;
}