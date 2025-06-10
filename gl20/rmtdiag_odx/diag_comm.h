#ifndef __DIAG_COMM_H__
#define __DIAG_COMM_H__

#include <inttypes.h>
#include "remote_diag.h"

void moduleUDSClient_Response(const uint8_t *res, uint32_t *res_len);
int remote_diag_get_ecu_name_my(unsigned char index, char *name);
int remote_diag_get_ecu_netn_my(char *ecu_name,uint8_t ecu_name_len,char *netn_name);
uint8_t remote_diag_get_ecu_num(void);
int remote_diag_request_set_client(remote_diag_state_t *state);
int remote_diag_client_req(int netid,char *name,char *net_name,unsigned char *data,unsigned int size ,
                                    unsigned char *res_buf,unsigned int *rsize);
int remote_diag_request_closing(remote_diag_state_t *state);                                

int remote_diag_odx_get_ecu_netn_my(char *ecu_name,uint8_t ecu_name_len,char *netn_name,unsigned *physID,unsigned *respID);
//int remote_diag_odx_find_ecu_name_by_canid(int ecu_num, char *ecu_name, uint32_t canIDSend, uint32_t canIDRec);
int remote_diag_odx_request_set_client(char *ecu_name);
int remote_diag_odx_request_closing(char *ecu_name);
int remote_diag_odx_client_req(int netid,char *name,char *net_name,unsigned char *data,unsigned int size ,
                                    unsigned char *res_buf,unsigned int *rsize);
void rmtdiag_save_diag_param(void);
#endif
