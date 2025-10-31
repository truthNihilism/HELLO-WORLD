#ifndef __G6_SE_API_H__
#define __G6_SE_API_H__



// #include "xdsm3275_se/include/g6_se_xdsm3275.h"

// #include "vse_se/include/g6_se_vse.h"

// #include "ciu98_se/include/g6_se_ciu98.h"


#define SE_DEFAULT       0
#define SE_XDSM3275      1
#define SE_VECENT_V1901  2
#define SE_CIU98         3


#define    XDSM3275_SE_NAME  "XDSM3275"
#define    VECENT_V1901_SE_NAME  "CIU98M25"
#define    CIU98_SE_NAME  "CIU98M25"


typedef enum _SE_STATUS{
    SE_INIT_SUCCESS = 0,    
    SE_INIT_ERROR,
}SE_STATUS;

#define SEID_LEN  (16)

#define SE_PUBKEY_ID    0x1B
#define SE_PRIKEY_ID    (SE_PUBKEY_ID + 0x01)

typedef struct _G6_SE_INFO
{
    unsigned char seid[128];
    unsigned int  seid_len;
    unsigned char sm2_pubkey[64];
    unsigned int  sm2_pubkey_len;
    unsigned char sm2_za[32];
    unsigned int  sm2_za_len;
    unsigned char se_ver[32];
    unsigned int  se_ver_len;
    SE_STATUS     status;
    unsigned char se_code;
} G6_SE_INFO;


/**
 * 断开和SE的连接
 * 返回值： 0：成功； 非0：失败
 */
int inst_se_disc(void);

/**
 * 硬件复位SE
 * 返回值： 0：成功； 非0：失败
 */
int inst_se_reset(void);

/**
 * 获取SE硬件版本及SDK版本
 * 返回值： 0：成功； 非0：失败
 * @param [out]ver：             存储版本信息
 * @param [out]p_ver_len：       存储版本信息长度
 */
int inst_se_ver_get(unsigned char *ver, unsigned int *p_ver_len);

/**
 * 设置SE ID，使用默认的通道认证密钥
 * 返回值： 0：成功； 非0：失败
 * @param [in]seid：             SE ID(16 bits)
 * @param [in]seid_len：         SE ID长度
 */
int inst_se_id_set(unsigned char *seid, unsigned int seid_len);

/**
 * 获取SE ID
 * 返回值： 0：成功； 非0：失败
 * @param [out]seid：            存储SE ID返回值
 * @param [out]p_seid_len：      存储SE ID长度
 */
int inst_se_id_get(unsigned char *seid, unsigned int *p_seid_len);

/**
 * 生成SM2密钥对，使用默认的通道认证密钥
 * 返回值： 0：成功； 非0：失败
 * @param [in]pub_kid：          指定SM2公钥ID，私钥ID为pub_kid+1
 * @param [out]pub_key：         存储SM2公钥值
 * @param [out]p_pubkey_len：    存储SM2公钥长度
 */
int inst_se_sm2_key_gen(unsigned char pub_kid, unsigned char *pub_key, unsigned int *p_pubkey_len);

/**
 * 获取SM2公钥值
 * 返回值： 0：成功； 非0：失败
 * @param [in]pub_kid：          SM2公钥ID
 * @param [out]pub_key：         存储SM2公钥值
 * @param [out]p_pubkey_len：    存储SM2公钥长度
 */
int inst_se_sm2_pubkey_get(unsigned char pub_kid, unsigned char *pub_key, unsigned int *p_pubkey_len);

/**
 * 获取SM2签名时所需ZA值
 * 返回值： 0：成功； 非0：失败
 * @param [in]pub_kid：          SM2公钥ID
 * @param [in]uid：              用户ID
 * @param [in]uid_len：          用户ID长度
 * @param [out]za：              存储ZA值
 * @param [out]p_za_len：        存储ZA长度
 */
int inst_se_sm2_za_get(unsigned char pub_kid, 
                     unsigned char *pub_key, unsigned int p_pubkey_len,
                     unsigned char *uid, unsigned int uid_len, 
                     unsigned char *za, unsigned int *p_za_len);


/**
 * 使用SM2验签（带ZA值，实际待验签数据为：za || data）
 * 返回值： 0：成功； 非0：失败
 * @param [in]pri_kid：          SM2公钥ID
 * @param [in]za：               ZA值
 * @param [in]za_len：           ZA长度
 * @param [in]data：             原始数据
 * @param [in]data_len：         原始数据长度
 * @param [in]sign_data：        签名值
 * @param [in]signdata_len：     签名值长度
 */
int inst_se_sm2_verify_with_za(unsigned char pub_kid, unsigned char *za, unsigned int za_len, 
                             unsigned char *data, unsigned int data_len, 
                             unsigned char *sign_data, unsigned int signdata_len,unsigned char *seid);

/**
 * 更新通道认证密钥（谨慎使用）
 * 返回值： 0：成功； 非0：失败
 * @param [in]enckey：           原ENC密钥
 * @param [in]mackey：           原MAC密钥
 * @param [in]dekkey：           原DEK密钥
 * @param [in]new_enckey：       新ENC密钥
 * @param [in]new_mackey：       新MAC密钥
 * @param [in]new_dekkey：       新DEK密钥
 */
int inst_se_scp_key_update(unsigned char* enckey, unsigned char* mackey, unsigned char* dekkey,
                         unsigned char* new_enckey, unsigned char* new_mackey, unsigned char* new_dekkey);

int inst_se_sm2_sign_with_za(unsigned char pri_kid, unsigned char *za, unsigned int za_len, 
                           unsigned char *data, unsigned int data_len, 
                           unsigned char *sign_data, unsigned int *p_signdata_len,unsigned char *seid);
int inst_se_init(G6_SE_INFO *se_info);
int inst_se_sm2enc(unsigned char *pub_key, unsigned short pubkey_len,
                         unsigned char *in_buf, unsigned int in_buf_len,
                         unsigned char *out_buf, unsigned short *p_out_buf_len);
int inst_se_sm2dec(unsigned char *in_buf, unsigned int in_buf_len,
                         unsigned char *out_buf, unsigned short *p_out_buf_len);

char * get_g6_se_name(void);
#endif
