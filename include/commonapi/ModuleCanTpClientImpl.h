#ifndef ModuleCanTp_CLIENTIMPL_HPP_
#define ModuleCanTp_CLIENTIMPL_HPP_

#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>
typedef void (*moduleCanTp_Can_msg_subscribe_cb_f)(const uint8_t *data, uint32_t *data_len);

int32_t moduleCanTp_register_client(char *client_name);
int32_t moduleCanTp_Can_msg_subscribe(moduleCanTp_Can_msg_subscribe_cb_f cb);

#ifdef __cplusplus
}
#endif

#endif // ModuleCanTp_CLIENTIMPL_HPP_





