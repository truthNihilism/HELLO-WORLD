#ifndef _GL20_FILE_PROC_H_
#define _GL20_FILE_PROC_H_

/* 要处理的文件类型 */
typedef enum
{
    GL20_FILE_PROC_TYPE_LOG = 0,
    GL20_FILE_PROC_TYPE_CAN,
    GL20_FILE_PROC_TYPE_MAX,
}GL20_FILE_PROC_TYPE;

/* 文件处理结果类型 */
typedef enum
{
    GL20_FILE_PROC_RST_OK = 0, //OK
    GL20_FILE_PROC_RST_FAIL,   //Fail
    GL20_FILE_PROC_RST_PCT,    //进度
    GL20_FILE_PROC_RST_MAX,
}GL20_FILE_PROC_RST_TYPE;


typedef enum
{
    CURL_REQ_FTP_GET = 0,     //ftp download
    CURL_REQ_FTP_PUT,         //ftp upload
    CURL_REQ_HTTP_POST,       //http post form(include file)
    CURL_REQ_NOT_SUPPORT1,
}gl20_icurl_req_typ_t;


typedef enum 
{
    IDLE = 0,         
    BUSY = 1,   
    ENDUP= 2,
}GL20_COMPRESS_ST;
    
typedef struct _GL20_FILE_PROC_REQ_PAR_TYPE
{
    GL20_COMPRESS_ST sta;
    GL20_FILE_PROC_TYPE type;
    int a;
    void (*callback)(GL20_FILE_PROC_RST_TYPE, GL20_FILE_PROC_TYPE, char *, int );//结果，参数
}GL20_FILE_PROC_REQ_PAR_TYPE;


/*
* 文件处理请求
* 参数：[IN] req，请求信息
* 返回：
*       0，成功  其他，失败
*/
int gl20_file_proc_req(GL20_FILE_PROC_REQ_PAR_TYPE *req);

/*
检查删除无用文件
*/
void gl20_check_delet_file(void);
int gl20_compress_log_file_handler(char file_type);
int gl20_log_url_setting(char *Url);
int gl20_upload_file_handler(int file_typ, char *path);
#endif