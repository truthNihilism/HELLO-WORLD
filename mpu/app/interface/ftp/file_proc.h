#ifndef _FILE_PROC_H
#define _FILE_PROC_H

/* 要处理的文件类型 */
typedef enum
{
    FILE_PROC_TYPE_LOG = 0,
    FILE_PROC_TYPE_CAN,
    FILE_PROC_TYPE_MAX,
}FILE_PROC_TYPE;

/*文件处理结果类型*/
typedef enum
{
    FILE_PROC_RST_OK = 0, //OK
    FILE_PROC_RST_FAIL,   //Fail
    FILE_PROC_RST_PCT,    //进度
    FILE_PROC_RST_MAX,
}FILE_PROC_RST_TYPE;

typedef struct
{
    FILE_PROC_TYPE type;
    int a;
    void (*callback)(FILE_PROC_RST_TYPE, FILE_PROC_TYPE, char *, int );////结果，参数
}FILE_PROC_REQ_PAR_TYPE;

typedef enum
{
    CURL_REQ_FTP_GET = 0, //ftp download
    CURL_REQ_FTP_PUT,     //ftp upload
    CURL_REQ_HTTP_POST,   //http post form(include file)
    CURL_REQ_NOT_SUPPORT1,
}icurl_req_typ_t;

void check_delet_file(void);
int ftp_compress_log_file_handler(void);

#endif