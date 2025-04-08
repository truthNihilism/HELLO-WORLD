
#ifndef __IN_WGET__H__
#define __IN_WGET__H__

//wget http://xtrapath5.xboxprod.izatcloud.net/xtra3grc.bin /mnt/sdcard/xtra3grc.bin    --dns-timeou=2 --connect-timeout=3 --read-timeout=5 --tries=2 --waitretry=5

typedef struct
{
    char cmd[1024];
    char path[128];
    void (*callback)(int, int);
    int retry_times;
    int nm_device;
    int timeinv;
    int timeout;
    int fid;
} in_wget_req_t;

enum
{
    IN_WGET_OK = 0, //wget success
    IN_WGET_FAIL,   //wget fail
    IN_WGET_MAX,
};

enum
{
    IN_WGET_NONE = 0, //wget idle
    IN_WGET_DONE,   //done
    IN_WGET_REQ,   //wget req
    IN_WGET_BUSY,   //wget ing
};


extern int in_wget_request(in_wget_req_t *req);

#endif