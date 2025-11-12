#ifndef __G6_SE_H__
#define __G6_SE_H__

int g6_se_init(void);
int inst_se_get_sm2_sign_with_za(unsigned char *in_buf, unsigned int in_buf_len, unsigned char *out_buf, unsigned int *p_out_buf_len);
int inst_se_get_seid(unsigned char *buf);
int inst_se_get_seid_len(void);
int inst_se_get_pubkey_len(void);
int inst_se_get_pubkey(unsigned char *buf);
unsigned char inst_se_get_sestatus(void);
int g6_se_sign_and_verify(void);

#endif
