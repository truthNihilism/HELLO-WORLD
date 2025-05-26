
#ifndef AES_H
#define AES_H

void add_pkcs_padding( unsigned char *output, int output_len, int data_len );

void* CipherString(void* input, int length,unsigned char* key);

void* InvCipherString(void* input, int length,unsigned char* key);

void AEScrypt(void* data, int length,unsigned char* key);

void AESdecrypt(void* data, int length,unsigned char* key);

#endif
