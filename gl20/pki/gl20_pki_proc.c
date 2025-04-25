#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <inttypes.h>
#include <time.h>
#include "error.h"
#include "gl20_pki.h"
#include "commonapi/ModuleUDSClientClientImpl.h"
#include "commonapi/UDSClient_Diag.h"
#include "log.h"

#define PKI_FILENUM_MAX  3

#define P10_RES_LEN   16


typedef struct
{
    char filename[64];
	char md5sum[64]; /*正式*/
	char auxmd5sum[64];
}pkifile_t;

static const pkifile_t file_tab[PKI_FILENUM_MAX]=
{
    {"ca.pem",     "8296591e126e5af28b4fce9df0f3cebb", "b5947e2c46f113c3ad3a0240abc11321"},
    {"client.pem", "b045479dba81218470925ceaaaaff440", "9b93877ad68010642b4fbf7630830052"},
    {"clikey.pem", "b63c1f58e02022417dd8637d982f0924", "1f8784dd9e96952aceddbd3ff5be4625"},
};


static int file_comp(const char *file1, const char *file2)
{
    uint8_t md5_1[16] = {0}; 
    uint8_t md5_2[16] = {0};

    return file_getmd5(file1, md5_1) || file_getmd5(file2, md5_2) || memcmp(md5_1, md5_2, 16);
}


int check_capem_file_md5sum(const char *filepath)
{
	int ret = -1;

	assert(filepath != NULL);

	if(!file_exist(COM_APP_CLICA_FILE))
	{
		ERROR("no ca.pem file!");
		return ret;
	}

	ret = file_comp(COM_APP_CLICA_FILE,filepath);
	if(ret)
	{
		ERROR("ca.pem file md5 error!");
	}

	return ret;
}


static int file_pki_path_check(char *path)
{
    if(path == NULL)
    {
        ERROR("pki check path is NULL\n");
        return -1;
    }
    if(!dir_exists(path))
    {
        return -1;
    }
    return 0;
}

static int file_pki_file_check(char *path, char *filename)
{
    char pfile[64] = {0};
    if(path == NULL)
    {
        ERROR("pki check path is NULL\n");
        return -1;
    }
    if(filename == NULL)
    {
        ERROR("pki check filename is NULL\n");
        return -1;
    }
    if(sizeof(pfile) < (strlen(path) + strlen(filename)))
    {
        ERROR("pki check file lengnth error\n");
        return -1;
    }
    strcpy(pfile,path);
    strcat(pfile,filename);
    if(!file_exist(pfile))
    {
        ERROR("pki check file:%s not exist",pfile);
        return -1;
    }

    if(!file_size(pfile))
    {
		file_delete(pfile);
		ERROR("file(%s) pki check file size is 0,delete_file(%s) ",pfile,pfile);
        return -1;
    }
    return 0;
}


static int file_pki_file_sync(char *src, char *dst, char *filename)
{
    char path_s[64] = {0};
    char path_d[64] = {0};
    int err_cnt = 0;
    int ret = 0;
    if(src == NULL || dst == NULL || filename == NULL)
    {
        ERROR("param is NULL\n");
        return -1;
    }
    if(sizeof(path_s) <(strlen(src) + strlen(filename)) 
    || sizeof(path_d) <(strlen(dst) + strlen(filename)))
    {
        ERROR("param length error\n");
        return -1;
    }
    
    strcpy(path_s,src);  //获取路径
    if(file_pki_file_check(path_s,filename)< 0)
    {
        ERROR("file(%s) of src is no exist!!!\n",filename);
        return -1;
    }
    strcat(path_s,filename);  //获取源文件名
    
    strcpy(path_d,dst);       //获取备份路径 
    strcat(path_d,filename);  //获取备份文件名
    if(file_comp(path_d,path_s))
    {
        do
        {
            ret = file_copy(path_d,path_s);
            ret = file_comp(path_d,path_s);
            err_cnt++;
        } while(ret && err_cnt <= 3);
    }
    
    if(!err_cnt)
    {
        DEBUG("file(%s) MD5 is same\n",path_s);
    }
    else if(err_cnt <= 3)
    {
        INFOR("file(%s) bk successud!!!\n",path_s);
    }
    else 
    {
        ERROR("copy file fail :%s", path_d);  
        return -1;
    }
    return 0;
}


int inst_pki_file_backup(char *srcpath, char *bakpath)
{
    int i = 0;

    if(srcpath == NULL || bakpath == NULL)
    {
        ERROR("path(bakpath) is NULL!\n");
        return -1;
    }
    
    INFOR("file_sync src: %s to dst: %s" ,srcpath, bakpath);

    if(emmc_st() != EMMC_ST_OK)
    {
        ERROR("emmc is  not ok!\n");
        return -1;
    }

    if(file_pki_path_check(srcpath) < 0)
    {
        ERROR("path(%s) is no exits!!!\n",srcpath);
        if (dir_make_path(srcpath, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            ERROR("Fail to create dir:%s", srcpath);    // 创建指定路径
        }
        return -1;
    }

    if(file_pki_path_check(bakpath) < 0)
    {
        if (dir_make_path(bakpath, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            ERROR("Fail to create dir:%s", bakpath);    // 创建指定路径
            return -1;
        }
    }

    for( i = 0;i< PKI_FILENUM_MAX;i++)
    {
        char *file_name = (char *)(file_tab[i].filename);
        if(file_pki_file_sync(srcpath,bakpath,file_name) < 0)
        {
            //ERROR("path(%s%s) is write error!!!\n",srcpath,(const char *)(file_tab[i].filename));
        }
    }
    return 0;
}



/*********************************************************************
 功能：诊断通信接口
 输入: nodetype : 0：DoCan 1:Doip（注意Doip诊断请求和响应只能用异步接口）
       req_type :诊断通信接口请求类型
       req_data:请求数据
       req_len:请求数据长度
       res：通信接口响应数据
       res_max_len:响应最大缓存长度
 返回：返回通信结果
********************************************************************/
#if 0
static int uds_comm(UDSClient_request_hdr_t req_header,
                     uint8_t *req_data,
                     UDSClient_request_t *res,
                     uint32_t res_max_len)
{
    ERROR_CHECK(res != NULL,return -1,"res == NULL");
    uint8_t *req_buf = calloc(1,sizeof(UDSClient_request_hdr_t)+req_header.data_size);
    if(req_buf == NULL){
        ERROR("req_buf calloc fail");
        return -1;
    }
    uint8_t *res_buf = calloc(1,sizeof(UDSClient_request_hdr_t)+res_max_len);
    if(res_buf == NULL){
        ERROR("res_buf calloc fail");
        if(req_buf!=NULL){
            free(req_buf);
        }
        return -1;
    }
    uint32_t res_len = sizeof(UDSClient_request_hdr_t)+res_max_len;
    
    memcpy(req_buf,(uint8_t *)&req_header,sizeof(UDSClient_request_hdr_t));
    memcpy(req_buf+sizeof(UDSClient_request_hdr_t),req_data,req_header.data_size);
    DDUMP("req_buf",req_buf,sizeof(UDSClient_request_hdr_t) + req_header.data_size);
    if(!moduleUDSClient_RequestDiag_Block_Call((uint8_t*)req_buf,sizeof(UDSClient_request_hdr_t) + req_header.data_size,res_max_len,(uint8_t *)res_buf,&res_len))
    {
        WARNN("res_len:%u",res_len);
        DDUMP("res_buf",res_buf,res_len);
        memcpy(res,res_buf,sizeof(UDSClient_request_hdr_t));
        if(res->hdr.data_size){
            res->data = calloc(1,res->hdr.data_size);
            if(res->data == NULL){
                ERROR("res->data calloc fail");
                if(req_buf!=NULL)free(req_buf);
                if(res_buf!=NULL)free(res_buf);
                return -1;
            }
        }
        WARNN("res->hdr.data_size:%u",res->hdr.data_size);
        if(res->hdr.data_size)memcpy(res->data,res_buf+sizeof(UDSClient_request_hdr_t),res->hdr.data_size);
    }
    if(req_buf!=NULL)free(req_buf);
    if(res_buf!=NULL)free(res_buf);
    return res->hdr.res;
}
#else
static int uds_comm(UDSClient_request_hdr_t req_header,  
                    uint8_t *req_data,  
                    UDSClient_request_t *res,  
                    uint32_t res_max_len)  
{  
    ERROR_CHECK(res != NULL, return -1, "res == NULL");  
  
    uint8_t *req_buf = calloc(1, sizeof(UDSClient_request_hdr_t) + req_header.data_size);  
    if (req_buf == NULL) {  
        ERROR("req_buf calloc fail");  
        return -1;  
    }  
  
    uint8_t *res_buf = calloc(1, sizeof(UDSClient_request_hdr_t) + res_max_len);  
    if (res_buf == NULL) {  
        ERROR("res_buf calloc fail");  
        free(req_buf);  
        return -1;  
    }  
  
    uint32_t res_len = sizeof(UDSClient_request_hdr_t) + res_max_len;  
  
    memcpy(req_buf, (uint8_t *)&req_header, sizeof(UDSClient_request_hdr_t));  
    memcpy(req_buf + sizeof(UDSClient_request_hdr_t), req_data, req_header.data_size);  
    DDUMP("req_buf", req_buf, sizeof(UDSClient_request_hdr_t) + req_header.data_size);  
  
    if (!moduleUDSClient_RequestDiag_Block_Call((uint8_t*)req_buf, sizeof(UDSClient_request_hdr_t) + req_header.data_size,  
                                               res_max_len, (uint8_t *)res_buf, &res_len))  
    {  
        WARNN("res_len:%u", res_len);  
        DDUMP("res_buf", res_buf, res_len);  
        memcpy(res, res_buf, sizeof(UDSClient_request_hdr_t));  
        if (res->hdr.data_size) {  
            res->data = calloc(1, res->hdr.data_size);  
            if (res->data == NULL) {  
                ERROR("res->data calloc fail");  
                free(req_buf);  
                free(res_buf);  
                return -1;  
            }  
        }  
        WARNN("res->hdr.data_size:%u", res->hdr.data_size);  
        if (res->hdr.data_size) {  
            memcpy(res->data, res_buf + sizeof(UDSClient_request_hdr_t), res->hdr.data_size);  
        }  
    }  
  
    free(req_buf);  
    free(res_buf); // 直接调用 free 而无需检查 NULL  
  
    return res->hdr.res;  
}

#endif



static int UDS_get_p10_data(void)
{
    int ret  = 0;
    UDSClient_request_t res;
    UDSClient_request_hdr_t req_header;
    memset(&req_header,0,sizeof(req_header));
    memset(&res,0,sizeof(res));
    unsigned char P10_dat[PKI_P10_DATA_LEN_MAX] = {0};
    unsigned int p10_len = 0;
    uint8_t data[PKI_P10_DATA_LEN_MAX] = {0};
    memset(P10_dat,0,sizeof(P10_dat));
    if((ret = gl20_gen_csr_der_p10(P10_dat,&p10_len)) != 0)
    {
        ERROR("gen_csr_der_base64 error");
        return -1;
    }

    memcpy(data,P10_dat,p10_len);
    req_header.nodetype = UDS_NODE_TYPE_CAN;
    req_header.type = UDSCLIENT_P10_DATA;
    req_header.data_size = p10_len;
    ret = uds_comm(req_header,data,&res,sizeof(UDSClient_request_hdr_t)+P10_RES_LEN);
    if(ret == 0){
        if(res.data != NULL){
          INFOR(" res : %d ", res.data[0]);
        }
    }
    if(res.data != NULL)free(res.data);
    return ret;
}



void inst_get_p10_data(void)
{
    if(gl20_get_req_p10_flag())
    {
        gl20_set_req_p10_flag(0);
        INFOR("p10 req!!!! ");
        UDS_get_p10_data();
    }
}


static int shcmd_certfilemd5(unsigned argc, const char **argv)
{
	unsigned char i;

	for(i = 0; i < PKI_FILENUM_MAX ; i++ )
	{
		sh_print("certfile: %10s, filemd5: %s, preiflemd5: %s\n",file_tab[i].filename,file_tab[i].md5sum,file_tab[i].auxmd5sum);
	}
    sh_leave(0);
}

DECLARE_SHCMD(certfilemd5,"cert filemd5sum ","valid 0;unvalid 1");


