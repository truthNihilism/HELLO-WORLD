
#ifndef __IN_NSLOOKUP__H__
#define __IN_NSLOOKUP__H__



typedef struct
{
    char url[256];
    char dns[64];
    char ip[48];
    void (*callback)(int, int,char *,void *);
    void *argv;
    int retry_times;
    int nm_device;
    int timeinv;
    int fid;
} in_nslookup_req_t;

enum
{
    IN_NSLOOKUP_OK = 0, //nslookup success
    IN_NSLOOKUP_FAIL,   //nslookup fail
    IN_NSLOOKUP_MAX,
};

enum
{
    INT_NSLOOKUP_NONE = 0, //nslookup idle
    INT_NSLOOKUP_DONE,     //done
    INT_NSLOOKUP_REQ,      //nslookup req
    INT_NSLOOKUP_BUSY,     //nslookup ing
};

enum
{
    FID_NSLOOKUP_PKI = 0, 
    FID_NSLOOKUP_TSP , 
    FID_NSLOOKUP_TEST , 
    FID_NSLOOKUP_MAX,
};

typedef struct
{
    /* protocol status */

	uint32_t retrytimer;
	char	state;
	char	url[256];
	char	ip[256];
	uint16_t port;
}nslookup_stat_t;


extern int in_nslookup_request(in_nslookup_req_t *req);

#endif