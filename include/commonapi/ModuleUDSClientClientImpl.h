#ifndef ModuleUDSClient_CLIENTIMPL_HPP_
#define ModuleUDSClient_CLIENTIMPL_HPP_

#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>

typedef void (*moduleUDSClient_Response_subscribe_cb_f)(const uint8_t *res, uint32_t *res_len);

int32_t ModuleUDSClient_register_client(char *client_name);
int32_t moduleUDSClient_RequestDiag_Block_Call(const uint8_t *req, uint32_t req_len,uint32_t res_max_len,uint8_t *res, uint32_t *res_len);
int32_t moduleUDSClient_RequestDiag_Async_Call(const uint8_t *req, uint32_t req_len);
int32_t moduleUDSClient_ResponseDiag_Async_Call(const uint8_t *req, uint32_t req_len,uint8_t *res, uint32_t *res_len);
int32_t moduleUDSClient_Response_subscribe(moduleUDSClient_Response_subscribe_cb_f cb);

#ifdef __cplusplus
}
#endif

#endif // ModuleUDSClient_CLIENTIMPL_HPP_





