//mpu/app/interface/pki/pki.c
#include "./ioTSecuSrv/include/cryptoBoxie.h"
#include "./ioTSecuSrv/include/ioTSecuSrv_check_self.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "pki.h"
//mpu/include/dev_api.h
#include "../../../include/dev_api.h"
//mpu/include/timer.h
#include "../../../include/timer.h"
//mpu/include/foton_api.h
#include "../../../include/foton_api.h"
//mpu/include/dir.h
#include "../../../include/dir.h"
//mpu/include/log.h
#include "../../../include/log.h"
//mpu/include/file.h
#include "../../../include/file.h"

void ioTSecuSrv_free(void* buf)
{
	szitrus_free(buf);
}

int ioTSecuSrv_certPass(const char* pre,int len,char** buf,int* plen)
{
	return szitrus_certPass(pre,len,buf,plen);
}

int ioTSecuSrv_Is_start(void)
{
	return szitrus_check_run();
}

int ioTSecuSrv_version(char* ver)
{
	int vlen = 20;
	if (0 == szitrus_getVersion(&ver,&vlen)){
		printf("get version %s\r\n",ver);
		return 0;
	}
	return 1;
}

int ioTSecuSrv_get_cert_info(char* info)
{
	int len = 1024;

	if (0 == szitrus_certParse(&info,&len)){
		printf("get cert info success !!\r\n");
		return len;
	}
	return 0;
}

int ioTSecuSrv_certStatus(void)
{
	return szitrus_certStatus();
}

int ioTSecuSrv_update_cert(void)
{
	return szitrus_did();
}

/* 同步所有配置参数 */
int ioTSecuSrv_sync_para(char *tbox_id, char *vin, char *uin, char *imei,
							 char *CMS_tsp_addr, unsigned short CMS_port,
							 char *private_prePasswd)
{
	PFX pfx = {0};
	DEVICE dev = {0};
	DST dm = {0};
	POLICY plc = {0};	
	X509_EXT x509ext[4] = 
	{
		{.ext = "TYPE:0x01",.index = 1},
		{.ext = "CAR:M4",.index = 2},
		{.ext = "USE:0x14",.index = 3},
		{.ext = "NO:01",.index = 4}
	};	

	PARAM param = {0};

	if (ioTSecuSrv_Is_start()) 
	{
		printf("ioTSecuSrv is not ready");
		return -1;
	}
	
	/* 设置证书与证书链存储位置 */
	pfx.location = CLIENT_CERT_PATH;
	pfx.keyLocation = CLIENT_CER_KEY_PATH;
	pfx.chipLocation = CA_CERT_PATH;
	pfx.prepassword = private_prePasswd;
	pfx.ext = x509ext;
	pfx.ext_size = 4;
	
	/* 设置设备信息 */
	dev.sn = tbox_id;
	dev.vin = vin;
	//dev.uin = uin;
	dev.imei = imei;
	
	/* 申请证书地址 */
	dm.domain = CMS_tsp_addr;
	dm.port = CMS_port;	
	
	/* 设置证书检测周期 */
	cert_set_check_period(plc);
	
	/* 设置成员关系 */
	param.pfx = &pfx;
	param.dst= &dm;
	param.dev= &dev;
	param.plc= &plc;
	param.type= ioTSecuSrv_TYPE;

	return szitrus_sync(&param);
}


/* 设置设备信息 */
int ioTSecuSrv_sync_device(char *tbox_id, char *vin, char *uin, char *imei)
{
	DEVICE dev = {0};

	dev.sn = tbox_id;
	dev.vin = vin;
	dev.uin = uin;
	dev.imei = imei;
	return szitrus_sync_device(&dev);
}

/* 设置申请证书地址 */
int ioTSecuSrv_set_cert_tsp_addr(char *addr, unsigned short port)
{
	DST dm = {0};

	dm.domain = addr;
	dm.port = port;	
	return szitrus_sync_domain(&dm);
}



/* 签名方式可选PKCS7#Detach|PKCS1#Nopadding|PKCS1#Padding */
int ioTsecuSrv_signature(char *pkcs_type, char *charset,
						 char *input, int ilen,
						 char *output, int *olen)
{
	int ret = 0;
	char* signbuf = NULL;

	ret = szitrus_signature(pkcs_type, input, ilen, charset, &signbuf,olen);
	if (ret == 0)
	{
		memcpy(output, signbuf, *olen);
	}
	else
	{
		*olen = 0;
	}

	ioTSecuSrv_free(signbuf);
	return ret;
}

int ioTsecuSrv_verify(char *pkcs_type, char *charset,
						 char *signData, int signlen,
						 char *rawdata, int *rawdatalen)
{
	int ret = 0;
	char *encoded = NULL;
    int enlen = 0;

	ret = szitrus_verify(pkcs_type, signData, signlen, 
            	            &rawdata, rawdatalen,charset, &encoded, &enlen);

	ioTSecuSrv_free(encoded);
	return ret;
}
#if FOTON_FIRMWARE_AMT
/** "
 * @brief Copy source file to destination file
 * @file pki.c
 * @param[in] const char *src
 * @param[in] const char *dst
 * @return 0
 * @note
 * @date 2023-12-26 16:39:58
 * @version
 * V1.0.0 add function annotation
*/
int ioTsecuSrv_file_copy(const char *src, const char *dst){
    /*
    * F_OK：测试文件是否存在。
    * R_OK：测试读取权限。
    * W_OK：测试写入权限。
    * X_OK：测试执行（如果文件是一个程序）权限
    * */
    if( 0 == access(src, F_OK) && 0 != access(dst, F_OK)){
        log_o(LOG_PKI,"start copy %s to %s", src, dst);
        file_copy(src, dst);
    }
    else{
        log_i(LOG_PKI,"src file %s state %d, target file %s state %d", src, access(src, F_OK), dst, access(dst, F_OK));
    }
    return 0;
}

/** "
 * @brief Detect both source and target files simultaneously.
 * If one does not exist, restore the other to its previous state.
 * If both are deleted at the same time, it does not exist
 * @file pki.c
 * @param[in] const char *src
 * @param[in] const char *dst
 * @return 0
 * @note
 * @date 2023-12-26 16:40:42
 * @version
 * V1.0.0 add function annotation
*/
int ioTsecuSrv_file_sync(const char *src, const char *dst){
    //emmc file don't exist
    if( 0 == access(src, F_OK) && 0 != access(dst, F_OK) ){
        log_o(LOG_PKI,"start copy %s to %s", src, dst);
        log_o(LOG_PKI,"src file %s state %d, target file %s state %d", src, access(src, F_OK), dst, access(dst, F_OK));
        file_copy(src, dst);
    }
    //usrdata file don't exist
    else if(0 != access(src, F_OK) && 0 == access(dst, F_OK) ){
        log_o(LOG_PKI,"start copy %s to %s", dst, src);
        log_o(LOG_PKI,"src file %s state %d, target file %s state %d", src, access(src, F_OK), dst, access(dst, F_OK));
        file_copy(dst, src);
    }
    else{
        log_i(LOG_PKI,"src file %s state %d, target file %s state %d", src, access(src, F_OK), dst, access(dst, F_OK));
    }
    return 0;
}

/** "
 * @brief
 * @file pki.c
 * @param[in] const char *src
 * @param[in] const char *dst
 * @return 1 is exits, 0 is not exist
 * @note
 * @date 2023-12-27 10:17:46
 * @version
 * V1.0.0 add function annotation
*/
int ioTsecuSrv_file_is_exist(const char *src, const char *dst){
    /*
    * F_OK：测试文件是否存在。
    * R_OK：测试读取权限。
    * W_OK：测试写入权限。
    * X_OK：测试执行（如果文件是一个程序）权限
    * */
    if( 0 == access(src, F_OK) && 0 == access(dst, F_OK)){
        log_i(LOG_PKI,"file exist" );
        return 1;
    }
    else{
        log_i(LOG_PKI,"file does not exist");
    }
    return 0;
}

/** "
 * @brief
 * @file pki.c
 * @authors yangqi
 * @param[in] void
 * @return less than0 is error, =0 is different, >0 is same
 * @note Error occurred when it is less than 0, no comparison was made
 * @date 2023-12-26 20:02:15
 * @version
 * V1.0.0 add function annotation
*/
int ioTsecuSrv_file_compare(const char *path1, const char *path2) {
    long size1 = 0;
    long size2 = 0;
    unsigned char *content1 = NULL;
    unsigned char *content2 = NULL;
            FILE *file1 = fopen(path1, "rb");
    if (file1 == NULL) {
        log_e(LOG_PKI, "Failed to open file1 %s", path1);
        return -1;
    }

    FILE *file2 = fopen(path2, "rb");
    if (file2 == NULL) {
        log_e(LOG_PKI,"Failed to open file2 %s", path2);
        fclose(file1);
        return -2;
    }

    // 获取文件大小
    fseek(file1, 0, SEEK_END);
    size1 = ftell(file1);
    fseek(file1, 0, SEEK_SET);

    fseek(file2, 0, SEEK_END);
    size2 = ftell(file2);
    fseek(file2, 0, SEEK_SET);

    if(size1 > 1024*1024 || size2 > 1024*1024){
        log_e(LOG_PKI, "Files is too lager. %ld--%ld\n", size1, size2);
        fclose(file1);
        fclose(file2);
        return -3;
    }

    if (size1 != size2) {
        log_o(LOG_PKI, "Files have different sizes. %ld--%ld\n", size1, size2);
        fclose(file1);
        fclose(file2);
        return 0;
    }

    // 分配内存并读取文件内容
    content1 = (unsigned char *)malloc(size1);
    if (content1 == NULL) {
        log_e(LOG_PKI,"Failed to allocate memory for file1 content,size %ld", size1);
        fclose(file1);
        fclose(file2);
        return -4;
    }
    fread(content1, 1, size1, file1);

    content2 = (unsigned char *)malloc(size2);
    if (content2 == NULL) {
        log_e(LOG_PKI,"Failed to allocate memory for file2 content,size %ld", size2);
        free(content1);
        fclose(file1);
        fclose(file2);
        return -5;
    }
    fread(content2, 1, size2, file2);

    // 比较文件内容
    int same_content = (memcmp(content1, content2, size1) == 0);

    free(content1);
    free(content2);
    fclose(file1);
    fclose(file2);

    if (same_content) {
        log_o(LOG_PKI,"The two files have identical content.\n");
    } else {
        log_o(LOG_PKI,"The two files have different content.\n");
    }

    return same_content;
}

/** "
 * @brief Backup file validity check
 * @file pki.c
 * @authors yangqi
 * @param[in] void
 * @return void
 * @note
 * @date 2023-12-27 10:24:22
 * @version
 * V1.0.0 add function annotation
*/
int ioTsecuSrv_file_validity_check(void){
    int ret = 0;
    log_e(LOG_PKI, "Backup file validity check");
    if(ioTsecuSrv_file_is_exist(CLIENT_CERT_PATH,          SYNC_CLIENT_CERT_PATH) ){
        ret = ioTsecuSrv_file_compare(CLIENT_CERT_PATH,          SYNC_CLIENT_CERT_PATH);
        if(0 == ret){
            log_o(LOG_PKI, "delete file %s", SYNC_CLIENT_CERT_PATH);
            file_delete(SYNC_CLIENT_CERT_PATH);
        }
        else if(ret > 0){
            log_o(LOG_PKI, "file %s is same", SYNC_CLIENT_CERT_PATH);
        }
        else{
            log_e(LOG_PKI, "file %s compare error", SYNC_CLIENT_CERT_PATH);
        }
    }

    if(ioTsecuSrv_file_is_exist(CLIENT_CER_KEY_PATH,       SYNC_CLIENT_CER_KEY_PATH) ){
        ret = ioTsecuSrv_file_compare(CLIENT_CER_KEY_PATH,       SYNC_CLIENT_CER_KEY_PATH);
        if(0 == ret){
            log_o(LOG_PKI, "delete file %s", SYNC_CLIENT_CER_KEY_PATH);
            file_delete(SYNC_CLIENT_CER_KEY_PATH);
        }
        else if(ret > 0){
            log_o(LOG_PKI, "file %s is same", SYNC_CLIENT_CER_KEY_PATH);
        }
        else{
            log_e(LOG_PKI, "file %s compare error", SYNC_CLIENT_CER_KEY_PATH);
        }
    }

    if(ioTsecuSrv_file_is_exist(CA_CERT_PATH,              SYNC_CA_CERT_PATH) ){
        ret = ioTsecuSrv_file_compare(CA_CERT_PATH,              SYNC_CA_CERT_PATH);
        if(0 == ret){
            log_o(LOG_PKI, "delete file %s", SYNC_CA_CERT_PATH);
            file_delete(SYNC_CA_CERT_PATH);
        }
        else if(ret > 0){
            log_o(LOG_PKI, "file %s is same", SYNC_CA_CERT_PATH);
        }
        else{
            log_e(LOG_PKI, "file %s compare error", SYNC_CA_CERT_PATH);
        }
    }

    if(ioTsecuSrv_file_is_exist(CLIENT_CER_ENC_PATH,       SYNC_CLIENT_CER_ENC_PATH) ){
        ret = ioTsecuSrv_file_compare(CLIENT_CER_ENC_PATH,       SYNC_CLIENT_CER_ENC_PATH);
        if(0 == ret){
            log_o(LOG_PKI, "delete file %s", SYNC_CLIENT_CER_ENC_PATH);
            file_delete(SYNC_CLIENT_CER_ENC_PATH);
        }
        else if(ret > 0){
            log_o(LOG_PKI, "file %s is same", SYNC_CLIENT_CER_ENC_PATH);
        }
        else{
            log_e(LOG_PKI, "file %s compare error", SYNC_CLIENT_CER_ENC_PATH);
        }
    }

    if(ioTsecuSrv_file_is_exist(CLIENT_CERKEY_ENC_PATH,    SYNC_CLIENT_CERKEY_ENC_PATH) ){
        ret = ioTsecuSrv_file_compare(CLIENT_CERKEY_ENC_PATH,    SYNC_CLIENT_CERKEY_ENC_PATH);
        if(0 == ret){
            log_o(LOG_PKI, "delete file %s", SYNC_CLIENT_CERKEY_ENC_PATH);
            file_delete(SYNC_CLIENT_CERKEY_ENC_PATH);
        }
        else if(ret > 0){
            log_o(LOG_PKI, "file %s is same", SYNC_CLIENT_CERKEY_ENC_PATH);
        }
        else{
            log_e(LOG_PKI, "file %s compare error", SYNC_CLIENT_CERKEY_ENC_PATH);
        }
    }
    return 0;
}

/** "
 * @brief Certificate backup
 * @file pki.c
 * @param[in] void
 * @return 0 is ok ,other is error
 * @note
 * @date 2023-12-26 16:50:02
 * @version
 * V1.0.0 add function annotation
*/
int ioTsecuSrv_file_backup(ft_stat_t *state){
    static uint64_t sync_time = 0;
    static uint64_t print_time = 0;
    static uint64_t compare_time = 0;
    static uint64_t print_time_2 = 0;
    int ret = 0;
    //Backup every 10 seconds
    if(0 == sync_time || (tm_get_time() - sync_time > SYNC_TIME) ){
        sync_time = tm_get_time();
        //Check the EMMC status
        if(DIAG_EMMC_OK != get_emmc_status()){
            if(0 == print_time || (tm_get_time() - print_time > 30*1000) ){
                print_time = tm_get_time();
                log_e(LOG_PKI,"emmc error, Backup file failed");
            }
            return 1;
        }

        //Connect to the platform
        if(state->online > 0){
            //Backup directory detection
            if(false == dir_exists(SYNC_PATH)){
                /*
                 * S_IRUSR：用户（文件所有者）具有读取权限（0400 in octal）。
                 * S_IWUSR：用户（文件所有者）具有写入权限（0200 in octal）。
                 * S_IXUSR：用户（文件所有者）具有执行权限（0100 in octal）。*/
                //ret = dir_make(SYNC_PATH, S_IRUSR | S_IWUSR | S_IXUSR);
                ret = dir_make_path(SYNC_PATH, S_IRUSR | S_IWUSR | S_IXUSR, false);
                if(0 != ret){
                    log_e(LOG_PKI,"make dir error %s", SYNC_PATH);
                    return 2;
                }
                else{
                    log_o(LOG_PKI,"make dir success %s", SYNC_PATH);
                }
            }

            //Backup file detection, connect to platform, copy directly if The backup file does not exist
            if(true == dir_exists(SYNC_PATH)){
                ioTsecuSrv_file_copy(CLIENT_CERT_PATH,          SYNC_CLIENT_CERT_PATH);
                ioTsecuSrv_file_copy(CLIENT_CER_KEY_PATH,       SYNC_CLIENT_CER_KEY_PATH);
                ioTsecuSrv_file_copy(CA_CERT_PATH,              SYNC_CA_CERT_PATH);
                ioTsecuSrv_file_copy(CLIENT_CER_ENC_PATH,       SYNC_CLIENT_CER_ENC_PATH);
                ioTsecuSrv_file_copy(CLIENT_CERKEY_ENC_PATH,    SYNC_CLIENT_CERKEY_ENC_PATH);
            }

            //When connecting to the platform, check the validity of backup files
            if(compare_time == 0 || (tm_get_time() - compare_time > CompareTime)){
                compare_time = tm_get_time();
                log_o(LOG_PKI,"start check pki file");
                ioTsecuSrv_file_validity_check();
            }
            else{
                if(print_time_2 == 0 || (tm_get_time() - print_time_2 > 30*1000) ){
                    print_time_2 = tm_get_time();
                    log_i(LOG_PKI,"compare time %lld,current time %lld, interval time %lld", \
                        compare_time, tm_get_time(), tm_get_time() - compare_time);
                }
            }
        }
        else{
            log_i(LOG_PKI,"offline, Backup file failed");
            //return 3;
        }

        if(dir_exists(SYNC_PATH)){
            //Mutual backup of files
            ioTsecuSrv_file_sync(CLIENT_CERT_PATH,          SYNC_CLIENT_CERT_PATH);
            ioTsecuSrv_file_sync(CLIENT_CER_KEY_PATH,       SYNC_CLIENT_CER_KEY_PATH);
            ioTsecuSrv_file_sync(CA_CERT_PATH,              SYNC_CA_CERT_PATH);
            ioTsecuSrv_file_sync(CLIENT_CER_ENC_PATH,       SYNC_CLIENT_CER_ENC_PATH);
            ioTsecuSrv_file_sync(CLIENT_CERKEY_ENC_PATH,    SYNC_CLIENT_CERKEY_ENC_PATH);
        }
    }
    return 0;
}
#endif