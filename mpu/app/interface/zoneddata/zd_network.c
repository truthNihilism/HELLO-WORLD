
#include "zd.h"
#include "cfg_api.h"
#include "diag.h"
#include "file.h"
#include "dir.h"
#include "curl.h"
#include "cJSON.h"

#define MAX_VER_TBL_SIZE   (2 * 1024)

typedef struct _HTTPUP_RESPONSE {
    int  len;
    char resp[MAX_VER_TBL_SIZE];
} HTTPUP_RESPONSE;

static HTTPUP_RESPONSE zdchunk;
static unsigned int iter;
static char * insertpoint;
static char secondhalf[512 * 1024];
extern int g_zd_on;

extern char * ft_getvin();
extern char * ft_geticcid();

static size_t zd_cb(void *data, size_t size, size_t nmemb, void *userp)
{
    size_t this_size = size * nmemb;
    HTTPUP_RESPONSE *mem = (HTTPUP_RESPONSE *)userp;

    log_o(LOG_HTTPUP, " big data resp cnt (%d)", this_size);
    if( mem && ((mem->len + this_size) <= MAX_VER_TBL_SIZE) )
    {
        memcpy(&(mem->resp[mem->len]), data, this_size);
        mem->len += this_size;
    }

    if(zdchunk.len)
        printf("%s", zdchunk.resp);

    return this_size;
}

static int parse_resultcode(void)
{
    cJSON * json;
    unsigned int ii;
    int resCode = -1;
    
    if(zdchunk.len)
    {
        
        json = cJSON_Parse(zdchunk.resp);
        if(json)
        {
            for(ii = 0; ii < cJSON_GetArraySize(json); ii++)
            {
                cJSON * tmpJson;
                        
                tmpJson = cJSON_GetArrayItem(json, ii);
                if((strncmp(tmpJson->string, "result", 6) == 0) && ((tmpJson->type == cJSON_String) || (tmpJson->type == cJSON_Number)))
                {
                    if(tmpJson->type == cJSON_String)
                    {
                        log_o(LOG_ZONEDDATA, "result(str): %s", tmpJson->valuestring);
                        if(sscanf(tmpJson->valuestring, "%d", &resCode) != 1){
                            log_o(LOG_ZONEDDATA, "result conversion failed");
                        }
                    }

                    if(tmpJson->type == cJSON_Number)
                    {
                        log_o(LOG_ZONEDDATA, "result(int): %d", tmpJson->valueint);
                        resCode = tmpJson->valueint;
                    }
                }
            }
            cJSON_Delete(json);
        }        
    }

    return resCode;
}

static void zd_net_line_parser(char * pbuf, unsigned int len)
{
    char line[1024] = {0};
    char * p = pbuf;
    unsigned int cnt = 0;
    int ret;

    while(p < pbuf + len)
    {
        if(*p == '\n')
        {
            if(!cnt)
            {
                p++;
                continue;
            }

            // parse line
            ret = zd_aggr_line(line, cnt);
            if(ret)
            {
                // line is accepted by lower layer, overwrite it with spaces
                memset((char *)((unsigned int)p - cnt), ' ', cnt);
            }
            else
            {
                // not accepted, do nothing
            }
            
            cnt = 0;
        }
        else
        {
            line[cnt] = *p; cnt++;
        }
        
        p++;
    }

    if(cnt)
    {
        ret = zd_aggr_line(line, cnt);
        if(ret)
        {
            // line is accepted by lower layer, overwrite it with spaces
            memset((char *)((unsigned int)p - cnt), ' ', cnt);
        }
    }

    return;
}

static void zd_net_reduce_spaces(char * pbuf, unsigned int * pLen)
{
    char * p = pbuf, * pp;
    unsigned int cnt = 0;
    unsigned int len = *pLen;

    pp = p;
    while((unsigned int)p < (unsigned int)pbuf + len)
    {            
        while(*pp == ' ' || (cnt && *pp == '\n'))
        {
            cnt++; pp++;
            
            if(pp >= pbuf + len)
                break;
        }

        if(cnt)
        {
            if(cnt < 3)
            {
                p += cnt; pp = p; cnt = 0;
                continue;
            }
            
            // remove successive spaces and return
            memcpy(p, pp, len - (p - pbuf) - cnt);
            
            // update valid length
            len -= cnt;

            /* p should stay at the same location since new data has been relocated to it */
            /* p += cnt; */ pp = p; cnt = 0;
        }
        else
        {
            p++; pp = p;
        }
    }

    if(pLen)
        *pLen = len;

    return;
}

void zd_net_get_str(char * pBuf, unsigned int * pLen)
{
    unsigned int ii = 0;
    char * pName, * charloc, * strloc;
    char * strloc2, * strloc3, * strloc4, * strloc5;
    
    unsigned int bufLen = *pLen;
    unsigned int curLen = 0;
    char fpath[64];
    int ret, fd, cnt;
    struct stat fileState;

    *pLen = 0;

    if(!g_zd_on)
    {
        return;
    }
    
    iter = zd_get_iterator();
    memset(pBuf, 0, bufLen);
    
    /* check if there is zoned data needs to be sent */
    if(iter)
    {
        log_o(LOG_ZONEDDATA, " iter %u, filecnt %u", iter, zd_get_cnt_of_iter(iter));

        insertpoint = 0;
        zd_aggr_clear();
        while((pName = zd_get_next_fname(iter)))
        {
            memset(fpath, 0, sizeof(fpath));
            strcpy(fpath, ZD_STATISTIC_PATH);
            strcpy(fpath + strlen(fpath), pName);

            if ((fd = open(fpath, O_RDONLY)) < 0)
            {
                log_e(LOG_ZONEDDATA, " open %s fail", fpath);
                return;
            }

            memset(&fileState, 0, sizeof(fileState));
            if(fstat(fd, &fileState) < 0)
            {
                log_e(LOG_ZONEDDATA, " stat on %s fail", fpath);
                close(fd);
                return;
            }

            if(fileState.st_size + curLen >= bufLen)
            {
                log_e(LOG_ZONEDDATA, " readout buf overflow on file %s", fpath);
                close(fd);
                return;
            }
            
            ret = read(fd, (void *)pBuf + curLen, bufLen - curLen);
            if(ret < 0)
            {
                log_e(LOG_ZONEDDATA, " read fail on file %s", fpath);
                close(fd);
                return;
            }

            printf(" \n%03u, itering on file:(%s)\n", ii, pName);
            //printf(" before(%s) size %d\n", pBuf + curLen, ret);

            // read 'endTime' of last file and replace it with 'endTime' of first file
            cnt = zd_get_cnt_of_iter(iter);
            if((cnt > 1) && (ii == cnt - 1))
            {
                char * pEndStr = strstr(pBuf + curLen, "endTime");
                char * pDstStr = strstr(pBuf, "endTime");
                if(pEndStr && pDstStr)
                {
                     memcpy(pDstStr + 12, pEndStr + 12, 19);
                }
            }
            
            // overwrite header part by spaces except the first file
            charloc = strchr(pBuf + curLen, '[');
            if(ii && charloc && ((unsigned int)charloc >= (unsigned int)(pBuf + curLen)))
            {
                memset(pBuf + curLen, ' ', (unsigned int)charloc - (unsigned int)pBuf - curLen + 1);
            }

            if(!insertpoint && charloc)
            {
                insertpoint = charloc + 2;
            }
            
            zd_net_line_parser(pBuf + curLen, ret);
            //printf(" before reduce(%s) size %d\n", pBuf + curLen, ret);
            
            zd_net_reduce_spaces(pBuf + curLen, (unsigned int *)&ret);
            //*(pBuf + curLen + ret) = 0;
            memset(pBuf + curLen + ret, 0, bufLen - curLen - ret);
            //printf(" after  reduce(%s) size %d\n", pBuf + curLen, ret);
            
            close(fd);

            ii++;
                        
            //printf(" after (%s)\n", pBuf + curLen);
            
            curLen += ret;
        }

        if(insertpoint)
        {
            unsigned int readout;

            // save data behind insertion point
            memset(secondhalf, 0, sizeof(secondhalf));
            memcpy(secondhalf, insertpoint, curLen - (insertpoint - pBuf));

            // remove data behind insertion point then save aggregated data next to it
            readout = bufLen - (insertpoint - pBuf);
            memset(insertpoint, 0, readout);
            zd_aggr_result(insertpoint, &readout);

            // concatenate 
            strcat(pBuf, secondhalf);
            
            curLen += readout;

            if(strlen(pBuf) != curLen)
            {
                printf(" str size error !!! (%u, %u)\n", strlen(pBuf), curLen);
            }
            else
            {
                printf(" str size okay (%u, %u)\n", strlen(pBuf), curLen);
            }
        }

        // remove comma before '],datas'
        strloc = strstr(pBuf, "],\"datas");
        if(strloc)
        {
            char tmp = *strloc;
            
            *strloc = 0;
            charloc = strrchr(pBuf, '}');
            if(charloc)
                *(charloc + 1) = ' ';
            *strloc = tmp;
        }

        //log_o(LOG_ZONEDDATA, "pBuf1(%s)", pBuf);
        #if 1
        strloc2 = strstr(pBuf, "\"startMil\":");
        strloc3 = strrchr(pBuf, '}');
        log_o(LOG_ZONEDDATA, "strloc3(%s)", strloc3);
        //strloc3 = strrchr(pBuf, ',');
        if(strloc2 && strloc3)
        {
            char tmp[128];
            int i;
            memset(tmp, 0, sizeof(tmp));
            for(i = 0; i < (strloc3 - strloc2); i++)
            {
                *(tmp + i) = *(strloc2 + i);
            }
            log_o(LOG_ZONEDDATA, "tmp(%s)", tmp);
            *strloc2 = 0;
            strloc4 = strstr(pBuf, "\"items\":");
            strloc5 = strrchr(pBuf, ']');
            if(strloc4 && strloc5)
            {
                *strloc5 = 0;
                memmove(strloc4 + (strloc3 - strloc2), strloc4, strloc5 - strloc4);
                //strcat(pBuf, tmp);
                memcpy(strloc4, tmp, strloc3 - strloc2);
                *(strloc5 + (strloc3 - strloc2)) = 0;
            }
            strcat(pBuf, "]\n}");
        }
        #endif 
        //log_o(LOG_ZONEDDATA, "pBuf2(%s)", pBuf);

        #if 0
        strloc2 = strstr(pBuf, "\"startMil\":");
        strloc3 = strstr(pBuf, "\"discap\":");
        //log_o(LOG_ZONEDDATA, "strloc2(%s)", strloc2);
        //log_o(LOG_ZONEDDATA, "strloc3(%s)", strloc3);
        if(strloc2 && strloc3)
        {
            char tmp[256];
            int i;
            memset(tmp, 0, sizeof(tmp));
            for(i = 0; i < (strloc3 - strloc2 + 13); i++)
            {
                *(tmp + i) = *(strloc2 + i);
            }
            //log_o(LOG_ZONEDDATA, "(strloc3 - strloc2)(%d) tmp(%s)", (strloc3 - strloc2), tmp);
            *strloc2 = 0;
            strloc4 = strstr(pBuf, "\"items\":");
            strloc5 = strstr(pBuf, "],\"datas");
            //log_o(LOG_ZONEDDATA, "strloc4(%s)", strloc4);
            //log_o(LOG_ZONEDDATA, "strloc5(%s)", strloc5);
            if(strloc4 && strloc5)
            {
                static char tmp1[1024 * 1024];
                int j;
                memset(tmp1, 0, sizeof(tmp1));
                for(j = 0; j < (strloc5 - strloc4 + 1); j++)
                {
                    *(tmp1 + j) = *(strloc4 + j);
                }
                //log_o(LOG_ZONEDDATA, "(strloc5 - strloc4)(%d) tmp1(%s)", (strloc5 - strloc4), tmp1);
                *strloc4 = 0;
                strcat(pBuf, tmp);
                //log_o(LOG_ZONEDDATA, "pBuf(%s)", pBuf);
                strcat(pBuf, tmp1);
                //log_o(LOG_ZONEDDATA, "pBuf(%s)", pBuf);
                strcat(pBuf, "\n}");
            }
        }
        #endif
        
        *pLen = curLen;

        if(curLen)
            printf(" totalsize (%u)\n", curLen);
    }
}

void zd_net_confirm_str(void)
{
    if(iter != 0)
    {
        zd_sending_confirmed(iter);
        iter = 0;

        zd_sync_reportfile(1);
    }
}

void zd_net_get_evtstr(char * pBuf, unsigned int * pLen)
{
    char * evtfile = zd_get_next_evtfname();
    char fpath[64];
    int  fd = 0, ret;
    struct stat fileState;
    unsigned int len = *pLen;
    
    *pLen = 0;

    if(!g_zd_on)
    {
        return;
    }

    memset(pBuf, 0, len);
    if(evtfile && strlen(evtfile))
    {
        memset(fpath, 0, sizeof(fpath));
        strcpy(fpath, ZD_EVENT_PATH);
        strcpy(fpath + strlen(fpath), evtfile);

        if ((fd = open(fpath, O_RDONLY)) < 0)
        {
            log_e(LOG_ZONEDDATA, " open %s fail", fpath);
            return;
        }

        memset(&fileState, 0, sizeof(fileState));
        if(fstat(fd, &fileState) < 0)
        {
            log_e(LOG_ZONEDDATA, " stat on %s fail", fpath);
            close(fd);
            return;
        }

        if(fileState.st_size >= len)
        {
            log_e(LOG_ZONEDDATA, " evt buf too small on file %s", fpath);
            close(fd);
            return;
        }
        
        ret = read(fd, (void *)pBuf, len);
        if(ret < 0)
        {
            log_e(LOG_ZONEDDATA, " read fail on file %s", fpath);
            close(fd);
            return;
        }

        printf(" reading evt file:(%s)\n", fpath);
        printf(" before(%s)\n", pBuf);
        *pLen = ret;
        close(fd);
    }
}

void zd_net_confirm_evtstr(void)
{
    zd_evtsend_confirmed(zd_get_next_evtfname());
}

int zd_http_json_post(char * str, unsigned int slen, unsigned int server)
{
    CURLcode res;
    CURL *curl;
    struct curl_slist *list = NULL;

    if(!slen){
        return -1;
    }

    curl = curl_easy_init();
    if(curl) {
        unsigned char verServer[256 + 1];
        unsigned char verServer1[256 + 1];
        char vin[64]= {0};
        char iccid[64]= {0};
        unsigned int length;
        int tmplen;
        
        memset(verServer, 0, sizeof(verServer));
        length = 256;
        //sprintf((char *)verServer, "http://webhook.site/07629649-f997-47c8-925b-528fd8df0267");
        
        if(!server)
        {
            cfg_get_para(CFG_ITEM_ZD_HTTP_MAIN_SERVER, verServer, &length);
        }
        else
        {
            cfg_get_para(CFG_ITEM_ZD_HTTP_EVT_SERVER, verServer, &length);
        }

        memset(verServer1, 0, sizeof(verServer1));
        tmplen = sprintf((char *)verServer1, "?vin=%s&", ft_getvin());
        sprintf((char *)verServer1 + tmplen, "iccid=%s&version=1.1", ft_geticcid());

        strcat((char *)verServer, (char *)verServer1);
        
        log_o(LOG_ZONEDDATA, " post to server (%s) with datalen(%u)", verServer, strlen(str));
        
        memset(&zdchunk, 0, sizeof(zdchunk));
        
        list = curl_slist_append(list, "Content-Type: application/json");
        list = curl_slist_append(list, "Accept:");

        /* vehicle identity */
        sprintf(vin, "Vin:%s", ft_getvin());
        snprintf(iccid, 6 + 20 + 1, "ICCID:%s", ft_geticcid());

        list = curl_slist_append(list, vin);
        list = curl_slist_append(list, iccid);
        
        curl_easy_setopt(curl, CURLOPT_URL, verServer);
        
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);

        curl_easy_setopt(curl, CURLOPT_USERAGENT, "intest4g/0.1");

        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8); 

        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8); 
        
        /* size of the POST data */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, strlen(str));

        /* pass in a pointer to the data - libcurl will not copy */
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, str);

        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, zd_cb);
        
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&zdchunk);

        res = curl_easy_perform(curl);
        /* Check for errors */ 
        if(res != CURLE_OK)
        {
            log_e(LOG_ZONEDDATA, "curl_easy_perform() failed: %s", curl_easy_strerror(res));
            curl_easy_cleanup(curl);
            curl_slist_free_all(list);
            return -1;
        }
        else
        {
            log_o(LOG_ZONEDDATA, " http easy perform done");
        }
        
        /* always cleanup */ 
        curl_easy_cleanup(curl);

        /* free slist */ 
        curl_slist_free_all(list);

        return parse_resultcode();
    }

    
    return -1;
}

#if 0
void zd_http_form_post(char * str, unsigned int slen)
{
    CURL *curl;
	CURLcode res;
	curl_mime *form = NULL;
	curl_mimepart *tid_field = NULL;
	struct curl_slist *list = NULL;
	char r_buf[2048];
    char tmp[64];
    
    curl = curl_easy_init();
    
    if(curl)
	{
		curl_easy_setopt(curl, CURLOPT_URL, "http://ptsv2.com/t/eastage/post");
		memset(r_buf,0x00,sizeof(r_buf));
		//curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L); //https方式需要加上ssl认证设置
		//curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L); //https方式需要加上ssl认证设置
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, req_reply);  //设置回调函数
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&r_buf);   //设置返回数据的接受缓冲区
		curl_easy_setopt(curl, CURLOPT_HEADER, 1);//取返回报文数据时和报文头一起取回
		//list = curl_slist_append(list,"Connection: Keep-Alive");
		//list = curl_slist_append(list,"Content-Type:multipart/form-data");

        memset(tmp, 0, sizeof(tmp));
        sprintf(tmp, "Content-Length: %u", slen);
		list = curl_slist_append(list, "Content-Type:application/form-data");
		list = curl_slist_append(list, tmp);
		curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
		
		form = curl_mime_init(curl); /* 添加第一条表单数据*/
		tid_field = curl_mime_addpart(form);
		curl_mime_name(tid_field,"tid");
		curl_mime_type(tid_field,"text/plain");
		curl_mime_data(tid_field,"添加的文本类型的表单数据，文件上传",CURL_ZERO_TERMINATED); /* 添加第二条表单数据，上传文件*/

#if 0
		file_field = curl_mime_addpart(form);
		f_list = curl_slist_append(f_list, "Content-Transfer-Encoding: 8bit");
		f_list = curl_slist_append(f_list, "Content-Range: 0-9962/9963");
		f_list = curl_slist_append(f_list, "Content-Length: 9963");
		curl_mime_headers(file_field, f_list, 1);  //设置表单数据的头域
		curl_mime_name(file_field,"File");
		curl_mime_filedata(file_field, "./logo.png"); curl_easy_setopt(curl, CURLOPT_MIMEPOST, form); /*执行POST发送请求*/
#endif

		res = curl_easy_perform(curl);
		if(res != CURLE_OK)
		    fprintf(stderr, "curl_easy_perform() failed: %s\n",  curl_easy_strerror(res)); curl_easy_cleanup(curl); curl_mime_free(form);
		printf("收到的buf=\n%s\n",r_buf);
		
		/* free slist */
		curl_slist_free_all(list);
	}
}
#endif

