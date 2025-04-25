//
// Created by Weiliang.Bao on 2023/10/19.
//

#ifndef MBEDTLS_DEMO0926_PKIINTERFACE_H
#define MBEDTLS_DEMO0926_PKIINTERFACE_H

#define g_jitiot_key_name "clikey.pem"
#define g_jitiot_crt_name "client.pem"

struct pki_tm
{
    int year, mon, day;         /**< Date. */
    int hour, min, sec;         /**< Time. */
};

/**
 * \brief               设置函数
 *
 * \warning             如果不对路径进行设置，默认路径为“/etc/ssl/certs/iot/”
 *
 * \param key_path[in]  设置保存密钥的路径。
 * \param cert_path[in] 设置保存证书的路径。
 * \param ca_path_name[in]
 *                      设置根证书路径及文件名
 * \param log_path[in]  设置保存日志的路径。
 * \param se_flag[in]   预留接口
 *
 * \return              #IOT_OK                     设置成功。
 */
int jitiot_global_init(const char *key_path, const char *cert_path,
                       const char *ca_path_name, const char *log_path, int se_flag);



/**
 * \brief               导入X509格式证书
 *
 * \note                从CA服务端申请到的证书，调用本接口来保存证书到设备。
 *                      导入的证书格式为X509 DER格式，或DER的base64编码。
 *                      存储证书后，使用jitiot_cert_verify进行校验，如果出现校验问题，将返回相应的错误
 *                      码。
 *
 * \param in[in]        X509数据指针
 * \param inlen[in]     X509数据长度
 * \param pin[in]       保存密钥的PIN码
 *
 * \return              #IOT_OK                      导入成功。
 */
int jitiot_cert_import(const unsigned char *in, size_t inlen, const char *pin);

/**
 * \brief               生成证书请求PKCS10 (格式：DER的BASE64编码，无回车换行)
 *
 * \note                设备申请证书之前，调用本接口产生P10申请。
 *                      导出的P10数据为DER格式的base64编码。
 *                      此接口首次调用时，内部会自动生成非对称密钥对，然后生成P10申请
 *                      数据。
 *                      后续再次调用时，将基于已存在的密钥对产生P10数据。
 *                      当设备已有的密钥被删除时，会产生新的密钥对。
 *
 * \param output[out]   存储请求数据的buffer。
 * \param olen[out]     请求数据长度。
 * \param osize[in]     buffer长度。
 * \param subject_name[in]
 *                      主题信息，如无特殊需求请传`NULL`。格式`CN=xxx,O=xxx,C=xxx`。
 * \param pin[in]       保存密钥的PIN码。(注意：如果之前已经生成过密钥对，此处得pin
 *                      传入得与之前生成得密钥不相同，则会出发重新生成密钥对)
 *
 * \return              #IOT_OK 生成成功。
 */
int jitiot_gen_csr_der_base64(char *out, size_t *olen, size_t osize,
                              const char *subject_name, const char *pin);

/**
 * \brief                   证书确认
 *
 * \note                    生成证书文件后 or 使用证书失败时，调用本接口。
 *
 *
 * \return               #IOT_OK 证书正常。
 */
int jitiot_cert_verify();



/**
 * \brief               获取证书的序列号
 *
 * \param name[out]     获取到的证书序列号数据。
 * \param getlen[out]   获取到的证书序列号实际长度。
 * \param name_size[in] name空间大小，用于防止写越界。
 *
 * \return              #IOT_OK                     获取成功。
 */
int jitiot_get_cert_serialnumber(char* name, size_t *getlen, size_t name_size);


/**
 * \brief               获取证书有效期
 *
 * \param cert_start[out]
 *                      证书有效期起始日期
 * \param cert_end[out] 证书有效期结束日期
 *
 * \return              #IOT_OK                     获取成功。
 */
int jitiot_get_cert_validity_time(struct pki_tm *cert_start, struct pki_tm *cert_end);

/**
 * \brief               进行PKCS#7 格式验签
 *
 * \param original[in]  验签原文。
 * \param sig[in]      PKCS#7签名指针。
 * \param siglen[in]    PKCS#7签名长度。
 *
 * \return              #IOT_OK                     获取成功。
 */
int jitiot_pkcs7_verify(char* original, char *sig, size_t siglen);

/**
* \brief                   非对称解密
*
* \param encry_buf[in]     加密数据。
* \param encry_len[in]     加密长度。
* \param decry_buf[out]      解密后的数据。空间需由外部申请，可申请inlen相同大小。
* \param decry_len[out]     解密后out实际长度。
*
* \return              #IOT_OK                     解密成功。
*/
int jitiot_envelope_decrypt(const unsigned char *encry_buf, size_t encry_len,
                            unsigned char *decry_buf, size_t *decry_len);
/**
 * \brief               OTA文件解密
 *
 * \param envelope[in]  对称密钥及IV向量的密文，内部将使用RSA私钥对其解密。
 *                      解密后结构为，对称密钥（32字节）+IV向量（16字节）。
 * \param ifile[in]     加密文件路径。
 * \param ofile[in]     解密文件路径。
 *
 * \return              #IOT_OK                     获取成功。
 */
int jitiot_ota_file_decrypt(char * envelope, const char* ifile, const char* ofile);


/**
 * \brief               OTA文件验签
 *
 * \param file[in]     需要验签的文件路径。
 * \param sig[in]      PKCS#7签名指针。
 * \param siglen[in]   PKCS#7签名长度。
 *
 * \return              #IOT_OK                     获取成功。
 */
int jitiot_pkcs7_verify_file(const char *file, unsigned char *sig, size_t siglen);

/**
 * \brief               进行PKCS#7 格式签名
 *
 * \param sig[out]      得到签名后的签名数据
 * \param siglen[out]   sig结果长度
 * \param ssize[in]     sig空间长度
 * \param data[in]      要签名的原文数据
 * \param data_size[in] data长度。
 * \param pin[out]      保存密钥的PIN码
 *
 * \return              #IOT_OK                     签名成功。
 */
int jitiot_pkcs7_sign( unsigned char *sig, size_t *siglen, size_t ssize,
                       const unsigned char *data, size_t data_size, const char *pin);





#endif //MBEDTLS_DEMO0926_PKIINTERFACE_H

