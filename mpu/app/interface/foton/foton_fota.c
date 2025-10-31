/*
 * @Author: your name
 * @Date: 2021-10-08 20:38:13
 * @LastEditTime: 2022-04-12 15:26:38
 * @LastEditors: Please set LastEditors
 * @Description: In User Settings Edit
 * @FilePath: \ft_nek1_ota_in_tbox_app\app\interface\fota\fota_prot.c
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#include "com_app_def.h"
#include "init.h"
#include "log.h"
#include "list.h"
#include "can_api.h"
#include "cfg_api.h"
#include "udef_cfg_api.h"
#include "shell_api.h"
#include "timer.h"
#include "tcom_api.h"
#include "gb32960_api.h"
#include "sock_api.h"
#include "bcd.h"
#include "file.h"
#include "foton.h"
#include "dev_api.h"
#include "log_038.h"
#include "init_038.h"
#include "dev_time.h"
#include "fota_api.h"
#include "fota_prot.h"
#include "fota.h"
#include "xml.h"


extern int ft_ftp_request(fota_ftp_param_t* ftpparam);
extern int ft_pack_head(int type, int dir, uint8_t *buf);
extern int ft_checksum(uint8_t *data, int len);
extern void fota_upgxmlst_pack_gen_put(uint16_t state, uint8_t prog);
int fota_upgst_dtime_valid_chk(void);
static int fota_upgst_used_cnt(void);
int fota_get_monitor_time(uint64_t offset, RTCTIME *time);
void fota_upgst_put_show(fota_upgst_t *pdata);
void fota_upgst_tsp_ack(uint32_t flowid);
int fota_vehi_info_dtime_valid_chk(fota_ecuinfo_rpt_t *rpt);

static uint32_t fota_vehi_info_flowid = 0;

enum FOTA_TASK_TYPE
{
    FOTA_TASK_RSV = 0,        //reserve
    FOTA_TASK_CANCEL = 1,     //cancel upgrade
    FOTA_TASK_UPGRADE = 2,    //upgrade
    FOTA_TASK_SET_OBSKEY = 3, //platform set obs-key
    FOTA_TASK_INVALID = 0xFF, //invalid
};


fota_ftp_param_t fota_upg_xml = { 
    .tasktype = FOTA_TASK_UPGRADE,
    .filetype = FOTA_UP_FILE_TYPE_XML,
    .tasknolen = 0,
    .otast = OTA_ST_INVALID,
    .totalprog = 0,
    .ftp_host = "ftp.intestcar.com",    //intest ftp test
    .ftp_port = "21",
    .ftp_user = "intestzr",
    .ftp_pswd = "fwU1y3PqPjsq",
    .ftp_path = "/FOTON/nzj/xml/INTEST029RB518658E41901212196218667EF1E207F5B07B31C1D3B296387.xml",
    .ftp_fpath = XML_CFG_BUS_DOWN, 
};

uint8_t dec_to_bcd(uint8_t decimal)
{
    return (decimal + (decimal / 10) * 6);
}

int fotaft_cust_ext_flowid(void)
{
    static int msgid = 0;
    static int day = 0;
    RTCTIME time;

    tm_get_abstime(&time);

    if ((msgid++ > 0xffffff) || (day != time.mday))
    {
        msgid = 0;
    }
    day = time.mday;

    return msgid;
}

void fota_get_bcd_time(uint8_t *buf)
{
    RTCTIME time;

    memset(&time, 0, sizeof(RTCTIME));
    tm_get_abstime(&time);

    //if ((time.year < 2001) || (dev_syn_time_src() == UNSET_TIME))
    if (time.year < 2001)
    {
        buf[0] = 0;
        buf[1] = 0;
        buf[2] = 0;
        buf[3] = 0;
        buf[4] = 0;
        buf[5] = 0;
    }
    else
    {
        buf[0] = dec_to_bcd(time.year - 2000);
        buf[1] = dec_to_bcd(time.mon);
        buf[2] = dec_to_bcd(time.mday);
        buf[3] = dec_to_bcd(time.hour);
        buf[4] = dec_to_bcd(time.min);
        buf[5] = dec_to_bcd(time.sec);
    }
    log_o(LOG_FOTA, "get time: %d-%d-%d %d:%d:%d", time.year, time.mon, time.mday, time.hour, time.min, time.sec);
}

//0:on is no exist  1:on exist
unsigned char  fota_get_on_sig(const char *str)
{
	static uint32_t status_kl15 = 0xFF;
    static uint8_t  status_kl15_last = 0;

	status_kl15 <<= 1;
	status_kl15 |= dev_get_KL15_signal();
	if((status_kl15 & 0x03) == 0)
	{
        if (status_kl15_last)
        {
            log_e(LOG_FOTA, "fota check kl15 on to off call by %s", str);
        }
        status_kl15_last = 0;
        return 0;
	}
	else
	{
        if (!status_kl15_last)
        {
            log_e(LOG_FOTA, "fota check kl15 off to on call by %s", str);
        }
        status_kl15_last = 1;
		return 1;
	}
}

/**
 * @brief check power and kl15 is ok
 * 
 * @return int 0:not ok, 1:ok
 */
int fota_power_kl15_is_ok(void)
{
    int vol = dev_get_power_voltage();
    int kl15 = fota_get_on_sig(__FUNCTION__);
    if (vol < 11500 || !kl15)
    {
        log_o(LOG_FOTA, "vol:%d, kl15:%d", vol, kl15);
        return 0;
    }
    else
    {
        return 1;
    }
}

int fota_load_fota_ecu_info(xml_node_t *node)
{
    char *p;

    if ((p = xml_get_sub_value(node, "logicalAddress")) == NULL)
    {
        log_e(LOG_FOTA, "can't find logicalAddress of ECU");
        return -1;
    }

    if ((p = xml_get_sub_value(node, "responseAddress")) == NULL)
    {
        log_e(LOG_FOTA, "can't find responseAddress of ECU");
        return -1;
    }

    if ((p = xml_get_sub_value(node, "ecuNameId")) == NULL)
    {
        log_e(LOG_FOTA, "can't find ecuNameId of ECU");
        return -1;
    }
    if ((p = xml_get_sub_value(node, "partNumberId")) == NULL)
    {
        log_e(LOG_FOTA, "can't find partNumberId of ECU");
        return -1;
    }
    if ((p = xml_get_sub_value(node, "supplierId")) == NULL)
    {
        log_e(LOG_FOTA, "can't find supplierId of ECU");
        return -1;
    }
    if ((p = xml_get_sub_value(node, "hardwareVersionId")) == NULL)
    {
        log_e(LOG_FOTA, "can't find hardwareVersionId of ECU");
        return -1;
    }
    if ((p = xml_get_sub_value(node, "softwareVersionId")) == NULL)
    {
        log_e(LOG_FOTA, "can't find softwareVersionId of ECU");
        return -1;
    }
    if ((p = xml_get_sub_value(node, "vendorHardwareId")) == NULL)
    {
        log_e(LOG_FOTA, "can't find vendorHardwareId of ECU");
        return -1;
    }
    if ((p = xml_get_sub_value(node, "vendorSoftwareId")) == NULL)
    {
        log_e(LOG_FOTA, "can't find vendorSoftwareId of ECU");
        return -1;
    }

    return 0;
}

int fota_load_fota_bus_file(unsigned int filetype, const char *fpath)
{
    xml_t *xml;
    xml_node_t *data_node, *list_node, *node_list[FOTA_MAX_ECU];
    int node_cnt, i, ret = 0;
    char path[128];
    memset(path, 0, sizeof(path));

    if (filetype == XML_BUS_FILE_INTER)
    {
        strcpy(path, XML_CFG_BUS_FILE);   
    }
    else if (filetype == XML_BUS_FILE_CFG)
    {
        strcpy(path, XML_BACK_CFG_BUS_FILE);
    }
    else
    {
        log_e(LOG_FOTA, "file type error %d", filetype);
        return -1;
    }

    if ((xml = xml_load(fpath)) == NULL)
    {
        log_e(LOG_FOTA, "load fota bus information file \"%s\" fail", fpath);
        if (file_exists(path))
        {
            ret = file_copy(path, fpath);
            log_o(LOG_FOTA, "copy fota backup bus information to current %s", ret ? "failed" : "succeed");
            if ((xml = xml_load(fpath)) == NULL)
            {
                log_e(LOG_FOTA, "load fota bus information file \"%s\" fail", fpath);
                if ((xml = xml_load(path)) == NULL)
                {
                    log_e(LOG_FOTA, "load fota backup bus information file \"%s\" fail", fpath);
                    return -1;
                }
            }
        }
        else
        {
            return -1;
        }
    }
    else
    {
        if (DIAG_EMMC_OK != get_emmc_status())
        {
            log_e(LOG_FOTA, "sdcard load failed!");
        }
        else
        {
            ret = file_copy(fpath, path);
            log_o(LOG_FOTA, "fota bus info file backup %s", ret ? "failed" : "succeed");
        }
    }

    if (fpath)
    {
        log_o(LOG_FOTA, "xml cfg bus information is %s", fpath);
    }

    if ((data_node = xml_get_node(xml, "DATA")) == NULL)
    {
        log_e(LOG_FOTA, "can't find DATA node in \"%s\"", fpath);
        xml_free(xml);
        return -1;
    }
    else
    {
        if ((list_node = xml_get_sub_node(data_node, "LIST")) == NULL)
        {
            log_e(LOG_FOTA, "can't find LIST node in \"%s\"", fpath);
            xml_free(xml);
            return -1;
        }
        else
        {
            node_cnt = xml_get_sub_node_lst(list_node, "ITEM", node_list, FOTA_MAX_ECU);
            if (node_cnt <= 0)
            {
                log_e(LOG_FOTA, "can't find ITEM node in \"%s\"", fpath);
                xml_free(xml);
                return -1;
            }

            if (node_cnt > FOTA_MAX_ECU)
            {
                log_e(LOG_FOTA, "too many ITEM: %d(max: %d) in \"%s\"", node_cnt, FOTA_MAX_ECU, fpath);
                xml_free(xml);
                return -1;
            }

            for (i = 0; i < node_cnt; i++)
            {
                if (fota_load_fota_ecu_info(node_list[i]) != 0)
                {
                    log_e(LOG_FOTA, "load ITEM %d failed", i + 1);
                    xml_free(xml);
                    return -1;
                }
            }
        }
    }

    xml_free(xml);
    return 0;
}

int fota_tsp_general_reply(ft_stat_t *state, int dir, uint8_t *data, int len)
{
    int res = 0;
    uint8_t sdata[1024];
    int slen, tmp;

    slen = ft_pack_head(0x84, dir, sdata);
    tmp = slen;

    slen += 2;
    memcpy(sdata + slen, data, 13);
    slen += 13;
    sdata[slen++] = 0;
    sdata[slen++] = 0;

    sdata[tmp] = (slen - tmp - 2) >> 8;
    sdata[tmp + 1] = slen - tmp - 2;

    sdata[slen] = ft_checksum(sdata + 2, slen - 2);
    slen++;

    res = sock_send_ext(state->socket, sdata, len, NULL);

    protocol_dump(LOG_FOTA, "fota general reply", sdata, slen, 1);

    if (res < 0)
    {
        log_o(LOG_FOTA, "socket send error, reset protocol");

        ft_reset(state);
        return -1;
    }
    else if (res == 0)
    {
        log_o(LOG_FOTA, "unack list is full, send is canceled");
    }
    else
    {
        //TODO Retry sending if not successful
        log_o(LOG_FOTA, "fota general reply send succeed");
    }

    return res;
}

int fota_ftpxml_check_result(void)
{
    char *filename = NULL;
    char *lastSlash = NULL;
    log_o(LOG_FOTA, "fota ftpxml check result");
    if(!file_exists(XML_CFG_BUS_DOWN))
    {
        log_o(LOG_FOTA, "ftp xml file not exist");
        return(-1);
    }
    lastSlash = strrchr(fota_upg_xml.ftp_path, '/');
    if(lastSlash != NULL)
    {
        filename = lastSlash + 1;
        log_o(LOG_FOTA, "ftp xml file name = %s",filename);
    }
    if(filename)
    {
        int rs = 0;
         if(file_exists(XML_CFG_BUS_DOWN))
         {
            char filenamebuf[CAR_XML_VER_LEN];
            rs = file_copy(XML_CFG_BUS_DOWN,XML_CFG_BUS_FILE);
            rs |= file_copy(XML_CFG_BUS_DOWN,XML_BACK_CFG_BUS_FILE);
            if(rs == 0){
                memset(filenamebuf,0,sizeof(filenamebuf));
                memcpy(filenamebuf,filename,strlen(filename));
                log_o(LOG_FOTA, "cfg set xml ver=%s",filenamebuf);   
                // if(cfg_set_by_id(CFG_ITEM_XML_FILE_VERSION, filenamebuf, sizeof(filenamebuf), 0))
                if(cfg_set_para(CFG_ITEM_XML_FILE_VERSION,filenamebuf,sizeof(filenamebuf)))
                {
                    rs = -1;
                    log_e(LOG_FOTA, "cfg set xml version failed");
                    if(file_exists(XML_CFG_BUS_FILE)){
                        unlink(XML_CFG_BUS_FILE);
                        log_o(LOG_FOTA, "delete xml");
                    }
                    if(file_exists(XML_BACK_CFG_BUS_FILE)){
                        unlink(XML_BACK_CFG_BUS_FILE);
                        log_o(LOG_FOTA, "delete xml back");
                    }
                }
                else    //[CARXML_STEP6:repeat_0x879F_up_version]
                {   
                    if((fota_upg_xml.ftp_fpath) && (chmod(fota_upg_xml.ftp_fpath, 0777) == 0))
                    {
                        log_o(LOG_FOTA, "cfg set xml mode ok");
                    }
                }
            }
        }else{
            rs = -1;
        }
        log_o(LOG_FOTA, "cfg set xml rs=%d",rs);
        if(rs == 0){
            fota_upgxmlst_pack_gen_put(OTA_ST_DOWN_SUC,100);

            rs = fota_load_fota_bus_file(XML_BUS_FILE_INTER, XML_CFG_BUS_DOWN);
            
            if(rs == 0){//暂无法获取ota解析结果，默认回复解析成功
                fota_upgxmlst_pack_gen_put(OTA_ST_PKG_VRFY_SUC,100);
            }else{
                fota_upgxmlst_pack_gen_put(OTA_ST_FTP_FILE_ERR,100);
            }
            log_o(LOG_FOTA, "report ecu info again by upgrade xml rs=%d",rs);

        }else{
            fota_upgxmlst_pack_gen_put(OTA_ST_FTP_FILE_ERR,100);
        }
    }
    if(file_exists(XML_CFG_BUS_DOWN)){
        unlink(XML_CFG_BUS_DOWN);
        log_o(LOG_FOTA, "delete xml down");
    }
    return 0;
}

int fota_upg_task_notify(ft_stat_t *state, uint8_t *data, int len)
{
    int res = 0, parcnt = 0;
    uint8_t  *pdat = data + 15;
    // uint32_t flowid = (*(data + 6) << 16) + (*(data + 7) << 8) + *(data + 8);
    // uint16_t cust_msgid = (*(data + 11) << 8) + *(data + 12);
    // fota_upg_task_t task;
    fota_ftp_param_t ftpparam;
    uint32_t xml_mask = 0;
    // protocol_dump(LOG_FOTA, "fota task data:", data, len, 1);
    if (pdat[1] == FOTA_DOWN_FILE_TYPE_OTA)
    {
        protocol_dump(LOG_FOTA, "0x079E send fota", pdat, len - 15, 1);
        fota_task_trigger(pdat,len - 15);
    }
    else if (pdat[1] == FOTA_DOWN_FILE_TYPE_XML)
    {
        xml_mask = 0;
        memcpy(&ftpparam,&fota_upg_xml,sizeof(ftpparam));
        ftpparam.tasktype = *pdat++;
        log_o(LOG_FOTA, "xml task     tasktype:%d", ftpparam.tasktype);
        ftpparam.filetype = *pdat++;
        log_o(LOG_FOTA, "xml task     filetype:%d", ftpparam.filetype);
        ftpparam.tasknolen = *pdat++;
        log_o(LOG_FOTA, "xml task    tasknolen:%d", ftpparam.tasknolen);
        if (ftpparam.tasknolen > sizeof(ftpparam.taskno))
        {
            log_o(LOG_FOTA, "xml task no len(%d) error", ftpparam.tasknolen);
            res = -1;
            goto task_exit;
        }
        memcpy(ftpparam.taskno, pdat, ftpparam.tasknolen);
        pdat += ftpparam.tasknolen;
        log_o(LOG_FOTA, "xml task       taskno:%s", ftpparam.taskno);
        parcnt = *pdat++;
        log_o(LOG_FOTA, "xml task       parcnt:%d", parcnt);
        if (parcnt)
        {
            int i = 0;
            int j = 0;
            int  parlen, parid;
            char tmpbuf[256] = {0};
            for (j = 0; j < parcnt && !res; j++)
            {
                parid = *pdat++;
                parlen = *pdat++;
                log_o(LOG_FOTA, "xml task parid:%d, parlen:%d", parid, parlen);
                memset(tmpbuf,0,sizeof(tmpbuf));        //20241023
                memcpy(tmpbuf, pdat, parlen);
                i = strlen(tmpbuf);
                switch (parid)
                {
                    case FOTA_PARAM_ID_DOWN_METHOD:     //20241023
                    {
                        if(i)
                        {
                            log_o(LOG_FOTA, "down method:%d",tmpbuf[0]);
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_HOST:
                    {   //ftp_host
                        log_o(LOG_FOTA, "xml task ftp_host:%s",tmpbuf);
                        if ( (i > 1) && (i < sizeof(ftpparam.ftp_host)))
                        {
                            memset(ftpparam.ftp_host,0,sizeof(ftpparam.ftp_host));
                            strcpy((char *)ftpparam.ftp_host,tmpbuf);
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_HOST;
                        }
                        else
                        {
                            log_o(LOG_FOTA, "fota parse ftp_host parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_PORT:   
                    {   //ftp_port
                        log_o(LOG_FOTA, "xml task ftp_port:%s",tmpbuf);
                        if ( (i > 1) && (i < sizeof(ftpparam.ftp_port)))
                        {
                            memset(ftpparam.ftp_port,0,sizeof(ftpparam.ftp_port));
                            strcpy((char *)ftpparam.ftp_port,tmpbuf);
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_PORT;
                        }
                        else
                        {
                            log_o(LOG_FOTA, "fota parse ftp_port[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_USER:  
                    {   //ftp_user 
                        log_o(LOG_FOTA, "xml task ftp_user:%s",tmpbuf);
                        if ( (i > 1) && (i < sizeof(ftpparam.ftp_user)))
                        {
                            memset(ftpparam.ftp_user,0,sizeof(ftpparam.ftp_user));
                            strcpy((char *)ftpparam.ftp_user,tmpbuf);
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_USER;
                        }
                        else
                        {
                            log_o(LOG_FOTA, "fota parse ftp_user parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_PSWD:   
                    {   //ftp_pswd
                        log_o(LOG_FOTA, "xml task ftp_pswd:%s",tmpbuf);
                        if ( (i > 1) && (i < sizeof(ftpparam.ftp_pswd)))
                        {
                            memset(ftpparam.ftp_pswd,0,sizeof(ftpparam.ftp_pswd));
                            strcpy((char *)ftpparam.ftp_pswd,tmpbuf);
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_PSWD;
                        }
                        else
                        {
                            log_o(LOG_FOTA, "fota parse ftp_pswd parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;
                    case FOTA_PARAM_ID_FTP_PATH:    
                    {   //ftp_path
                        log_o(LOG_FOTA, "xml task ftp_path:%s,i=%d,savelen=%d", tmpbuf,i);
                        if ( (i >= 61) && (i < sizeof(ftpparam.ftp_path)))
                        {   //VIN[17]+TERMID[12]+XMLVER[32] [20241106]
                            memset(ftpparam.ftp_path,0,sizeof(ftpparam.ftp_path));
                            xml_mask |= 1 << FOTA_PARAM_ID_FTP_PATH;
                            strcpy((char *)ftpparam.ftp_path,tmpbuf);
                        }
                        else
                        {
                            log_o(LOG_FOTA, "fota parse ftp_path parid[%d] failed", parid);
                            res = -1;
                        }
                    }
                    break;

                    default:
                        log_o(LOG_FOTA, "fota upg task parid[%d] unknown len=%d", parid,i);
                        break;
                }
                pdat += parlen;
                log_o(LOG_FOTA, "\r\n");
            }
            log_o(LOG_FOTA, "fota upg type=%d(%d),xml mask=%X(%X)",ftpparam.tasktype,FOTA_TASK_UPGRADE,xml_mask,FOTA_PARAM_FTP_MASK);
        }
        if((ftpparam.tasktype == FOTA_TASK_UPGRADE)&&((xml_mask & FOTA_PARAM_FTP_MASK) == FOTA_PARAM_FTP_MASK)) 
        {   //[CARXML_STEP5:fetch_ftp_file]
            if(file_exists(XML_CFG_BUS_DOWN))
            {
                unlink(XML_CFG_BUS_DOWN);
                log_o(LOG_FOTA, "delete xml at first");
            }
            memcpy(&fota_upg_xml,&ftpparam,sizeof(ftpparam));
            ft_ftp_request(&fota_upg_xml);
        }
    }
task_exit:
    fota_tsp_general_reply(state, res ? 0x02 : 0x01, data, len);
    log_o(LOG_FOTA, "tsp general reply res=%d len=%d file=%d task=%d",res,len,ftpparam.filetype,ftpparam.tasktype);
    if((ftpparam.tasktype == FOTA_TASK_UPGRADE)&&((xml_mask & FOTA_PARAM_FTP_MASK) != FOTA_PARAM_FTP_MASK)){
        fota_upgxmlst_pack_gen_put(OTA_ST_FTP_DOWN_ERR,0);
        log_o(LOG_FOTA, "xml ftp param erro=%X",xml_mask);
    }
    return res;
}


int fota_tsp_recv_proc(ft_stat_t *state, uint8_t *data, int len, int ack)
{
    int ret = 0;
    uint32_t cust_flowid = (*(data + 6) << 16) + (*(data + 7) << 8) + *(data + 8);
    uint16_t cust_msgid = (*(data + 11) << 8) + *(data + 12);

    switch (cust_msgid)
    {
    case FOTA_CUST_MSGID_TASK_NTFY:
    {   // [CARXML_STEP3:down_0x079E]
        log_o(LOG_FOTA, "fota recv an cmd data for upgrade task info");
        fota_upg_task_notify(state, data, len);
    }
    break;

    case FOTA_CUST_MSGID_VEHI_INFO:
    {
        if (ack == 0x01 && fota_vehi_info_flowid == cust_flowid)
        {
            log_o(LOG_FOTA, "fota vehi info report succeed! ack:0x%02X cmd:0x%06X flowid:0x%06X",
                  ack, cust_msgid, cust_flowid);
        }
        else
        {
            log_o(LOG_FOTA, "fota vehi info report succeed! ack:0x%02X cmd:0x%06X flowid:0x%06X",
                  ack, cust_msgid, cust_flowid);
        }
    }
    break;

    case FOTA_CUST_MSGID_UPGST_RPT:
    {
        if (ack == 0x01)
        {
            fota_upgst_tsp_ack(cust_flowid);
            log_o(LOG_FOTA, "fota vehi info report succeed! ack is 0x%02X", ack);
        }
        else
        {
            log_o(LOG_FOTA, "fota vehi info report failed! ack is 0x%02X", ack);
        }
    }
    break;

    default:
        break;
    }

    return ret;
}

#define FOTA_UPGST_LIST_SIZE                     (12)
#define FOTA_RPT_ACK_TMO                         (3)

typedef struct
{
    uint8_t  used;
    uint8_t  retry;
    uint32_t flowid;
    uint64_t rpttime;
    uint64_t tick; //reget the upgst data time after the time is valid
    int (*ack_proc)(int);
    // fota_upgst_t data;
    uint8_t data[4096];
    int len;
} fota_upgst_rpt_t;

static fota_upgst_rpt_t fota_upgst_list[FOTA_UPGST_LIST_SIZE];
static uint8_t upgst_put_idx = 0;
static uint8_t upgst_get_idx = 0;

static pthread_mutex_t     upgst_mtx;
#define upgst_lock()       pthread_mutex_lock(&upgst_mtx)
#define upgst_unlock()     pthread_mutex_unlock(&upgst_mtx)
#define upgst_trylock()    pthread_mutex_trylock(&upgst_mtx)

int fota_vehi_info_report(ft_stat_t *state)
{
    int res = 0, i;
    int len = 0, len1 = 0, len2 = 0;
    uint8_t data[FOTA_ECU_VER_REPORT_MAX];
    RTCTIME time;
    fota_ecuinfo_rpt_t *rpt = NULL;

    //TODO
    for (i = 0; i < FOTA_ECUINFO_LIST_SIZE; i++)
    {
        if (fota_ecuinfo_list[i].used)
        {
            rpt = fota_ecuinfo_list + i;
            break;
        }
    }

    if(!rpt)
    {
        return 0;
    }

    //TODO fota_vehi_info_dtime_valid_chk
    // if(fota_vehi_info_dtime_valid_chk(rpt))
    // {
    //     return 2;
    // }

    memset(data, 0, sizeof(data));

    len1 = ft_pack_head(0x0E, 0xFE, data);
    len = len1 + 2;

    tm_get_abstime(&time);
    data[len++] = time.year - 2000;
    data[len++] = time.mon;
    data[len++] = time.mday;
    data[len++] = time.hour;
    data[len++] = time.min;
    data[len++] = time.sec;

    fota_vehi_info_flowid = fotaft_cust_ext_flowid();
    data[len++] = fota_vehi_info_flowid >> 16;
    data[len++] = fota_vehi_info_flowid >> 8;
    data[len++] = fota_vehi_info_flowid;

    data[len++] = FOTA_CUST_PROT_MAJ_VER;
    data[len++] = FOTA_CUST_PROT_RVS_VER;
    //[CARXML_STEP2:up_0x879F]
    data[len++] = FOTA_CUST_MSGID_VEHI_INFO >> 8;
    data[len++] = FOTA_CUST_MSGID_VEHI_INFO & 0xFF;
    len2 = len;
    len += 2;
    log_o(LOG_FOTA, "879f reporting, verinfo data len:%d", rpt->len);

    if(rpt->len > FOTA_ECU_VER_REPORT_MAX)
    {
        log_e(LOG_FOTA, "ECU ver info updata len: %d ", rpt->len + len);
        return 0;
    }
    memcpy(data + len, rpt->data, rpt->len);
    len += rpt->len;

    data[len2]     = (len - len2 - 2) >> 8;
    data[len2 + 1] = len - len2 - 2;

    data[len1]     = (len - len1 - 2) >> 8;
    data[len1 + 1] = len - len1 - 2;

    data[len] = ft_checksum(data + 2, len - 2);
    len++;

    res = sock_send_ext(state->socket, data, len, NULL);

    protocol_dump(LOG_FOTA, "FOTA vehi info", data, len, 1);

    if (res < 0)
    {
        log_e(LOG_FOTA, "socket send error, reset protocol");

        ft_reset(state);
        return -1;
    }
    else if (res == 0)
    {
        log_e(LOG_FOTA, "unack list is full, send is canceled");
    }
    else
    {
        //TODO Retry sending if not successful
        log_e(LOG_FOTA, "fota vehi info send succeed");
    }

    memset(rpt, 0, sizeof(fota_ecuinfo_rpt_t));

    return 0;
}

static int fota_upgst_rpt(ft_stat_t *state)
{
    int ret = 0;
    int len = 0, len1 = 0, len2 = 0;
    uint8_t data[1024];
    uint32_t flowid;
    RTCTIME time;
    fota_upgst_rpt_t *rpt = NULL;
    uint8_t *pdata = NULL;

    if (upgst_trylock())
    {
        return 11;
    }

    if(fota_upgst_dtime_valid_chk())
    {
        upgst_unlock();
        return 12;
    }

    if (fota_upgst_list[upgst_get_idx].used)
    {
        if (fota_upgst_list[upgst_get_idx].flowid <= FOTA_CUST_FLOWID_MAX)
        {
            rpt = fota_upgst_list + upgst_get_idx;
            pdata = fota_upgst_list[upgst_get_idx].data;
            int data_len = fota_upgst_list[upgst_get_idx].len;
            memset(data, 0, sizeof(data));
            log_o(LOG_FOTA, "upgst_get_idx:%d, upgst_put_idx:%d", upgst_get_idx, upgst_put_idx);

            len1 = ft_pack_head(0x0E, 0xFE, data);
            len = len1 + 2;

            //time
            tm_get_abstime(&time);
            data[len++] = time.year - 2000;
            data[len++] = time.mon;
            data[len++] = time.mday;
            data[len++] = time.hour;
            data[len++] = time.min;
            data[len++] = time.sec;

            //msg flow id
            flowid = fotaft_cust_ext_flowid();
            data[len++] = flowid >> 16;
            data[len++] = flowid >> 8;
            data[len++] = flowid;

            //major version number
            data[len++] = FOTA_CUST_PROT_MAJ_VER;
            //revised version number
            data[len++] = FOTA_CUST_PROT_RVS_VER;
            //[CARXML_STEP4:up_0x8788]
            //custom message ID
            data[len++] = FOTA_CUST_MSGID_UPGST_RPT >> 8;
            data[len++] = FOTA_CUST_MSGID_UPGST_RPT & 0xFF;
            len2 = len;
            len += 2;

            memcpy(data + len,pdata,data_len);
            len += data_len;

            // uint8_t taskno_len = pdata[7];
            uint16_t otast = 0;
            if (data_len >= 10) {  // 至少需要10字节才能包含otast
                // otast位置 = 8 + 任务编号长度
                uint8_t taskno_len = pdata[7];  // 任务编号长度在位置7
                int otast_offset = 8 + taskno_len;  // otast开始位置
                
                if (otast_offset + 2 <= data_len) {
                    otast = (pdata[otast_offset] << 8) | pdata[otast_offset + 1];
                }
            }
            
            log_o(LOG_FOTA, "8788 reporting, otast(0x%04X), data len(%d)", otast, data_len);
            // data[len++] = pdata->filetype;
            // data[len++] = pdata->time[0];
            // data[len++] = pdata->time[1];
            // data[len++] = pdata->time[2];
            // data[len++] = pdata->time[3];
            // data[len++] = pdata->time[4];
            // data[len++] = pdata->time[5];
            // //pdata->tasknolen = 14; //Fixed length 14 in P203
            // data[len++] = pdata->tasknolen;
            // log_o(LOG_FOTA, "8788 reporting, num len:%d, task num is:%s, otast(%d)", pdata->tasknolen, pdata->taskno,pdata->otast);

            // if (pdata->tasknolen)
            // {
            //     memcpy(data + len, pdata->taskno, pdata->tasknolen);
            //     len += pdata->tasknolen;
            // }
            // data[len++] = pdata->otast >> 8;
            // data[len++] = pdata->otast;
            // data[len++] = pdata->totalprog;
            // data[len++] = pdata->ecucnt[0];
            // data[len++] = pdata->ecucnt[1];
            // data[len++] = pdata->ecunamelen;
            // log_o(LOG_FOTA, "fota upgst ecunamelen:%d", pdata->ecunamelen);
            // if (pdata->ecunamelen)
            // {
            //     memcpy(data + len, pdata->ecuname, pdata->ecunamelen);
            //     len += pdata->ecunamelen;
            // }
            // data[len++] = pdata->ecust;
            // data[len++] = pdata->ecuprog;
            // data[len++] = pdata->errcnt;
            // log_o(LOG_FOTA, "fota upgst errcnt:%d", pdata->errcnt);
            // if (pdata->errcnt)
            // {
            //     memcpy(data + len, pdata->errcode, pdata->errcnt * 7);
            //     len += pdata->errcnt * 7;
            // }

            data[len2] = (len - len2 - 2) >> 8;
            data[len2 + 1] = len - len2 - 2;

            data[len1] = (len - len1 - 2) >> 8;
            data[len1 + 1] = len - len1 - 2;

            // fota_dump("fota custom upgst data[8788]", data + len2 + 2, len - len2 - 2, 1);

            data[len] = ft_checksum(data + 2, len - 2);
            len++;

            ret = sock_send_ext(state->socket, data, len, NULL);

            protocol_dump(LOG_FOTA, "fota upgst data rpt", data, len, 1);

            if (ret < 0)
            {
                log_o(LOG_FOTA, "socket send error, reset protocol");

                ft_reset(state);
            }
            else if (ret == 0)
            {
                log_o(LOG_FOTA, "unack list is full, send is canceled");
            }
            else
            {
                //TODO Retry sending if not successful
                log_o(LOG_FOTA, "fota upgst send succeed");
                rpt->rpttime = tm_get_systick();
                rpt->flowid = FOTA_CUST_FLOWID_MASK | flowid;
                log_o(LOG_FOTA, "fota request report upgst data[%d], flowid:0x%06X", upgst_get_idx, rpt->flowid);
            }
        }
    }

    upgst_unlock();

    return ret;
}

static int fota_upgst_wait_chk(ft_stat_t *state)
{
    int ret = 0;
    uint64_t ctime = tm_get_systick();

    if (upgst_trylock())
    {
        return 1;
    }

    if (fota_upgst_list[upgst_get_idx].used)
    {
        if (fota_upgst_list[upgst_get_idx].flowid > FOTA_CUST_FLOWID_MAX)
        {
            if (ctime > fota_upgst_list[upgst_get_idx].rpttime + FOTA_RPT_ACK_TMO * 1000)
            {
                log_o(LOG_FOTA, "fota wait upgst data[%d] ack[0x%06X] is timeout",
                      upgst_get_idx, fota_upgst_list[upgst_get_idx].flowid);
                if (fota_upgst_list[upgst_get_idx].retry >= 0)
                {
                    log_o(LOG_FOTA, "fota wait upgst data[%d] is discarded because try[%d]", upgst_get_idx,
                          fota_upgst_list[upgst_get_idx].retry);
                    if (fota_upgst_list[upgst_get_idx].ack_proc)
                    {
                        fota_upgst_list[upgst_get_idx].ack_proc(1);
                    }
                    memset(fota_upgst_list + upgst_get_idx, 0, sizeof(fota_upgst_rpt_t));
                    upgst_get_idx = (upgst_get_idx + 1) % FOTA_UPGST_LIST_SIZE;
                    log_o(LOG_FOTA, "upgst_get_idx:%d, upgst_put_idx:%d", upgst_get_idx, upgst_put_idx);
                }
                else
                {
                    fota_upgst_list[upgst_get_idx].retry++;
                    log_o(LOG_FOTA, "fota wait upgst data[%d] retry[%d]", upgst_get_idx,
                          fota_upgst_list[upgst_get_idx].retry);
                }
            }
        }
    }

    upgst_unlock();

    return ret;
}

int fota_upgrade_report(ft_stat_t *state)
{
    int ret[4] = {0};

    if ((ret[0] = fota_vehi_info_report(state)) ||
        (ret[1] = fota_upgst_wait_chk(state)) ||
        (ret[2] = fota_upgst_rpt(state)))
    {
        static uint64_t tick = 0;

        if (tm_get_systick() >= tick + 3000)
        {
            tick = tm_get_systick();
            log_o(LOG_FOTA, "fota upgrade error:%d, %d, %d", ret[0], ret[1], ret[2]);
        }
    }

    return (ret[0] < 0 || ret[2] < 0) ? -1 : 0;
}

int fota_get_monitor_time(uint64_t offset, RTCTIME *time)
{
    struct tm timenow;
    uint64_t ctick = tm_get_systick();
    struct timeval tv;
    struct timezone tz;

    if (NULL == time)
    {
        log_o(LOG_FOTA, "invalid time pointer");
        return -1;
    }

    gettimeofday(&tv, &tz);
    //tv.tv_sec += 8 * 3600;
    tv.tv_sec -= (((ctick > offset) ? (ctick - offset) : 0) / 1000);
    localtime_r(&tv.tv_sec, &timenow);

    time->msec = tv.tv_usec / 1000;
    time->sec = timenow.tm_sec;
    time->min = timenow.tm_min;
    time->hour = timenow.tm_hour;
    time->mday = timenow.tm_mday;
    time->mon = timenow.tm_mon + 1;
    time->year = timenow.tm_year + 1900;

    return 0;
}

static int fota_upgst_get_put_idx(void)
{
    int cnt = fota_upgst_used_cnt();
    int flowid = fota_upgst_list[upgst_get_idx].flowid;

    if (cnt == FOTA_UPGST_LIST_SIZE)
    {
        if (flowid > FOTA_CUST_FLOWID_MAX)
        {
            log_o(LOG_FOTA, "upgst is full, data[%d] is wait ack, flowid[0x%06X]", upgst_get_idx, flowid & FOTA_CUST_FLOWID_MAX);
        }
        else
        {
            log_o(LOG_FOTA, "upgst is full, data[%d] is not report", upgst_get_idx);
        }
        log_o(LOG_FOTA, "upgst is full, data[%d] is discarded", upgst_get_idx);
        upgst_get_idx = (upgst_get_idx + 1) % FOTA_UPGST_LIST_SIZE;
    }

    return upgst_put_idx;
}

static int fota_upgst_used_cnt(void)
{
    int cnt = 0;

    if (upgst_put_idx == upgst_get_idx)
    {
        cnt = fota_upgst_list[upgst_get_idx].used ? FOTA_UPGST_LIST_SIZE : 0;
    }
    else
    {
        cnt = (FOTA_UPGST_LIST_SIZE + upgst_put_idx - upgst_get_idx) % FOTA_UPGST_LIST_SIZE;
    }

    return cnt;
}

int fota_upgst_dtime_valid_chk(void)
{
    RTCTIME time;

    if (!fota_upgst_used_cnt())
    {
        return 0;
    }

    memset(&time, 0, sizeof(RTCTIME));
    tm_get_abstime(&time);
    if (time.year < 2001)
    {
        return 1;
    }

    if (fota_upgst_list[upgst_get_idx].used)
    {
        if (fota_upgst_list[upgst_get_idx].flowid <= FOTA_CUST_FLOWID_MAX)
        {
            // 修复：直接访问数据数组中的时间字段（位置1-6）
            uint8_t *buf = fota_upgst_list[upgst_get_idx].data;
            if (buf != NULL && fota_upgst_list[upgst_get_idx].len >= 7 && buf[1] == 0)
            {
                memset(&time, 0, sizeof(RTCTIME));
                fota_get_monitor_time(fota_upgst_list[upgst_get_idx].tick, &time);
                buf[1] = dec_to_bcd(time.year - 2000);  // 位置1
                buf[2] = dec_to_bcd(time.mon);          // 位置2
                buf[3] = dec_to_bcd(time.mday);         // 位置3
                buf[4] = dec_to_bcd(time.hour);         // 位置4
                buf[5] = dec_to_bcd(time.min);          // 位置5
                buf[6] = dec_to_bcd(time.sec);          // 位置6
                log_e(LOG_FOTA, "fota_upgst_list[%d] data time is invalid, re-calibrate", upgst_get_idx);
            }
        }
    }

    return 0;
}


int fota_upgst_general_ack(int ack)
{
    log_o(LOG_FOTA, "fota upgst general ack proc beacuse ack:%d", ack);
    return 0;
}

int fota_upgst_data_put(uint8_t *data, int (*ack_proc)(int), int len)
{
    int ret = 0;
    int cnt = 0;

    upgst_lock();

    cnt = fota_upgst_used_cnt();
    log_o(LOG_FOTA, "fota upgst data cnt:%d", cnt);
    log_o(LOG_FOTA, "upgst_get_idx:%d, upgst_put_idx:%d", upgst_get_idx, upgst_put_idx);
    upgst_put_idx = fota_upgst_get_put_idx();
    memset(&fota_upgst_list[upgst_put_idx], 0, sizeof(fota_upgst_rpt_t));
    memcpy(&fota_upgst_list[upgst_put_idx].data, data, len);
    fota_upgst_list[upgst_put_idx].len = len;

    // 优化打印 - 解析数据包内容进行打印
    if (fota_upgst_list[upgst_put_idx].len > 0) {
        uint8_t *pdata = fota_upgst_list[upgst_put_idx].data;
        int data_len = fota_upgst_list[upgst_put_idx].len;
        int offset = 0;
        
        // 1. 文件类别
        if (offset < data_len) {
            log_e(LOG_FOTA, "filetype : 0x%02X", pdata[offset]);
            offset++;
        }
        
        // 2. 时间 (6字节BCD)
        if (offset + 6 <= data_len) {
            log_e(LOG_FOTA, "time     : %02X%02X%02X%02X%02X%02X", 
                  pdata[offset], pdata[offset+1], pdata[offset+2],
                  pdata[offset+3], pdata[offset+4], pdata[offset+5]);
            offset += 6;
        }
        
        // 3. 任务编号长度
        uint8_t taskno_len = 0;
        if (offset < data_len) {
            taskno_len = pdata[offset];
            log_e(LOG_FOTA, "tasknolen: %d", taskno_len);
            offset++;
        }
        
        // 4. 任务编号
        if (offset + taskno_len <= data_len) {
            char taskno[64] = {0};
            if (taskno_len > 0 && taskno_len < sizeof(taskno)) {
                memcpy(taskno, &pdata[offset], taskno_len);
                log_e(LOG_FOTA, "taskno   : %s", taskno);
            }
            offset += taskno_len;
        }
        
        // 5. OTA状态
        if (offset + 2 <= data_len) {
            uint16_t otast = (pdata[offset] << 8) | pdata[offset+1];
            log_e(LOG_FOTA, "otast    : 0x%04X", otast);
            offset += 2;
        }
        
        // 6. 总进度
        if (offset < data_len) {
            log_e(LOG_FOTA, "totalprog: %d%%", pdata[offset]);
            offset++;
        }
        
        // 7. ECU数量
        if (offset + 2 <= data_len) {
            log_e(LOG_FOTA, "ecucnt   : %d/%d", pdata[offset], pdata[offset+1]);
            offset += 2;
        }
        
        // 8. ECU名称长度
        uint8_t ecuname_len = 0;
        if (offset < data_len) {
            ecuname_len = pdata[offset];
            log_e(LOG_FOTA, "ecunamelen: %d", ecuname_len);
            offset++;
        }
        
        // 9. ECU名称
        if (offset + ecuname_len <= data_len) {
            char ecuname[128] = {0};
            if (ecuname_len > 0 && ecuname_len < sizeof(ecuname)) {
                memcpy(ecuname, &pdata[offset], ecuname_len);
                log_e(LOG_FOTA, "ecuname  : %s", ecuname);
            }
            offset += ecuname_len;
        }
        
        // 10. ECU状态
        if (offset < data_len) {
            log_e(LOG_FOTA, "ecust    : 0x%02X", pdata[offset]);
            offset++;
        }
        
        // 11. ECU进度
        if (offset < data_len) {
            log_e(LOG_FOTA, "ecuprog  : %d%%", pdata[offset]);
            offset++;
        }
        
        // 12. 错误码数量
        uint8_t errcnt = 0;
        if (offset < data_len) {
            errcnt = pdata[offset];
            log_e(LOG_FOTA, "errcnt   : %d", errcnt);
            offset++;
        }
        
        // 13. 错误码详情
        if (offset + errcnt * 7 <= data_len) {
            for (int i = 0; i < errcnt; i++) {
                uint8_t *err = &pdata[offset + i * 7];
                log_e(LOG_FOTA, "  err[%d]: %02X %02X%02X %02X%02X%02X%02X", 
                      i, err[0], err[1], err[2], err[3], err[4], err[5], err[6]);
            }
            offset += errcnt * 7;
        }
        
        // 14. 附加参数个数
        if (offset < data_len) {
            log_e(LOG_FOTA, "add_param_cnt: %d", pdata[offset]);
            offset++;
        }
        
        log_e(LOG_FOTA, "data total len: %d, parsed len: %d", data_len, offset);
    } else {
        log_e(LOG_FOTA, "empty upgst data");
    }
    
    fota_upgst_list[upgst_put_idx].used = 1;
    fota_upgst_list[upgst_put_idx].ack_proc = ack_proc ? ack_proc : fota_upgst_general_ack;
    // 修复时间检查：检查数据中的时间字段（位置1-6）是否为0
    if (fota_upgst_list[upgst_put_idx].len >= 7) {
        uint8_t *time_field = &fota_upgst_list[upgst_put_idx].data[1]; // 跳过filetype（位置0）
        if (time_field[0] == 0 && time_field[1] == 0 && time_field[2] == 0 && 
            time_field[3] == 0 && time_field[4] == 0 && time_field[5] == 0) {
            log_o(LOG_FOTA, "fota upgst list[%d] time is 0", upgst_put_idx);
            fota_upgst_list[upgst_put_idx].tick = tm_get_systick();
        }
    }
    log_o(LOG_FOTA, "put upgst data to list[%d] succeed", upgst_put_idx);
    //fota_upgst_put_show(&fota_upgst_list[upgst_put_idx].data);
    upgst_put_idx = (upgst_put_idx + 1) % FOTA_UPGST_LIST_SIZE;
    log_o(LOG_FOTA, "upgst_get_idx:%d, upgst_put_idx:%d", upgst_get_idx, upgst_put_idx);

    upgst_unlock();

    return ret;
}

void fota_upgst_put_show(fota_upgst_t *pdata)
{
    int len = 0;
    uint8_t data[1024] = {0};

    data[len++] = pdata->filetype;
    data[len++] = pdata->time[0];
    data[len++] = pdata->time[1];
    data[len++] = pdata->time[2];
    data[len++] = pdata->time[3];
    data[len++] = pdata->time[4];
    data[len++] = pdata->time[5];
    //pdata->tasknolen = 14; //Fixed length 14 in P203
    data[len++] = pdata->tasknolen;
    log_o(LOG_FOTA, "8788 show, num len:%u, task num is:%s, otast(%d)", pdata->tasknolen, pdata->taskno,pdata->otast);
    if (pdata->tasknolen)
    {
        memcpy(data + len, pdata->taskno, pdata->tasknolen);
        len += pdata->tasknolen;
    }
    data[len++] = pdata->otast >> 8;
    data[len++] = pdata->otast;
    data[len++] = pdata->totalprog;
    data[len++] = pdata->ecucnt[0];
    data[len++] = pdata->ecucnt[1];
    data[len++] = pdata->ecunamelen;
    if (pdata->ecunamelen)
    {
        memcpy(data + len, pdata->ecuname, pdata->ecunamelen);
        len += pdata->ecunamelen;
    }
    data[len++] = pdata->ecust;
    data[len++] = pdata->ecuprog;
    data[len++] = pdata->errcnt;
    log_o(LOG_FOTA, "fota upgst errcnt:%d", pdata->errcnt);
    if (pdata->errcnt)
    {
        memcpy(data + len, pdata->errcode, pdata->errcnt * 7);
        len += pdata->errcnt * 7;
    }

    protocol_dump(LOG_FOTA, "xmlupg data put:", data, len, 1);
}

int fota_xmlst_pack_gen_put(fota_ftp_param_t *ftpst, const char *func)
{   //[CARXML_STEP5.3:ack_ftp_result pack]
    uint8_t upgst_data[4096] = {0};
    int len = 0;

    if(ftpst == NULL)
    {
        log_o(LOG_FOTA, "ftpst error");
        return -1;
    }
    log_o(LOG_FOTA, "put ftpxml data by %s, len=%d", func,ftpst->tasknolen);

    // 1. 文件类别
    upgst_data[len++] = ftpst->filetype;  // 2：车辆模块版本信息XML文件
    
    // 2. 上报时间 (BCD[6])
    fota_get_bcd_time(&upgst_data[len]);
    len += 6;
    
    // 3. OTA任务编号长度
    upgst_data[len++] = ftpst->tasknolen;

    // 4. OTA任务编号
    if(ftpst->tasknolen > 0 && ftpst->tasknolen <= sizeof(ftpst->taskno))
    {
        memcpy(&upgst_data[len], ftpst->taskno, ftpst->tasknolen);
        len += ftpst->tasknolen;
    }
    
    // 5. OTA_STATUS
    upgst_data[len++] = ftpst->otast >> 8;
    upgst_data[len++] = ftpst->otast & 0xFF;
    // 6. 下载/升级整体进度
    upgst_data[len++] = ftpst->totalprog;

    // 7. 刷写ECU数 (Byte[0]已完成数，byte[1]总数)
    // 对于XML文件升级，这里可以设置为无效值
    upgst_data[len++] = 0xFF;  // 已完成数
    upgst_data[len++] = 0xFF;  // 总数

    // 8. ECU名称长度
    uint8_t ecunamelen = 0;
    upgst_data[len++] = ecunamelen;
    
    // 9. ECU名称
    
    // 10. ECU_STATUS
    upgst_data[len++] = 0xFF;
    
    // 11. 当前ECU升级进度
    upgst_data[len++] = 0xFF;
    
    // 12. 错误码数量
    uint8_t errcnt = 0;
    uint8_t errcode[UPGST_ERRCODE_SIZE] = {0};
    upgst_data[len++] = errcnt;
    
    // 13. ERR_CODE (BYTE[7*N])
    if(errcnt > 0 && errcode != NULL)
    {
        memcpy(&upgst_data[len], errcode, errcnt * 7);
        len += errcnt * 7;
    }

    // 14. 附加参数信息个数 (V7.3)
    upgst_data[len++] = 0;  // 暂时不包含附加参数

    return fota_upgst_data_put(upgst_data, NULL, len);
}

void fota_upgst_tsp_ack(uint32_t flowid)
{
    int ret = 1;

    upgst_lock();

    if(fota_upgst_list[upgst_get_idx].used)
    {
        if (fota_upgst_list[upgst_get_idx].flowid > FOTA_CUST_FLOWID_MAX)
        {
            if ((fota_upgst_list[upgst_get_idx].flowid & FOTA_CUST_FLOWID_MAX) == flowid)
            {
                log_o(LOG_FOTA, "fota wait upgst data[%d] is discarded because ack is succeed by flowid[0x%06X]", upgst_get_idx, flowid);
                if (fota_upgst_list[upgst_get_idx].ack_proc)
                {
                    fota_upgst_list[upgst_get_idx].ack_proc(0);
                }
                memset(fota_upgst_list + upgst_get_idx, 0, sizeof(fota_upgst_rpt_t));
                upgst_get_idx = (upgst_get_idx + 1) % FOTA_UPGST_LIST_SIZE;
                ret = fota_upgst_used_cnt();
                log_o(LOG_FOTA, "fota wait upgst data need report cnt:%d", ret);
                // if (!ret)
                // {
                //     fota_upgst_fail_file_del();
                // }
                ret = 0;
            }
        }
    }

    upgst_unlock();

    if (ret)
    {
        log_o(LOG_FOTA, "unknow flowid:0x%06X", flowid);
    }
}


static int shcmd_ftpxmltest(unsigned argc, const char** argv)
{
    char filenamebuf[128];
    memset(filenamebuf,0,sizeof(filenamebuf));
    if (0 == argc)
    {
        shellprintf(" error:fotaftpxml error!\r\n");
        shellprintf(" usage: fotaftpxml [option]\r\n");
        shellprintf("    option: 1  - ftp get xml file\r\n");
        shellprintf("            0  - delete tbox xml file\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        //log_o(LOG_FOTA, "ftp xml cmd = 0x%X",argv[0][0]);
        if (argv[0][0] == '0')
        {
            filenamebuf[0] = '0';
            cfg_set_para(CFG_ITEM_XML_FILE_VERSION,filenamebuf,sizeof(filenamebuf));
            // cfg_set_by_id(CFG_ITEM_XML_FILE_VERSION, filenamebuf, sizeof(filenamebuf), 0);
            shellprintf("XML_FILE_VERSION clear\r\n");
        }
        else if (argv[0][0] == '1')
        {
            shellprintf("ftp get xml file\r\n");
            ft_ftp_request(&fota_upg_xml);
        }
     }else if(2 == argc){
        if((argv[0][0] == '1')&&(strlen(argv[1]) < sizeof(filenamebuf))){
            strcpy(filenamebuf,argv[1]);
            cfg_set_para(CFG_ITEM_XML_FILE_VERSION,filenamebuf,sizeof(filenamebuf));
            // cfg_set_by_id(CFG_ITEM_XML_FILE_VERSION, filenamebuf, sizeof(filenamebuf), 0);
            shellprintf("XML_FILE_VERSION set\r\n");
        }
    }
    return 0;
}
DECLARE_SHCMD(ftpxmltest, "ftpxmltest", "Usage:ftpxmltest 1\n");