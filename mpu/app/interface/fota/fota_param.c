/*
 * @Author: your name
 * @Date: 2021-10-14 10:21:21
 * @LastEditTime: 2022-06-24 11:27:34
 * @LastEditors: zuohao zuohao@intest.cn
 * @Description: In User Settings Edit
 * @FilePath: \ft_p203_ota_in_tbox_app_git62020c8_ecm\app\interface\fota\fota_param.c
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include "log.h"
#include "file.h"
#include "list.h"
#include "xml.h"
#include "fota_param.h"
#include "fota_api.h"
#include "fota_prot.h"
#include "fota_log.h"

fota_task_info_t fota_task_para;

void fota_task_para_init(void)
{
    memset(&fota_task_para, 0, sizeof(fota_task_para));
}

void fota_task_para_show(void)
{
    int i;

    fota_info("fota_task_para:");
    fota_info("        taskst:%d", fota_task_para.taskst);
    fota_info("       hmitype:%d", fota_task_para.hmitype);
    fota_info("        upgcnt:%d", fota_task_para.upgcnt);
    fota_info("  mp5upgreqcnt:%d", fota_task_para.mp5upgreqcnt);
    fota_info("        bucket:%s", fota_task_para.bucket);
    fota_info("       reqpath:%s", fota_task_para.reqpath);
    fota_info("        kucket:%s", fota_task_para.kucket);
    fota_info("        tboxid:%s", fota_task_para.tboxid);
    fota_info("  pkglocalpath:%s", fota_task_para.pkglocalpath);
    fota_info("        taskno:%s", fota_task_para.taskno);
    fota_info("       chkcode:%X", fota_task_para.chkcode);
    fota_info("         sdate:%X", fota_task_para.sdate);
    fota_info("         edate:%X", fota_task_para.edate);
    fota_info("          cert:%d", fota_task_para.cert);
    fota_info("         pkgsz:%d", fota_task_para.pkgsz);
    fota_info("           md5:%s", fota_task_para.md5);
    fota_info("        ecucnt:%d", fota_task_para.ecucnt);
    for (i = 0; i < fota_task_para.ecucnt; i++)
    {
        fota_info("        ecu[%d]:", i);
        fota_info("       ecuname:%s", fota_task_para.ecus[i].ecuname);
        fota_info("     ecusupply:%s", fota_task_para.ecus[i].ecusupply);
        fota_info("         ecuhw:%s", fota_task_para.ecus[i].ecuhw);
        fota_info("      ecuswcur:%s", fota_task_para.ecus[i].ecuswcur);
        fota_info("      ecuswtar:%s", fota_task_para.ecus[i].ecuswtar);
    }
    fota_info("         obsak:%s", fota_task_para.obsak);
    fota_info("         obsak:%s", fota_task_para.obssk);
    fota_info("        obsask:%s", fota_task_para.obsask);
}

int fota_file_read(const char *path, void *buf, size_t bufsz)
{
    int res = -1;
    FILE *fp;

    memset(buf, 0, bufsz);
    if ((fp = fopen(path, "r")))
    {
        if (1 == fread(buf, bufsz, 1, fp))
        {
            res = 0;
        }
        fclose(fp);
    }

    return res;
}

static int fota_para_save(char *buf, int len)
{
    int ret = -1;
    FILE *fp = NULL;

    fp = fopen(FOTA_PARA_FPATH, "w+");
    if (!fp)
    {
        fota_info("fota open %s failed!", FOTA_PARA_FPATH);
    }
    else
    {
        int res = 0;
        fota_info("fota open %s succeed!", FOTA_PARA_FPATH);
        res = fwrite((const char *)buf, len, 1, fp);
        if (1 == res)
        {
            ret = 0;
            fota_info("fota file[%s] write succeed", FOTA_PARA_FPATH);
            fflush(fp);
            fclose(fp);
            if (file_copy(FOTA_PARA_FPATH, FOTA_PARA_FPATH_BKP))
            {
                fota_info("fota back up para files failed");
            }
            else
            {
                fota_info("fota back up files succeed");
            }
        }
        else
        {
            fota_info("fota file[%s] write failed", FOTA_PARA_FPATH);
            fclose(fp);
            unlink(FOTA_PARA_FPATH);
        }
    }

    return ret;
}

static int fota_para_check(void)
{
    int ret = 0;
    int para_valid = 1;
    int parabkp_valid = 1;

    if (!file_exists(FOTA_PARA_FPATH) || 0 >= file_size(FOTA_PARA_FPATH))
    {
        para_valid = 0;
        fota_info("fota para file is not exist or size error");
        file_delete(FOTA_PARA_FPATH);
    }
    if (!file_exists(FOTA_PARA_FPATH_BKP) || 0 >= file_size(FOTA_PARA_FPATH_BKP))
    {
        parabkp_valid = 0;
        fota_info("fota parabkp file is not exist or size error");
        file_delete(FOTA_PARA_FPATH_BKP);
    }

    if (!para_valid && !parabkp_valid)
    {
        fota_info("fota para and parabkp is invalie");
        return -1;
    }
    else if (para_valid && !parabkp_valid)
    {
        ret = file_copy(FOTA_PARA_FPATH, FOTA_PARA_FPATH_BKP);
        fota_info("fota backing up para files %s", ret ? "failed" : "succeed");
    }
    else if (!para_valid && parabkp_valid)
    {
        ret = file_copy(FOTA_PARA_FPATH_BKP, FOTA_PARA_FPATH);
        fota_info("fota restore para files %s", ret ? "failed" : "succeed");
    }

    return ret;
}

static void fota_ecu_inf_xml_gen(fota_task_info_t *para, char *data, int len)
{
    int i, tmp = 0;
    char *ptr = data;

    *ptr = para->ecucnt ? '\n' : 0;
    for (i = 0; i < para->ecucnt; i++)
    {
        snprintf(ptr + 1, len - tmp,
                 "    <%s>\n"
                 "    <%s>%s</%s>\n"
                 "    <%s>%s</%s>\n"
                 "    <%s>%s</%s>\n"
                 "    <%s>%s</%s>\n"
                 "    <%s>%s</%s>\n"
                 "    <%s>%s</%s>\n"
                 "    </%s>\n",
                 FOTA_PARA_XML_ecu,
                 FOTA_PARA_XML_ecuname, para->ecus[i].ecuname, FOTA_PARA_XML_ecuname,
                 FOTA_PARA_XML_ecupartno, para->ecus[i].ecupartno, FOTA_PARA_XML_ecupartno,
                 FOTA_PARA_XML_ecusupply, para->ecus[i].ecusupply, FOTA_PARA_XML_ecusupply,
                 FOTA_PARA_XML_ecuhw, para->ecus[i].ecuhw, FOTA_PARA_XML_ecuhw,
                 FOTA_PARA_XML_ecuswcur, para->ecus[i].ecuswcur, FOTA_PARA_XML_ecuswcur,
                 FOTA_PARA_XML_ecuswtar, para->ecus[i].ecuswtar, FOTA_PARA_XML_ecuswtar,
                 FOTA_PARA_XML_ecu);
        tmp = strlen(data);
    }
}

int fota_para_sync(fota_task_info_t *para)
{
    int ret = 0;
    int para_len;
    char para_str[2048] = {0};
    char ecu_str[1024] = {0};

    fota_ecu_inf_xml_gen(para, ecu_str, sizeof(ecu_str));

    snprintf(para_str, sizeof(para_str) - 1,
             "<%s>\n"
             "<%s>%d</%s>\n"
             "<%s>%d</%s>\n"
             "<%s>%d</%s>\n"
             "<%s>%d</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%u</%s>\n"
             "<%s>%u</%s>\n"
             "<%s>%u</%s>\n"
             "<%s>%d</%s>\n"
             "<%s>%u</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%s</%s>\n"
             "<%s>%s</%s>\n"
             "</%s>\n",
             FOTA_PARA_XML_FOTA_PARA,
             FOTA_PARA_XML_taskst, para->taskst, FOTA_PARA_XML_taskst,
             FOTA_PARA_XML_hmitype, para->hmitype, FOTA_PARA_XML_hmitype,
             FOTA_PARA_XML_upgcnt, para->upgcnt, FOTA_PARA_XML_upgcnt,
             FOTA_PARA_XML_mp5upgreqcnt, para->mp5upgreqcnt, FOTA_PARA_XML_mp5upgreqcnt,
             FOTA_PARA_XML_bucket, para->bucket, FOTA_PARA_XML_bucket,
             FOTA_PARA_XML_reqpath, para->reqpath, FOTA_PARA_XML_reqpath,
             FOTA_PARA_XML_kucket, para->kucket, FOTA_PARA_XML_kucket,
             FOTA_PARA_XML_tboxid, para->tboxid, FOTA_PARA_XML_tboxid,
             FOTA_PARA_XML_pkglocalpath, para->pkglocalpath, FOTA_PARA_XML_pkglocalpath,
             FOTA_PARA_XML_taskno, para->taskno, FOTA_PARA_XML_taskno,
             FOTA_PARA_XML_chkcode, para->chkcode, FOTA_PARA_XML_chkcode,
             FOTA_PARA_XML_sdate, para->sdate, FOTA_PARA_XML_sdate,
             FOTA_PARA_XML_edate, para->edate, FOTA_PARA_XML_edate,
             FOTA_PARA_XML_cert, para->cert, FOTA_PARA_XML_cert,
             FOTA_PARA_XML_pkgsz, para->pkgsz, FOTA_PARA_XML_pkgsz,
             FOTA_PARA_XML_md5, para->md5, FOTA_PARA_XML_md5,
             FOTA_PARA_XML_ecugroup, ecu_str, FOTA_PARA_XML_ecugroup,
             FOTA_PARA_XML_obsak, para->obsak, FOTA_PARA_XML_obsak,
             FOTA_PARA_XML_obssk, para->obssk, FOTA_PARA_XML_obssk,
             FOTA_PARA_XML_obsask, para->obsask, FOTA_PARA_XML_obsask,
             FOTA_PARA_XML_FOTA_PARA);
    para_len = strlen(para_str);
    fota_info("fota para len:%d para size:%d", para_len, sizeof(para_str));

    fota_para_save(para_str, para_len);

    return ret;
}

int fota_para_read(fota_task_info_t *para)
{
    char *pv;
    xml_t *xml;
    xml_node_t *node, *ecu_group, *ecu_lst[FOTA_MAX_ECU];
    fota_task_info_t data;

    if(!para)
    {
        fota_error("fota in parameter is NULL");
        return -1;
    }

    memset(&data, 0, sizeof(data));

    if(fota_para_check())
    {
        fota_error("fota para and parabkp need init");
        fota_para_sync(para);
        return -1;
    }

    if ((xml = xml_load(FOTA_PARA_FPATH)) == NULL)
    {
        fota_info("fota load para file[%s] fail", FOTA_PARA_FPATH);
        return -1;
    }

    if ((node = xml_get_node(xml, FOTA_PARA_XML_FOTA_PARA)) == NULL)
    {
        fota_info("fota can't find FOTA information in \"%s\"", FOTA_PARA_FPATH);
        xml_free(xml);
        return -1;
    }

    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_taskst)) != NULL)
    {
        data.taskst = atoi(pv);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_hmitype)) != NULL)
    {
        data.hmitype = atoi(pv);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_upgcnt)) != NULL)
    {
        data.upgcnt = atoi(pv);
    }
    else
    {
        data.upgcnt = 0;
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_mp5upgreqcnt)) != NULL)
    {
        data.mp5upgreqcnt = atoi(pv);
    }
    else
    {
        data.mp5upgreqcnt = 0;
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_bucket)) != NULL)
    {
        strncpy(data.bucket, pv, sizeof(data.bucket) - 1);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_reqpath)) != NULL)
    {
        strncpy(data.reqpath, pv, sizeof(data.reqpath) - 1);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_kucket)) != NULL)
    {
        strncpy(data.kucket, pv, sizeof(data.kucket) - 1);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_tboxid)) != NULL)
    {
        strncpy(data.tboxid, pv, sizeof(data.tboxid) - 1);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_pkglocalpath)) != NULL)
    {
        strncpy(data.pkglocalpath, pv, sizeof(data.pkglocalpath) - 1);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_taskno)) != NULL)
    {
        strncpy(data.taskno, pv, sizeof(data.taskno) - 1);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_chkcode)) != NULL)
    {
        data.chkcode = atoi(pv);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_sdate)) != NULL)
    {
        data.sdate = atoi(pv);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_edate)) != NULL)
    {
        data.edate = atoi(pv);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_cert)) != NULL)
    {
        data.cert = atoi(pv);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_pkgsz)) != NULL)
    {
        uint32_t tmp = 0;
        if (1 == sscanf(pv, "%u", &tmp))
        {
            data.pkgsz = tmp;
        }
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_md5)) != NULL)
    {
        strncpy(data.md5, pv, sizeof(data.md5) - 1);
    }
    if ((ecu_group = xml_get_sub_node(node, FOTA_PARA_XML_ecugroup)))
    {
        int ecu_cnt = 0;
        ecu_cnt = xml_get_sub_node_lst(ecu_group, FOTA_PARA_XML_ecu, ecu_lst, FOTA_MAX_ECU);
        if (ecu_cnt)
        {
            int i;
            for (i = 0; i < ecu_cnt; i++, data.ecucnt++)
            {
                xml_node_t *ecu_node = ecu_lst[i];
                fota_ecu_info_t *ecu = data.ecus + i;

                if ((pv = xml_get_sub_value(ecu_node, FOTA_PARA_XML_ecuname)) != NULL)
                {
                    strncpy(ecu->ecuname, pv, sizeof(ecu->ecuname) - 1);
                }
                else
                {
                    fota_info("fota can't find %s of ECU %d in %s", FOTA_PARA_XML_ecuname, i + 1, FOTA_PARA_FPATH);
                    break;
                }
                if ((pv = xml_get_sub_value(ecu_node, FOTA_PARA_XML_ecupartno)) != NULL)
                {
                    strncpy(ecu->ecupartno, pv, sizeof(ecu->ecupartno) - 1);
                }
                else
                {
                    fota_info("fota can't find %s of ECU %d in %s", FOTA_PARA_XML_ecupartno, i + 1, FOTA_PARA_FPATH);
                    break;
                }
                if ((pv = xml_get_sub_value(ecu_node, FOTA_PARA_XML_ecusupply)) != NULL)
                {
                    strncpy(ecu->ecusupply, pv, sizeof(ecu->ecusupply) - 1);
                }
                else
                {
                    fota_info("fota can't find %s of ECU %d in %s", FOTA_PARA_XML_ecusupply, i + 1, FOTA_PARA_FPATH);
                    break;
                }
                if ((pv = xml_get_sub_value(ecu_node, FOTA_PARA_XML_ecuhw)) != NULL)
                {
                    strncpy(ecu->ecuhw, pv, sizeof(ecu->ecuhw) - 1);
                }
                else
                {
                    fota_info("fota can't find %s of ECU %d in %s", FOTA_PARA_XML_ecuhw, i + 1, FOTA_PARA_FPATH);
                    break;
                }
                if ((pv = xml_get_sub_value(ecu_node, FOTA_PARA_XML_ecuswcur)) != NULL)
                {
                    strncpy(ecu->ecuswcur, pv, sizeof(ecu->ecuswcur) - 1);
                }
                else
                {
                    fota_info("fota can't find %s of ECU %d in %s", FOTA_PARA_XML_ecuswcur, i + 1, FOTA_PARA_FPATH);
                    break;
                }
                if ((pv = xml_get_sub_value(ecu_node, FOTA_PARA_XML_ecuswtar)) != NULL)
                {
                    strncpy(ecu->ecuswtar, pv, sizeof(ecu->ecuswtar) - 1);
                }
                else
                {
                    fota_info("fota can't find %s of ECU %d in %s", FOTA_PARA_XML_ecuswtar, i + 1, FOTA_PARA_FPATH);
                    break;
                }
            }
        }
        else
        {
            fota_info("fota can't find %s in %s in \"%s\"", FOTA_PARA_XML_ecu, FOTA_PARA_XML_ecugroup, FOTA_PARA_FPATH);
        }
    }
    else
    {
        fota_info("fota can't find %s in \"%s\"", FOTA_PARA_XML_ecugroup, FOTA_PARA_FPATH);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_obsak)) != NULL)
    {
        strncpy(data.obsak, pv, sizeof(data.obsak) - 1);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_obssk)) != NULL)
    {
        strncpy(data.obssk, pv, sizeof(data.obssk) - 1);
    }
    if ((pv = xml_get_sub_value(node, FOTA_PARA_XML_obsask)) != NULL)
    {
        strncpy(data.obsask, pv, sizeof(data.obsask) - 1);
    }

    memcpy(para, &data, sizeof(data));
    xml_free(xml);

    return 0;
}

void fota_para_read_set(void)
{
    int i;

    fota_task_dir_make();
    if (fota_para_read(&fota_task_para))
    {
        fota_info("fota para read failed");
    }
    else
    {
        fota_info("fota para read succeed");
        //TODO when kl15 off to on or cold starts, the task continues
        fota_upg_task.taskst = fota_task_para.taskst;
        fota_upg_task.upgcnt = fota_task_para.upgcnt;
        fota_upg_task.mp5upgreqcnt = fota_task_para.mp5upgreqcnt;
        fota_upg_task.tasknolen = strlen(fota_task_para.taskno);
        fota_upg_task.tasknolen = STR_MIN(fota_upg_task.tasknolen, sizeof(fota_upg_task.taskno));
        memcpy(fota_upg_task.taskno, fota_task_para.taskno, fota_upg_task.tasknolen);
        fota_upg_task.chkcode[0] = fota_task_para.chkcode >> 16;
        fota_upg_task.chkcode[1] = fota_task_para.chkcode >> 8;
        fota_upg_task.chkcode[2] = fota_task_para.chkcode;
        fota_upg_task.chkcodelen = 3;
        fota_upg_task.indate[0] = fota_task_para.sdate >> 16;
        fota_upg_task.indate[1] = fota_task_para.sdate >> 8;
        fota_upg_task.indate[2] = fota_task_para.sdate;
        fota_upg_task.indate[3] = fota_task_para.edate >> 16;
        fota_upg_task.indate[4] = fota_task_para.edate >> 8;
        fota_upg_task.indate[5] = fota_task_para.edate;
        fota_upg_task.cert = fota_task_para.cert;
        fota_upg_task.pkgsize = fota_task_para.pkgsz;
        memcpy(fota_upg_task.md5, fota_task_para.md5, 32);
        fota_str_to_hex((uint8_t *)fota_task_para.md5, 32, fota_upg_task.md5hex);
        strncpy((char *)fota_upg_task.obs_addr.bucket, fota_task_para.bucket, sizeof(fota_upg_task.obs_addr.bucket) - 1);
        strncpy((char *)fota_upg_task.obs_addr.req_path, fota_task_para.reqpath, sizeof(fota_upg_task.obs_addr.req_path) - 1);
        strncpy((char *)fota_upg_task.obs_addr.kucket, fota_task_para.kucket, sizeof(fota_upg_task.obs_addr.kucket) - 1);
        strncpy((char *)fota_upg_task.obs_addr.tbox_id, fota_task_para.tboxid, sizeof(fota_upg_task.obs_addr.tbox_id) - 1);
        fota_upg_task.ecucnt = fota_task_para.ecucnt > 6 ? 6 : fota_task_para.ecucnt;
        for (i = 0; i < fota_upg_task.ecucnt; i++)
        {
            memcpy(fota_upg_task.ecuinf[i].name, fota_task_para.ecus[i].ecuname, sizeof(fota_upg_task.ecuinf[i].name) - 1);
            memcpy(fota_upg_task.ecuinf[i].partno, fota_task_para.ecus[i].ecupartno, sizeof(fota_upg_task.ecuinf[i].partno) - 1);
            memcpy(fota_upg_task.ecuinf[i].supplier, fota_task_para.ecus[i].ecusupply, 5);
            memcpy(fota_upg_task.ecuinf[i].hwver, fota_task_para.ecus[i].ecuhw, sizeof(fota_upg_task.ecuinf[i].hwver) - 1);
            memcpy(fota_upg_task.ecuinf[i].curswver, fota_task_para.ecus[i].ecuswcur, sizeof(fota_upg_task.ecuinf[i].curswver) - 1);
            memcpy(fota_upg_task.ecuinf[i].tarswver, fota_task_para.ecus[i].ecuswtar, sizeof(fota_upg_task.ecuinf[i].tarswver) - 1);
        }
        strncpy((char *)fota_upg_task.obsak, fota_task_para.obsak, sizeof(fota_upg_task.obsak) - 1);
        strncpy((char *)fota_upg_task.obssk, fota_task_para.obssk, sizeof(fota_upg_task.obssk) - 1);
        strncpy((char *)fota_upg_task.obsask, fota_task_para.obsask, sizeof(fota_upg_task.obsask) - 1);
        fota_task_para_show();
    }
}

void fota_para_recv_save(int show)
{
    int i;

    fota_task_dir_make();
    //TODO when kl15 off to on or cold starts, the task continues
    fota_task_para.taskst = fota_upg_task.taskst;
    fota_task_para.upgcnt = fota_upg_task.upgcnt;
    fota_task_para.mp5upgreqcnt = fota_upg_task.mp5upgreqcnt;
    strcpy(fota_task_para.taskno, (char *)fota_upg_task.taskno);
    fota_task_para.chkcode = fota_upg_task.chkcode[0] << 16 | fota_upg_task.chkcode[1] << 8 | fota_upg_task.chkcode[2];
    fota_task_para.sdate = fota_upg_task.indate[0] << 16 | fota_upg_task.indate[1] << 8 | fota_upg_task.indate[2];
    fota_task_para.edate = fota_upg_task.indate[3] << 16 | fota_upg_task.indate[4] << 8 | fota_upg_task.indate[5];
    fota_task_para.cert = fota_upg_task.cert;
    fota_task_para.pkgsz = fota_upg_task.pkgsize;
    memcpy(fota_task_para.md5, fota_upg_task.md5, 32);
    strncpy(fota_task_para.bucket, (char *)fota_upg_task.obs_addr.bucket, sizeof(fota_upg_task.obs_addr.bucket) - 1);
    strncpy(fota_task_para.reqpath, (char *)fota_upg_task.obs_addr.req_path, sizeof(fota_upg_task.obs_addr.req_path) - 1);
    strncpy(fota_task_para.kucket, (char *)fota_upg_task.obs_addr.kucket, sizeof(fota_upg_task.obs_addr.kucket) - 1);
    strncpy(fota_task_para.tboxid, (char *)fota_upg_task.obs_addr.tbox_id, sizeof(fota_upg_task.obs_addr.tbox_id) - 1);
    fota_task_para.ecucnt = fota_upg_task.ecucnt;
    for (i = 0; i < fota_upg_task.ecucnt; i++)
    {
        strcpy(fota_task_para.ecus[i].ecuname, (char *)fota_upg_task.ecuinf[i].name);
        strcpy(fota_task_para.ecus[i].ecupartno, (char *)fota_upg_task.ecuinf[i].partno);
        strcpy(fota_task_para.ecus[i].ecusupply, (char *)fota_upg_task.ecuinf[i].supplier);
        strcpy(fota_task_para.ecus[i].ecuhw, (char *)fota_upg_task.ecuinf[i].hwver);
        strcpy(fota_task_para.ecus[i].ecuswcur, (char *)fota_upg_task.ecuinf[i].curswver);
        strcpy(fota_task_para.ecus[i].ecuswtar, (char *)fota_upg_task.ecuinf[i].tarswver);
    }
    if (strlen((const char *)fota_upg_task.obsak) &&
        strlen((const char *)fota_upg_task.obssk) &&
        strlen((const char *)fota_upg_task.obsask))
    {
        strncpy(fota_task_para.obsak, (const char *)fota_upg_task.obsak, sizeof(fota_task_para.obsak) - 1);
        strncpy(fota_task_para.obssk, (const char *)fota_upg_task.obssk, sizeof(fota_task_para.obssk) - 1);
        strncpy(fota_task_para.obsask, (const char *)fota_upg_task.obsask, sizeof(fota_task_para.obsask) - 1);
    }
    fota_para_sync(&fota_task_para);
    if (show)
    {
        fota_task_para_show();
    }
}
