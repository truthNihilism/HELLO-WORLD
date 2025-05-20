#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sign.h"
#include "util.h"
#include "time.h"

const int size = 100;

void init_headers(KeyValueList **headers,char* key1,char* v1,char* key2,char* v2) {
        *headers = (KeyValueList*) malloc(sizeof(KeyValueList));
        (*headers)->size = 2;
        (*headers)->kvs = (KV*) malloc(2 * sizeof(KV));
        KV *kvs = (*headers)->kvs;

        kvs[0].k = new_string(key1);
        kvs[0].v = new_string(v1);

        kvs[1].k = new_string(key2);
        kvs[1].v = new_string(v2);


}
void destory(KeyValueList *kvlist) {
        int i=0;
        for ( i = 0; i < kvlist->size; i++) {
                free(kvlist->kvs[i].k);
                free(kvlist->kvs[i].v);
        }

        free(kvlist->kvs);
        free(kvlist);
}

void init_params(KeyValueList **params) {
        *params = (KeyValueList*) malloc(sizeof(KeyValueList));
        (*params)->size = 1;
        (*params)->kvs = (KV*) malloc(1 * sizeof(KV));
        KV *kvs = (*params)->kvs;

        kvs[0].k = new_string("acl");
        kvs[0].v = new_string("");
}

void get_obs(char* url, char* AK ,char* SK, char* ASK, char* OBS_str){
       }

void test_url_auth(){
        char *string_to_sign;
        KeyValueList *headers;
        init_headers(&headers,"Range","bytes=0-1000000000","Date","Sun, 03 Jan 2021 05:42:29 GMT");

        //get_string_to_sign("GET", NULL, NULL, "foton-ota",
        get_string_to_sign("GET", headers, NULL, "foton-ota",
                        "fe3368331421447e8e9a06a330c68ae3/0e1a5a268efc4873bd57d7e13f916121/LRDS6PEB1HT005492-7027780", -1, &string_to_sign);
        printf("%s\n", string_to_sign);


        char *sk = "FfpnzlthZ8qLnIpdYrFLKznpSkrssKqOL2EJY6Ar";
        char *signature;
        get_signature_for_url_auth(sk, string_to_sign, &signature);
        printf("%s\n", signature);

        free(signature);
        free(string_to_sign);
}



int make_date_str(char* date)
{
        struct tm ptr;
        time_t lt;
        char str[100]={0};
        lt=time(NULL);
        //ptr=localtime(&lt);
        localtime_r(&lt,&ptr);
        //strftime(str,100,"%a, %e %h %Y %T GMT",ptr);
        strftime(str,100,"%a, %e %h %Y",&ptr);

        int hour = ptr.tm_hour;
        if(hour<8){
            hour = hour+24-8;
        }
        else{
            hour -=8;
        }
        sprintf(str + strlen("Mon, 04 Jan 2021")," %2d:%02d:%02d GMT",hour,ptr.tm_min,ptr.tm_sec);

        printf("%s\n",str);
        memcpy(date,str,strlen(str));

        //char date_[]={"Mon, 04 Jan 2021 06:43:43 GMT"};
        return 0;
}
static int get_sft_time(char *buf, size_t bufsz)
{
        struct timespec ts;
        struct tm now_time;

        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec -= 8 * 60 * 60;
        localtime_r(&ts.tv_sec, &now_time);

        memset(buf, 0, bufsz);
        //Sun, 26 Sep 2021 13:44:44 GMT
        strftime(buf, bufsz, "%a, %d %b %Y %T GMT", &now_time);

        return strlen(buf);
}

int free_c(char **p)
{
	if(*p==NULL)
	{
		printf("char *p is NULL!\n");
		return 0;
	}
	else
	{
		printf("free char *p!\n");
		free(*p);
		return 0;
	}
	return 0;
}

int make_sign(char* sk,char* range,char *date ,char* bucket,char* object,char* out_signature)
{

        KeyValueList *headers;
		char *sta_addr = NULL;
        init_headers(&headers,"Range",range,"Date",date);

        char *string_to_sign = NULL;
        get_string_to_sign("GET", headers, NULL, bucket,object, -1, &string_to_sign);
        //printf("------------------------->line=%d\n",__LINE__);
        //printf("range=%s\n,data=%s\n,bucket=%s\n,object=%s\n",range,date,bucket,object);
        printf("%s\n", string_to_sign);

        char *signature = NULL;
        get_signature_for_header_auth(sk, string_to_sign, &signature,sta_addr);
        printf("------------------------->line=%d\n",__LINE__);
        printf("%s\n", signature);

        memcpy(out_signature,signature,28);
        printf("------------------------->line=%d\n",__LINE__);

        //free(sta_addr);
        //free_c(&sta_addr);
        free_c(&signature);
        printf("------------------------->line=%d\n",__LINE__);

        //free(string_to_sign);
        free_c(&string_to_sign);
	    printf("------------------------->line=%d\n",__LINE__);
        destory(headers);
        return 0;
}

// Authorization:OBS O1GRZVYMGNCCV9I0QJ4E:CScAGP/I9iAeuQ3xokRxGjgBBFQ=\r\n
// Date: Mon, 04 Jan 2021 06:43:43 GMT\r\n
// Range: bytes=0-1000000000\r\n
// cache-control: no-cache\r\n"};

int makeheaders(char * ak,char* sk,char* bucket,char* object,char* range,char* out_header )
{
        char date[30]={0};
        char authorization[50]={0};

        get_sft_time(date, sizeof(date));

        make_sign(sk,
                        range,
                        date,
                        bucket,
                        object,
                        authorization
                 );

        sprintf(out_header,"Authorization:OBS %s:%s\r\nDate:%s\r\nRange:%s\r\ncache-control: no-cache\r\n",\
                        ak,
                        authorization,
                        date,
                        range
               );
        printf("------------------------->line=%d\n",__LINE__);
        printf("%s",out_header);

        return 0;
}

int obs_make_auth(char *ak, char *sk, char *bucket, char *object, char *auth, char *outdate)
{
    char date[30] = {0};
    char authorization[50] = {0};
    KeyValueList *kvlst = NULL;
    char *sta_addr = NULL;
    char *str_to_sign = NULL;
    char *signature = NULL;

    if (!ak || !sk || !strlen(ak) || !strlen(sk))
    {
        printf("fota ak or sk error");
        return -1;
    }

    get_sft_time(date, sizeof(date));
    strcpy(outdate, date);

    if ((kvlst = (KeyValueList *)malloc(sizeof(KeyValueList))) == NULL)
    {
        printf("fota malloc KeyValueList error");
        return -1;
    }
    kvlst->size = 1;
    if ((kvlst->kvs = (KV *)malloc(1 * sizeof(KV))) == NULL)
    {
        free(kvlst);
        printf("fota malloc KV error");
        return -1;
    }

    kvlst->kvs[0].k = new_string("Date");
    kvlst->kvs[0].v = new_string(date);

    get_string_to_sign("GET", kvlst, NULL, bucket, object, -1, &str_to_sign);
    printf("------------str_to_sign------------>line=%d\n", __LINE__);
    printf("%s\n", str_to_sign);

    get_signature_for_header_auth(sk, str_to_sign, &signature, sta_addr);
    printf("------------signature------------>line=%d\n", __LINE__);
    signature[28] = 0;
    printf("%s\n", signature);
    strcpy(authorization, (const char *)signature);

    sprintf(auth, "Authorization:OBS %s:%s", ak, authorization);
    printf("------------auth------------>line=%d\n", __LINE__);
    printf("%s\n", auth);

    sprintf(outdate, "Date:%s", date);
    printf("------------date------------>line=%d\n", __LINE__);
    printf("%s\n", outdate);

    //free(sta_addr);
    free(signature);
    free(str_to_sign);
    destory(kvlst);

    return 0;
}

#if 0
int main_test(void) {
        //test_header_auth();
        char headers[500]={0};
        makeheaders("O1GRZVYMGNCCV9I0QJ4E",
                        "FfpnzlthZ8qLnIpdYrFLKznpSkrssKqOL2EJY6Ar",
                        "foton-ota",
                        "fe3368331421447e8e9a06a330c68ae3/0e1a5a268efc4873bd57d7e13f916121/LRDS6PEB1HT005492-7027780",
                        "bytes=0-1000000000",
                        headers
                   );
        printf("------------------------->line=%d\n",__LINE__);
        printf("%s\n",headers);
        return 0;
}
#endif
