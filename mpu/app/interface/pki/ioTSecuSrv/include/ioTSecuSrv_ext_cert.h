#ifndef _IOTSECUSRV_EXT_CERT_HEADER_H_
#define _IOTSECUSRV_EXT_CERT_HEADER_H_

#include "ioTSecuSrv_def.h"

#ifdef __cplusplus
extern "C" {
#endif

	//��ȡ��չ֤������֤������  ��� encoded
	/*
	* brief ext cert sync path to save
	*
	* @param type ext type for cert
	* @param pPFX struct info for cert save
	*
	* @return 0 - success ,other - failed
	*
	*/
	int szitrus_ext_sync_cert(const char* type, const pPFX cert);


	//��ȡ��չ֤������֤������  ��� subject,issuer,keyAlgorithm,serialnumber,date[from - to]
	/*
	* brief  ext cert for parse
	*
	* @param type ext type for cert
	* @param buf the buffer for cert info ,json format
	* @param len the length for buf
	*
	* @return 0 - success ,other - failed
	*
	*/
	int szitrus_ext_cert_parse(const char* type, char** buf, int* len);

	//��ȡ��չ֤������֤������  ��� encoded
	/*
	* brief ext cert for encoded info
	*
	* @param type ext type for cert
	* @param buf the buffer for cert encoded info ,base64 format
	* @param len the length for buf
	*
	* @return 0 - success ,other - failed
	*
	*/
	int szitrus_ext_cert_encoded(const char* type, char** buf, int* len);

	//��չ֤��ǿ�Ƹ���
	/*
	* brief 	* brief ext cert for update
	*
	* @param type ext type for cert
	*
	* @return 0 - success ,other - failed
	*
	*/
	int szitrus_ext_cert_updata(const char* type);

	//��չ֤��״̬��ѯ
	/*
	* brief ext cert for status
	*
	* @param type ext type for cert
	*
	* @return 0 - success ,other - failed
	*
	*/
	int szitrus_ext_cert_status(const char* type);

	//��չ֤��ά��
	/*
	* brief ext cert for did
	*
	* @param type ext type for cert
	*
	* @return 0 - success ,other - failed
	*
	*/
	int szitrus_ext_did(const char* type);

	//��չ֤��ǩ��
	/*
	* brief ext cert for encrypt buffer
	*
	* @param type ext type for cert
	* @param buf the buffer for sign
	* @param len len for buf
	* @param datatype buf encoded type
	* @param sig signatrue ,base64 format
	* @param sig_len signatrue len for sig
	*
	* @return 0 - success ,other - failed
	*
	*/
	int szitrus_ext_cert_sign(const char* type, const char* buf, const int len, const char* datatype, char** sig, int* sig_len);

	//��չ֤�����
	/*
	* brief ext cert for decrypt buffer
	*
	* @param type ext type for cert
	* @param buf the buffer for decrypt
	* @param len len for buf
	* @param datatype buf decrypt for out encoded type
	* @param org decrypt buf ,datatype format
	* @param org_len len for org
	*
	* @return 0 - success ,other - failed
	*
	*/
	int szitrus_ext_cert_dec(const char* type, const char* buf, const int len, const char* datatype, char** org, int* org_len);


	//
	/*
	* brief ext ca for more cert chain
	* @param type the type of Cert for RA or Chain
	* @param isChain ,is buffer for chain include root cert , mutiple cert set
	* @param chain get the type buffer,function will malloc *len buffer when *chain is null,if chain contain mutiple certs ,zero character will be parted each one
	* @param len chain size
	*
	* @return 0 - success ,other - failed
	*
	*/
	int szitrus_cert_chain(const char* type ,const int env,const int isChain,char** chain,int* len);


#ifdef __cplusplus
}
#endif

#endif