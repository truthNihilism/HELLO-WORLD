#ifndef __ICURL_API_H__
#define __ICURL_API_H__

#include "init.h"

#define COM_APP_PKG_DIR            "/usrdata/pkg"

extern int icurl_run(void);
enum
{
    CURL_REQ_GET = 0,//download
    CURL_REQ_PUT,    //upload
    CURL_REQ_NOT_SUPPORT,
};

enum
{
    CURL_NET_PRIVATE = 0,   //
    CURL_NET_PUBLIC,        //
    CURL_NET_NOT_SUPPORT,
};

typedef struct
{
    int req;
    const char *url;
    const char *localpath;
    void (*callback)(int, char *);
    int retry_times;
    int timeout;
    char net_interface[64];
} icurl_req_t;

enum
{
    CURL_EX_OK = 0,//download or upload success
    CURL_EX_FAIL,  //download or upload fail
    CURL_EX_PCT,   //download or upload percentage
    CURL_EX_MAX,
};

extern int i_curl_request(icurl_req_t *icurl_req);
extern int i_curl_cancel_request(int index);

#endif //__ICURL_API_H__