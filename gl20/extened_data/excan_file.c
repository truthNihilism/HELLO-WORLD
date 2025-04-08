#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include "dir.h"
#include "CANFIFO.h"
#include "init.h"
#include "error.h"
#include "param.h"
#include "shell.h"
#include "excan_data.h"
#include "excan_file.h"
#include "emmc.h"
#include "minizip/zip.h"


static ExFileCfgInfo  g_ex_file_cfg = {0};
static char zip_file_name[128];

static pthread_mutex_t  ex_file_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define EX_FILE_CFG_LOCK()    pthread_mutex_lock(&ex_file_mtx)
#define EX_FILE_CFG_UNLOCK()  pthread_mutex_unlock(&ex_file_mtx)

static pthread_mutex_t  ex_dir_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define EX_DIR_LOCK() pthread_mutex_lock(&ex_dir_mtx)
#define EX_DIR_UNLOCK() pthread_mutex_unlock(&ex_dir_mtx)


static pthread_mutex_t  ex_file_gz_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define EX_FILE_GZ_LOCK()    pthread_mutex_lock(&ex_file_gz_mtx)
#define EX_FILE_GZ_UNLOCK()  pthread_mutex_unlock(&ex_file_gz_mtx)





int excan_file_init(void)
{
    memset(&g_ex_file_cfg,0x0,sizeof( ExFileCfgInfo));
    pthread_mutex_init(&ex_file_mtx, NULL);
    pthread_mutex_init(&ex_dir_mtx, NULL);
    pthread_mutex_init(&ex_file_gz_mtx, NULL);
    return 0;
}


/****************************************************************
 * function:     exdata_read
 * description:  data  read
 * input:        fd,file descriptor
 *               len,read data len
 * output:       buf
 * return:       0 indicates success;
 *               others indicates failed
 ****************************************************************/
static int exfile_read(int fd, uint8_t *buf, int len)
{
    int rlen = 0;
    int ret;

    while (rlen < len)
    {
        ret = read(fd, buf + rlen, len - rlen);
        if (ret < 0)
        {
            ERROR("Fail to read:%d",ret);
            return -1;
        }

        if (0 == ret)
        {
            break;
        }

        rlen += ret;
    }

    return rlen;
}

#if EXCAN_GL20_FUNC_ENABLE
/*
返回值：0，成功 其他，失败
*/
int rwcan_open_file(char *f_path, FILE **fp_p)
{
    int ret = 0;

    if (NULL == f_path || NULL == fp_p)
    {
        ERROR( "par error");
        return -1;
    }

    /* check if EMMC is mount OK*/
    if(!excan_emmc_status_get())
    {
        ERROR("emmc is not ok");
        return -2;
    }

    if(!dir_exists(RT_EX_CACHE_PATH))
    {
        if (dir_make_path(RT_EX_CACHE_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            ERROR("Fail to create dir:%s", RT_EX_CACHE_PATH);
            return -3;
        }
    }
    else
    {
        DIR *dir;
        struct dirent *file;
        int file_cnt = 0;
        uint64_t time = 0;
        uint64_t time_tmp;

        char tmp_path[256] = {0};
        if ((dir = opendir(RT_EX_CACHE_PATH)) == NULL)
        {
            ERROR("Fail to open dir, error:%s, path;%s", strerror(errno), RT_EX_CACHE_PATH);
            return -4;
        }
        
        while ((file = readdir(dir)) != NULL)
        {
            if (strcmp(file->d_name, ".") == 0 || strcmp(file->d_name, "..") == 0)
            {
                continue;
            }

            /* 普通文件 */
            if (DT_REG == file->d_type)
            {
                if (sscanf(file->d_name, "%" SCNu64 ".asc", &time_tmp) != 1)
                {
                    ret = -1;
                }
                else
                {
                    if (0 == time || time_tmp < time)
                    {
                        time = time_tmp;
                    }

                    /*检查时间戳错误*/
                    if(time_tmp >= 20370000000000)
                    {
                         ret = -1;
                    }

                    if(ret) 
                    {
                        ERROR("delet excan file:%s", file->d_name);
                        ret = 0;
						strcpy(tmp_path, RT_EX_CACHE_PATH"/");
                        strcat(tmp_path, file->d_name);
                        if (remove(tmp_path))
                        {
                            ERROR("Fail to remove file :%s ,error:%s", tmp_path, strerror(errno));
                        }
                    } 
                    file_cnt++;
                    INFOR("file_name :%s, file_cnt :%02d, time:%lld", file->d_name,file_cnt,time);
                }
            }
        }
        closedir(dir);

        if (file_cnt >= listFileNumMax_ms)
        {
            /*删除.asc文件*/
            strcpy(tmp_path, RT_EX_CACHE_PATH);
            sprintf(tmp_path + strlen(tmp_path), "/%" PRIu64 ".asc", time);
            if (remove(tmp_path))
            {
                ERROR( "Fail to remove file :%s ,error:%s", tmp_path, strerror(errno));
                return -5;
            }
            else
            {
                ERROR( "remove file :%s ok,error:%s", tmp_path, strerror(errno));
            }
            /*删除.zip文件*/
            strcpy(tmp_path, RT_EX_ZIP_PATH);
            sprintf(tmp_path + strlen(tmp_path), "/%" PRIu64 ".zip", time);
            if (remove(tmp_path))
            {
                ERROR( "Fail to remove file :%s ,error:%s", tmp_path, strerror(errno));
                return -5;
            }
            else
            {
                ERROR( "remove file :%s ok,error:%s", tmp_path, strerror(errno));
            }
        }
    }

    *fp_p = fopen(f_path, "w");
    if (NULL == *fp_p)
    {
        ERROR("Fail to open file:%s ,error:%s", f_path, strerror(errno));
        return -1;
    }

    EX_DIR_LOCK();
    set_excan_file_path(f_path);
    EX_DIR_UNLOCK();
    
    return 0;
}

#endif
/*
 * function:     VehicleParam_Exfile_cfg
 * description:  扩展文件配置
 * return:       int
 * */
int VehicleParam_Exfile_cfg(gl20_t *gl20)
{
    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam_rec;

    if(!p_msg_VehicleParam )
    {
         ERROR(" msg_VehicleParam is NULL");
         return -1;
    }

    /*判断设置成员是否存在，不存在则错误*/
    if(!p_msg_VehicleParam->has_exDataFileCfg) {
        ERROR("error, UP_EX_FILE_CFG have no exDataFileCfg");
        return -1;
    }

    switch(p_msg_VehicleParam->exDataFileCfg.type)
    {
        /*请求获取目录的文件列表*/
        case VehicleParam_DownExFileType_DownExFileT_List:
            if(!p_msg_VehicleParam->exDataFileCfg.dir){
                ERROR("error, DownExFileT_List have no dir");
                break;
            }
            sprintf(g_ex_file_cfg.dir, p_msg_VehicleParam->exDataFileCfg.dir, sizeof(g_ex_file_cfg.dir));
            g_ex_file_cfg.type = p_msg_VehicleParam->exDataFileCfg.type;
            g_ex_file_cfg.respFlag = exData_resp_OK;
            break;
            
        /*请求文件下载*/
        case VehicleParam_DownExFileType_DownExFileT_DownFile:
            VehicleParam_downexfile_download_file(p_msg_VehicleParam);
            break;

        default:
        break;
    }
    return 0;
}


/*
列出目录文件信息发送
 * */
static int listDir_send(ExFileCfgInfo t_ex_file_cfg, gl20_t *gl20)
{
    int ret;
    u16 i_u16;
    u16 len = 0;
    struct dirent *t_qdirent;
    DIR *dir_fd;
    struct stat exstat;
    int fileNUm = 0;
    char t_topic[128];
    VehicleParam_FileOrDir t_file_dir[listFileNumMax_ms] = {0};

    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam;
    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam;

    if(NULL == t_ex_file_cfg.dir)
    {
		 ERROR("t_ex_file_cfg.dir is null");
         return -1;
    }

    INFOR("list dir:%s", t_ex_file_cfg.dir);
    //打开目录，获取句柄
    EX_DIR_LOCK();
    dir_fd = opendir(t_ex_file_cfg.dir);
    if(!dir_fd){
        EX_DIR_UNLOCK();
        ERROR("open dir error, %s", t_ex_file_cfg.dir);
        return -1;
    }
    DEBUG("list dir:%s", t_ex_file_cfg.dir);
    chdir(t_ex_file_cfg.dir);
    /*初始化结构体msg_VehicleParam*/
    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    /*CommandParam 命令的类型设置， 执行动作*/
    p_msg_VehicleParam->commandParam.commandType = VehicleParam_CommandType_EXECUTION_ACTION;
    /*CommandParam 服务ID设置*/
    p_msg_VehicleParam->commandParam.has_serviceId = true;
    p_msg_VehicleParam->commandParam.serviceId = VehicleParam_ServiceId_UP_EX_FILE_CFG;
    /*exDataFileCfg 配置*/
    p_msg_VehicleParam->has_exDataFileCfg = true;
    p_msg_VehicleParam->exDataFileCfg.type = VehicleParam_DownExFileType_DownExFileT_ListResp;
    /*exDataFileCfg dir配置*/
    p_msg_VehicleParam->exDataFileCfg.dir = t_ex_file_cfg.dir;

    /*文件最多 listFileNumMax_ms*/
    p_msg_VehicleParam->exDataFileCfg.fileOrDir = t_file_dir;

    while(1){
        //读取目录信息
        t_qdirent = readdir(dir_fd);
        //判断信息结果，无结果则读取完目录
        if(!t_qdirent) break;
        //需要列出文件 ，列出数量小于 listFileNumMax_ms
        if(fileNUm >= listFileNumMax_ms) { continue; }

        if(strcmp(t_qdirent->d_name, ".") == 0 || strcmp(t_qdirent->d_name, "..") == 0)
        {                    
            continue;
        }

        //判断文件信息是否存在
		if(t_qdirent->d_type == DT_REG)
		{
			if(stat(t_qdirent->d_name, &exstat) < 0) {break;}
		}
        /*动态申请内存*/
        len = PB_BYTES_ARRAY_T_ALLOCSIZE(strlen(t_qdirent->d_name)) + 1;
        t_file_dir[fileNUm].name = malloc(len);
        if(!t_file_dir[fileNUm].name){
        break;
        }
        memset(t_file_dir[fileNUm].name,0,len);
        memcpy(t_file_dir[fileNUm].name,t_qdirent->d_name, strlen(t_qdirent->d_name));
        t_file_dir[fileNUm].type = (t_qdirent->d_type == DT_REG) ? TSP_FILE_T : TSP_DIR_T;
        t_file_dir[fileNUm].size = (t_qdirent->d_type == DT_REG) ? exstat.st_size : 0;
        INFOR("t_file_dir[%d].name :%s, type :%d, size :%d",fileNUm, t_file_dir[fileNUm].name,t_file_dir[fileNUm].type,t_file_dir[fileNUm].size);
        //读取文件数 加1
        fileNUm += 1;
    }

    closedir(dir_fd);
    EX_DIR_UNLOCK();
    p_msg_VehicleParam->exDataFileCfg.fileOrDir_count = fileNUm;
    ret = gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),p_msg_VehicleParam);
    /*动态内存释放*/
    for(i_u16 = 0; i_u16 < fileNUm; i_u16++){
        release_ptr(t_file_dir[i_u16].name);
    }
    if(ret)
    {
        ERROR("Encoding vehicleparam failed");
        return -1;
    }
    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);

    /*Main打包*/
    i_u16 = sizeof(gl20->msg.buf_main);
    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &i_u16,p_msg_MainParam)){
        ERROR("main encode error");
        return -1;
    }
    memset(t_topic, 0, sizeof(t_topic));
    gl20_prot_t *prot = gl20_get_prot_ptr();
    sprintf(t_topic, ExDataLocalUpCfg_Tbox, prot->vin);
    ret = gl20_Mqtt_Publish( t_topic, gl20->msg.buf_main, i_u16,0,gl20->state.seq);
    return ret;
}




/*
 *  列出目录文件信息,发送
 * */
static int listDir_dump(void)
{
    struct dirent *t_qdirent;
    DIR *dir_fd;
    struct stat exstat;
    int fileNUm = 0;
    char t_dir[128] = {"/mnt/sdcard/excache_rt"};
    VehicleParam_FileOrDir t_file_dir[listFileNumMax_ms] = {0};
    int name_len = 0;
    //打开目录，获取句柄
    EX_DIR_LOCK();
    dir_fd = opendir(t_dir);
    if(!dir_fd){
        EX_DIR_UNLOCK();
        ERROR("open dir error, %s", t_dir);
        return -1;
    }
    chdir(t_dir);
    
    while(1){
        //读取目录信息
        t_qdirent = readdir(dir_fd);
        //判断信息结果，无结果则读取完目录
        if(!t_qdirent) break;

        //需要列出文件 ，列出数量小于 listFileNumMax
        if(fileNUm >= listFileNumMax_ms) { continue; }

        //判断文件类型是否是标准文件
        if(t_qdirent->d_type != DT_REG) {continue; }
        
        //判断文件信息是否存在
        if(stat(t_qdirent->d_name, &exstat) < 0) {break;}

        /*动态申请内存*/
        name_len = PB_BYTES_ARRAY_T_ALLOCSIZE(strlen(t_qdirent->d_name)) + 1;
        t_file_dir[fileNUm].name = malloc(name_len);

        if(!t_file_dir[fileNUm].name){
        break;
        }
        memset(t_file_dir[fileNUm].name,0,name_len);
        memcpy(t_file_dir[fileNUm].name,t_qdirent->d_name, strlen(t_qdirent->d_name));
        t_file_dir[fileNUm].type = t_qdirent->d_type;
        t_file_dir[fileNUm].size = exstat.st_size;
        INFOR("t_file_dir[%d].name :%s, type :%d, size :%d",fileNUm, t_file_dir[fileNUm].name,t_file_dir[fileNUm].type,t_file_dir[fileNUm].size);
        fileNUm += 1;
    }

    closedir(dir_fd);
    chdir(t_dir);
    EX_DIR_UNLOCK();
    return 0;
}

/*
 *  扩展数据文件上传结果回应
 *
 * */
static void exData_fileUp_Resp(ExFileCfgInfo t_ex_file_cfg, gl20_t *gl20, VehicleParam_DownExFileErrCode errorCode)
{
    u16 i_u16;
    char t_topic[128];

    VehicleParam *p_msg_VehicleParam = &gl20->msg.msg_VehicleParam_rec;
    MainParam *p_msg_MainParam =  &gl20->msg.msg_MainParam_rec;

    /*初始化结构体msg_VehicleParam*/
    memset(p_msg_VehicleParam, 0, sizeof(VehicleParam));
    /*CommandParam 命令的类型设置， 执行动作*/
    p_msg_VehicleParam->commandParam.commandType = VehicleParam_CommandType_EXECUTION_ACTION;
    /*CommandParam 服务ID设置*/
    p_msg_VehicleParam->commandParam.has_serviceId = true;
    p_msg_VehicleParam->commandParam.serviceId = VehicleParam_ServiceId_UP_EX_FILE_CFG;
    /*exDataFileCfg 配置*/
    p_msg_VehicleParam->has_exDataFileCfg = true;
    p_msg_VehicleParam->exDataFileCfg.type = VehicleParam_DownExFileType_DownExFileT_DownFileResp;
    /*exDataFileCfg downFile 配置*/
    p_msg_VehicleParam->exDataFileCfg.has_downFile = true;
    p_msg_VehicleParam->exDataFileCfg.downFile.action = VehicleParam_DownFileAction_Action_trsm_data;
    EX_FILE_CFG_LOCK();
    p_msg_VehicleParam->exDataFileCfg.downFile.filePath = g_ex_file_cfg.filePath;
    EX_FILE_CFG_UNLOCK();
    /*exDataFileCfg downFile errorcode配置*/
    p_msg_VehicleParam->exDataFileCfg.downFile.has_errorcode = true;
    p_msg_VehicleParam->exDataFileCfg.downFile.errorcode = errorCode;

    if(gl20_pb_encode_vehicleparam(gl20->msg.buf_veh,sizeof(gl20->msg.buf_veh),p_msg_VehicleParam))
    {
        ERROR("Encoding vehicleparam failed");
        return ;
    }

    gl20_pb_set_mainparam_basic(VehicleParamT,gl20->msg.sequenceId, p_msg_MainParam);

    /*Main打包*/
    i_u16 = sizeof(gl20->msg.buf_main);
    if(gl20_pb_encode( gl20->msg.buf_veh, gl20->msg.buf_main, &i_u16, p_msg_MainParam)){
        ERROR("main encode error");
        return ;
    }

    memset(t_topic, 0, sizeof(t_topic));
    gl20_prot_t *prot = gl20_get_prot_ptr();
    sprintf(t_topic, ExDataLocalUpCfg_Tbox, prot->vin);
    gl20_Mqtt_Publish( t_topic, gl20->msg.buf_main, i_u16, 0,0);
}





int VehicleParam_downexfile_list(VehicleParam  *msg_VehicleParam)
{
    if(!msg_VehicleParam->exDataFileCfg.dir)
    {
         ERROR("error, DownExFileT_List have no dir");
         return -1;
    }
    
    sprintf(g_ex_file_cfg.dir, msg_VehicleParam->exDataFileCfg.dir, sizeof(g_ex_file_cfg.dir));
    g_ex_file_cfg.type = msg_VehicleParam->exDataFileCfg.type;
    g_ex_file_cfg.respFlag = exData_resp_OK;

    return 0;
}


int VehicleParam_downexfile_download_file(VehicleParam  *msg_VehicleParam)
{
    //如果先收到 请求获取目录的文件列表 命令， 在收到文件下载
     // 在判断g_ex_file_cfg.upstate前推出 case,就会出现异常，所以要清空 respFlag

     if(!msg_VehicleParam)
     {
          ERROR("msg_VehicleParam is NULL");
          return -1;
     }

     g_ex_file_cfg.respFlag = 0;
     if(!msg_VehicleParam->exDataFileCfg.has_downFile){
         ERROR("error, exDataFileCfg have no downFile");
         return -1;
     }
     if(!msg_VehicleParam->exDataFileCfg.downFile.has_startAdd){
         ERROR("error, downFile have no startAdd");
         return -1;
     }
     if(!msg_VehicleParam->exDataFileCfg.downFile.has_size){
         ERROR("error, downFile have no size");
         return -1;
     }
     if(!msg_VehicleParam->exDataFileCfg.downFile.has_interval){
         g_ex_file_cfg.interval = 0;
     } else {
         g_ex_file_cfg.interval = msg_VehicleParam->exDataFileCfg.downFile.interval;
     }
    
     /*停止下载*/
     if(msg_VehicleParam->exDataFileCfg.downFile.action == VehicleParam_DownFileAction_Action_req_stop){
         EX_FILE_CFG_LOCK();
         g_ex_file_cfg.upstate = exData_up_Stop;
         EX_FILE_CFG_UNLOCK();
         DEBUG("user stop");
         return -1;
     }
    
     EX_FILE_CFG_LOCK();
     /*空闲，可以下载文件*/
     if(g_ex_file_cfg.upstate == exData_up_idle || g_ex_file_cfg.upstate == exData_up_Stop){
         g_ex_file_cfg.respFlag = exData_resp_OK;
         sprintf(g_ex_file_cfg.filePath, msg_VehicleParam->exDataFileCfg.downFile.filePath,
                 strlen(msg_VehicleParam->exDataFileCfg.downFile.filePath));
     }
     /*下载中，判断请求文件与下载文件是否相同*/
     else{
         /*请求文件与下载文件相同, 同一个文件重新请求下载*/
         if(!memcmp(g_ex_file_cfg.filePath, msg_VehicleParam->exDataFileCfg.downFile.filePath,
                 strlen(msg_VehicleParam->exDataFileCfg.downFile.filePath))){
             g_ex_file_cfg.respFlag = exData_resp_Repeat;
         }
         /*不相同，则返回忙碌*/
         else{
             g_ex_file_cfg.respFlag = exData_resp_Busy;
             EX_FILE_CFG_UNLOCK();
             return -1;
         }
     }
     INFOR("size :%d", msg_VehicleParam->exDataFileCfg.downFile.size);
     INFOR("respFlag:%d, filePath1:%s, filePath2:%s, %d, %d",
             g_ex_file_cfg.respFlag, g_ex_file_cfg.filePath,msg_VehicleParam->exDataFileCfg.downFile.filePath,
              strlen(g_ex_file_cfg.filePath), strlen(msg_VehicleParam->exDataFileCfg.downFile.filePath));
   
     g_ex_file_cfg.startAdd = msg_VehicleParam->exDataFileCfg.downFile.startAdd;
     g_ex_file_cfg.startAdd_refre_flag = 1;
     g_ex_file_cfg.downSize = msg_VehicleParam->exDataFileCfg.downFile.size;
     g_ex_file_cfg.type = msg_VehicleParam->exDataFileCfg.type;

     INFOR("filePath :%s",  g_ex_file_cfg.filePath);
     INFOR("downSize :%d",  g_ex_file_cfg.downSize);
     INFOR("interval :%d",  g_ex_file_cfg.interval);
     INFOR("startAdd: %d" , g_ex_file_cfg.startAdd);
     
     EX_FILE_CFG_UNLOCK();

     return 0;
}


/*扩展数据文件上传线程函数
 *
 * */
static void *exdata_fileUp_thread(void *argv)
{
    int ret = 0;
    int fd = -1;
    u16 buflen;
    char topic[128];
    int read_size = 0;
    u32 startAdd = 0;
    u8 errorcode = VehicleParam_DownExFileErrCode_DownExF_OK;
    uint8_t buf_veh[5120];   //测试最大发送长度为
    uint8_t buf_main[5120];  //测试最大发送长度为
    char filePath[128] = {0};
    int filesize = 0;
    int packcnt = 0;

    INFOR("exdata_fileUp_thread");
    gl20_t *gl20 = gl20_get_gl20();

    ExFileCfgInfo* ex_file_cfg = (ExFileCfgInfo*)argv;

    INFOR("filePath :%s", ex_file_cfg->filePath);
    INFOR("downSize :%d", ex_file_cfg->downSize);
    INFOR("interval :%d", ex_file_cfg->interval);
    INFOR("startAdd: %d" ,ex_file_cfg->startAdd);

    VehicleParam p_msg_VehicleParam = {0};
    MainParam p_msg_MainParam = {0};

    strncpy(filePath,ex_file_cfg->filePath, 128);

    INFOR("filePath :%s", filePath);
    filesize = file_size(filePath);

    if(filesize  < 0){
        ret = -1;
        ERROR("file not exist");
        errorcode = VehicleParam_DownExFileErrCode_DownExF_NoFile;
        goto exit0;
    }

    /*地址超范围*/
    if(ex_file_cfg->startAdd > filesize){
        ret = -1;
        ERROR("file over range");
        errorcode = VehicleParam_DownExFileErrCode_DownExF_RangeOver;
        goto exit0;
    }
    else{
        if( (fd = open(filePath, O_RDONLY | O_CREAT)) > 0)
        {
            INFOR("open filePath :%s, fd :%d", filePath,fd);
            if(lseek(fd, ex_file_cfg->startAdd , 0) < 0){
                ERROR("lseek error, %d, %d", ex_file_cfg->startAdd, ret);
                ret = -1;
                errorcode = VehicleParam_DownExFileErrCode_DownExF_SeekErr;
                goto exit0;
            }
        } else{
            ret = -1;
            ERROR("open error, %s, %x", filePath, fd);
            errorcode = VehicleParam_DownExFileErrCode_DownExF_OtherErr;
            goto exit0;
        }
    }

    //无需加锁，唯一改变处，不会在该线程运行时执行
    startAdd = ex_file_cfg->startAdd;
    while(startAdd < filesize){
        if(ex_file_cfg->startAdd_refre_flag){
            ex_file_cfg->startAdd_refre_flag = 0;
            startAdd = ex_file_cfg->startAdd;
        }
        EX_FILE_CFG_LOCK();

        if(ex_file_cfg->upstate == exData_up_idle)
        {
            ex_file_cfg->upstate = exData_up_ing;
        }
        else if(ex_file_cfg->upstate == exData_up_Stop) {
            DEBUG("User stop upload, %s", filePath);
            ex_file_cfg->upstate = exData_up_idle;
            EX_FILE_CFG_UNLOCK();
            goto exit0;
        }
        EX_FILE_CFG_UNLOCK();

        /*MQTT 未连接，无法发送*/
        if(!gl20->state.online){
            DEBUG("tsp20 offline");
            task_sleep(1000);
            continue;
        }
        /*初始化结构体msg_VehicleParam*/
        memset(&p_msg_VehicleParam, 0, sizeof(VehicleParam));
        /*文件大小赋值*/
        p_msg_VehicleParam.exDataFileCfg.downFile.size = filesize;
        /*exDataFileCfg downFile data*/
        if(fd > 0){
            if( lseek(fd, startAdd, 0) < 0){
                ERROR("lseek error, %d, %d", startAdd, ret);
                ret = -1;
                errorcode = VehicleParam_DownExFileErrCode_DownExF_SeekErr;
                goto exit0;
            }
            else{
                if(p_msg_VehicleParam.exDataFileCfg.downFile.data == NULL){
                    p_msg_VehicleParam.exDataFileCfg.downFile.data = malloc(PB_BYTES_ARRAY_T_ALLOCSIZE(g_ex_file_cfg.downSize));
                    if(p_msg_VehicleParam.exDataFileCfg.downFile.data == NULL){
                        ERROR("malloc g_ex_file_cfg downSize error");
                        goto exit0;
                    }
                }
                if( (read_size = exfile_read(fd, p_msg_VehicleParam.exDataFileCfg.downFile.data->bytes,ex_file_cfg->downSize)) > 0)
                {
                    if(read_size > 4096)
                    {
                        INFOR("read_size: %d", read_size);
                        task_sleep(100000);
                    }
                    p_msg_VehicleParam.exDataFileCfg.downFile.data->size = read_size + 1;
                    p_msg_VehicleParam.exDataFileCfg.downFile.data->bytes[read_size] =
                    bcc_check(p_msg_VehicleParam.exDataFileCfg.downFile.data->bytes, (u16)read_size);
                }
                else{
                    ERROR("read error, %d", read_size);
                    ret = -1;
                    errorcode = VehicleParam_DownExFileErrCode_DownExF_ReadErr;
                    goto break0;;
                }
            }
        }

        INFOR("startAdd :%d, downSize :%d,read_size :%d",startAdd, ex_file_cfg->downSize,read_size);

        /*CommandParam 命令的类型设置， 执行动作*/
        p_msg_VehicleParam.commandParam.commandType = VehicleParam_CommandType_EXECUTION_ACTION;
        /*CommandParam 服务ID设置, canid设置*/
        p_msg_VehicleParam.commandParam.has_serviceId = true;
        p_msg_VehicleParam.commandParam.serviceId = VehicleParam_ServiceId_UP_EX_FILE_TSM;
        /*exDataFileCfg 配置*/
        p_msg_VehicleParam.has_exDataFileCfg = true;
        p_msg_VehicleParam.exDataFileCfg.type = VehicleParam_DownExFileType_DownExFileT_DownFileResp;
        /*exDataFileCfg downFile 配置*/
        p_msg_VehicleParam.exDataFileCfg.has_downFile = true;
        p_msg_VehicleParam.exDataFileCfg.downFile.filePath = filePath;
        /*exDataFileCfg downFile startAdd配置*/
        p_msg_VehicleParam.exDataFileCfg.downFile.has_startAdd = true;
        p_msg_VehicleParam.exDataFileCfg.downFile.startAdd = startAdd;
        /*exDataFileCfg downFile size配置*/
        p_msg_VehicleParam.exDataFileCfg.downFile.has_size = true;
        /*exDataFileCfg downFile errorcode*/
        p_msg_VehicleParam.exDataFileCfg.downFile.has_errorcode = true;
        p_msg_VehicleParam.exDataFileCfg.downFile.errorcode = errorcode;
        /*exDataFileCfg downFile action*/
        p_msg_VehicleParam.exDataFileCfg.downFile.action = VehicleParam_DownFileAction_Action_trsm_data;

        if(gl20_pb_encode_vehicleparam(buf_veh, sizeof(buf_veh), &p_msg_VehicleParam))
        {
            ERROR("Encoding vehicleparam failed");
            goto break0;
        }
        gl20_pb_set_mainparam_basic(VehicleParamT, gl20->msg.sequenceId, &p_msg_MainParam);

        /*Main打包*/
        buflen = sizeof(buf_main);

        if(gl20_pb_encode(buf_veh, buf_main, &buflen, &p_msg_MainParam)){
            ERROR("main encode error");
            goto break0;
        }

        INFOR("excan_file_upload: (%d),report packcnt: %d",buflen,packcnt);
	    DDUMP("EXCAN_FILE_UPLOAD>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", buf_main, buflen);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");

        /*mqtt发布*/
        gl20_prot_t *prot = gl20_get_prot_ptr();
        sprintf(topic, ExDataLocalUp_Tbox, prot->vin);
        if(gl20_Mqtt_Publish(topic, buf_main, buflen, 0,0)){
            goto break0;
        }
        startAdd += read_size;
        packcnt++;
        if(ret){
            ERROR("ret error:%d", ret);
            /*动态空间释放*/
            release_ptr(p_msg_VehicleParam.exDataFileCfg.downFile.data);
			p_msg_VehicleParam.exDataFileCfg.downFile.data = NULL;
            goto exit0;
        }
        break0:
        /*动态空间释放*/
        release_ptr(p_msg_VehicleParam.exDataFileCfg.downFile.data);
        task_sleep(g_ex_file_cfg.interval);
    }
    INFOR("upload finish:%d",startAdd);

exit0:
    if(fd > 0){ close(fd);}
    EX_FILE_CFG_LOCK();
    memset(ex_file_cfg->filePath, 0, sizeof(ex_file_cfg->filePath));
    ex_file_cfg->upstate = exData_up_idle;
    EX_FILE_CFG_UNLOCK();
    return NULL;    
}



/*
 * name: 判断是否有文件需要压缩
 * return:
 *      <0 错误,未找到文件
 *      =0 成功找到文件
 *
 * */
static char check_zip_file(char* file_name)
{
    char ret = -1;
    struct stat exstat;
    DIR *dir_fd;
    struct dirent *t_qdirent;
    char fname[128] = {0};
    char zip_path[128] = {0};
    char zip_name[64] = {0};
    u16  timeouts = 0;

    /*检查文件夹路径*/
    EX_DIR_LOCK();
    if(!dir_exists(RT_EX_CACHE_PATH))
    {
        EX_DIR_UNLOCK();
        return -1;
    }
   
    //打开目录，获取句柄
    dir_fd = opendir(RT_EX_CACHE_PATH);
    if(!dir_fd){
        ERROR("Fail to open dir");
        EX_DIR_UNLOCK();
        return -1;
    }
    chdir(RT_EX_CACHE_PATH);

    //寻找目录下文件
    timeouts = 200;
    while(timeouts--)
    {
        //读取目录信息
        t_qdirent = readdir(dir_fd);

        //判断目录信息，无结果则读取完目录
        if(!t_qdirent) break;

        //判断文件信息是否存在
        if(stat(t_qdirent->d_name, &exstat) < 0) break;

        /*type为8 表示常规文件*/
        if(t_qdirent->d_type == DT_REG){
            /*文件格式检测*/
            if(!strstr(t_qdirent->d_name, ".")){
                continue;
            }

            /*判断文件后缀是否为asc, 如果非asc文件，直接跳过*/
            if(memcmp(strstr(t_qdirent->d_name, "."), ".asc", 4)) {
                continue;
            }

            if((strstr(t_qdirent->d_name, ".") - t_qdirent->d_name + strlen(t_qdirent->d_name)) %
                strlen(t_qdirent->d_name) + 4 !=  strlen(t_qdirent->d_name)){
                continue;
            }

            /*判断文件名是否为当前正在写入的文件名，不相同处理*/
            strncpy(fname,get_excan_file_name(),sizeof(fname)-1);
 
            if(memcmp(t_qdirent->d_name, fname, strlen(t_qdirent->d_name))){
                /*文件如果为空或者超大,直接删除*/
                if((exstat.st_size == 0) ||(exstat.st_size >= RtExDataMaxSize + RtExDataSyncSize)) {
                    file_delete(t_qdirent->d_name);
					ERROR("<<<<<file_delete_d_name:%s>>>>>",t_qdirent->d_name);
                    continue;
                }
                
                /*检查文件是否已压缩*/
                sscanf(t_qdirent->d_name,"%14s[0~9]",zip_name);
                sprintf(zip_path, "%s%s.zip", RT_EX_ZIP_PATH,zip_name);
                if(file_exist(zip_path) && file_size(zip_path)) 
                {    
                    DEBUG(">>>>>zip_path:%s, size:%d",zip_path,file_size(zip_path));      
                    continue;
                }
                else 
                {
                    ERROR(">>>>>zip_path:%s not exist!!!",zip_path);      
                }
                memcpy(file_name, t_qdirent->d_name, strlen(t_qdirent->d_name));
                DEBUG("<<<<<file_name:%s, d_name:%s>>>>>", file_name,t_qdirent->d_name);
                ret = 0;
                break;
            }
        }
    }
    closedir(dir_fd);
    EX_DIR_UNLOCK();
    return ret;
}



static int excan_zip_file(char *file_name)
{
    FILE *tarFd;
    gzFile gzFd;
    char zbuf[64 * 1024];
    size_t read_len;
    char tar_name[64];
    char filepath[256];
    char zip_path[256];

    if (NULL == file_name || strlen(file_name) >= 64)
    {
        ERROR("file_name error");
        return -1;
    }

    /*打开路径*/
    sprintf(filepath, "%s%s", RT_EX_CACHE_PATH, file_name);
    INFOR("########filepath : %s", filepath);

    tarFd = fopen(filepath, "rb");
    if (tarFd == NULL)
    {
        ERROR("Fail to open tar file [%s],error:%s", filepath, strerror(errno));
        return -2;
    }

    /*创建文件夹路径*/
    if(!dir_exists(RT_EX_ZIP_PATH))
    {
        if (dir_make_path(RT_EX_ZIP_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false))
        {
            ERROR("Fail to create dir:%s", RT_EX_ZIP_PATH);
			fclose(tarFd);
            return -3;
        }
    }
    
    /*文件夹超出范围*/
    if(dir_get_size(RT_EX_ZIP_PATH) >= ExFileMaxSize)
    {
        ERROR("dir_size over", RT_EX_ZIP_PATH);
        dir_remove_path(RT_EX_ZIP_PATH);
		fclose(tarFd);
        return -4;
    }

    /*写入压缩文件路径*/
    memset(zip_path, 0, sizeof(zip_path));
    memset(tar_name, 0, sizeof(tar_name));
    sscanf(file_name,"%14s[0~9]",tar_name);
    sprintf(zip_path, "%s%s.zip", RT_EX_ZIP_PATH,tar_name);

    gzFd = gzopen(zip_path, "wb");
    if (gzFd == NULL)
    {
        fclose(tarFd);
        ERROR("gzopen error\n");
        return -5;
    }
    
    INFOR("zip_path [%s],error:%s", zip_path, strerror(errno));
    while ((read_len = fread(zbuf, 1, sizeof(zbuf), tarFd)) > 0)
    {
        gzwrite(gzFd, zbuf, read_len);
    }

    gzclose(gzFd);
    fclose(tarFd);
    return 0;
}


/*扩展数据文件打包线程函数
 *
 * */
static void *exdata_file_zip_thread(void* argv)
{
    char fname[256] = {0};
    char* file = (char*)argv;

    /*清空文件名*/
    memset(fname, 0, sizeof(fname));
    strcpy(fname,file);
    INFOR("########zip file name: %s", fname);

    /*压缩asc文件为zip文件*/
    EX_FILE_GZ_LOCK();
    g_ex_file_cfg.zipstate = exData_zip_ing;
    excan_zip_file(fname);
    g_ex_file_cfg.zipstate = exData_zip_idle;
    EX_FILE_GZ_UNLOCK();
    return NULL;
}

/*
 *  文件压缩
 * */
static int exfile_zip(char *file_name)
{
    pthread_attr_t ta;
    pthread_t tid;

    if(!file_name || strlen(file_name) >= 64)
    {
        ERROR("file_path is error %s");
        return -1;
    }

    EX_FILE_GZ_LOCK();
    if(g_ex_file_cfg.zipstate != exData_zip_idle)
    {
        EX_FILE_GZ_UNLOCK();
        return -1;
    }
    EX_FILE_GZ_UNLOCK();

    memset(zip_file_name, 0, sizeof(zip_file_name));
    strcpy(zip_file_name,file_name);
    INFOR("########zip_file_name: %s", zip_file_name);

    /* create pthead */
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    if(pthread_create(&tid, &ta, exdata_file_zip_thread,(void *)zip_file_name) < 0)
    {
        ERROR("creating exdata_filegz_thread fail");
        return -1;
    }
    
    EX_FILE_GZ_LOCK();
    g_ex_file_cfg.zipstate = exData_zip_ing;
    EX_FILE_GZ_UNLOCK();

    INFOR("create exdata_filegz_thread success"); 
    return 0;
}


/*
 *  文件压缩
 * */
int exfile_zip_proc(void)
{
    int ret = 0;
    char fname[128] = {0};

    if(check_zip_file(fname))   /*检查是否有文件需要压缩*/
    {
       return ret;
    }

    ret = exfile_zip(fname);

    return ret;
}

/*
 *  文件上传
 * */
static int fileUpload(ExFileCfgInfo *t_ex_file_cfg)
{
    pthread_attr_t ta;
    pthread_t tid;
    
    /* create pthead */
    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    INFOR("filePath :%s",  t_ex_file_cfg->filePath);
    INFOR("downSize :%d",  t_ex_file_cfg->downSize);
    INFOR("interval :%d",  t_ex_file_cfg->interval);
    INFOR("startAdd: %d" , t_ex_file_cfg->startAdd);

    if(t_ex_file_cfg->upstate != exData_up_idle)
    {
        ERROR("exdata_fileUp is uploading!!!");
        return -1;
    }
    
    if (pthread_create(&tid, &ta, exdata_fileUp_thread,(void *)t_ex_file_cfg) < 0)
    {
        ERROR("creating exdata_fileUp_thread fail");
        return -1;
    }

    INFOR("create exdata_fileUp_thread success"); 
    return 0;
}



/*
 *  返回本地扩展数据文件查询回复
 * */
int locExFile_cfgResp(gl20_t *gl20)
{
    //判断回复标志，是否需要回复
    if(!g_ex_file_cfg.respFlag)
        return 0;

    //清空回复标志
    switch (g_ex_file_cfg.type) {
        case VehicleParam_DownExFileType_DownExFileT_List:
            if(listDir_send(g_ex_file_cfg, gl20)){
                ERROR("====list dir error====");
                break;
            } else{

            }
            break;

        case VehicleParam_DownExFileType_DownExFileT_DownFile:
            if(g_ex_file_cfg.respFlag == exData_resp_OK){
                if(fileUpload(&g_ex_file_cfg)){
                }
            }
            /*忙碌中*/
            else if (g_ex_file_cfg.respFlag == exData_resp_Busy){
                exData_fileUp_Resp(g_ex_file_cfg, gl20, VehicleParam_DownExFileErrCode_DownExF_Downing);
            } else {

            }

            break;
    }
    g_ex_file_cfg.respFlag = 0;
    return 0;
}




/* set suspend shell CMD */
static int
shcmd_excan_file_upload(unsigned argc, const char **argv)
{
     char file_name[64] = {0};
        
     if (argc != 1)
     {
         sh_print(" usage: file_name\r\n");
         return -1;
     }
     
     if (strlen(argv[0]) > 64)
     {
         sh_print(" error:file_name len over 64\r\n");
         return -1;
     }
     
     /*文件名*/
     if(1 != sscanf(argv[0], "%63s", file_name))
     {
         sh_print(" test: file_name error\r\n");
         return -1;
     }
     
     sh_print("file_upload %s \n",file_name);

     g_ex_file_cfg.startAdd = 0;
     g_ex_file_cfg.downSize = 4000;
     g_ex_file_cfg.interval = 25;

     sprintf(g_ex_file_cfg.filePath, "%s%s", RT_EX_ZIP_PATH, file_name);

     sh_print("downSize:%d\n",g_ex_file_cfg.downSize);
     sh_print("interval:%d\n",g_ex_file_cfg.interval);

     fileUpload(&g_ex_file_cfg);
     sh_print("excan_file_upload\n");
     sh_leave(0);
}
DECLARE_SHCMD(excan_file_upload,
        "excan_file upload",
        "Usage:file upload\n"
        "<gl20 file upload\n");

/* excan_file_dump shell CMD */


static int
shcmd_excan_file_dump(unsigned argc, const char **argv)
{
     sh_print("excan_file_dump1\n");
     listDir_dump();
     sh_print("excan_file_dump2\n");
     sh_leave(0);
}
DECLARE_SHCMD(excan_file_dump,
        "excan_file list",
        "Usage:list\n"
        "<gl20 excan list\n");

/* excan_file_zip shell CMD */
static int
shcmd_excan_file_zip(unsigned argc, const char **argv)
{
     sh_print("excan_file_zip1\n");

     char file_name[64] = {0};
        
     if (argc != 1)
     {
         sh_print(" usage: file_name\r\n");
         return -1;
     }
     
     if (strlen(argv[0]) > 64)
     {
         sh_print(" error:file_name len over 64\r\n");
         return -1;
     }
     
     /*文件名*/
     if(1 != sscanf(argv[0], "%63s", file_name))
     {
         sh_print(" test: file_name error\r\n");
         return -1;
     }
     sh_print("excan_file_zip %s \n",file_name);
     exfile_zip(file_name);
     sh_leave(0);
}
DECLARE_SHCMD(excan_file_zip,
        "file_zip",
        "Usage:file_zip\n"
        "<gl20 file_zip\n");


