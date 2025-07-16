#ifndef ModuleUpgrade_CLIENTIMPL_HPP_
#define ModuleUpgrade_CLIENTIMPL_HPP_

#include <bits/stdint-uintn.h>
#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>



enum UPG_REQ_MSG_TYPE_ENUM {
    UPG_REQ_MSG_TYPE_UPDATE,            /* Ota upgrade trigger */
    UPG_REQ_MSG_TYPE_FTP,               /* Ftp upgrade trigger */
    UPG_REQ_MSG_TYPE_GET_PROC,          /* Query the currently upgrade status */
    UPG_REQ_MSG_TYPE_GET_PART,          /* Query the currently active slot */
    UPG_REQ_MSG_MAX,
};

typedef struct {
    enum UPG_REQ_MSG_TYPE_ENUM m_type;
    char m_sender[32];
} upgrade_header_struct;


typedef struct {
    upgrade_header_struct m_header;
    char m_msgBody[512];
} Upgrade_struct;


typedef void (*moduleUpgrade_UpgradeChange_subscribe_cb_f)(const uint8_t *data, uint32_t *data_len);

int32_t moduleUpgrade_register_client(char *client_name);
int32_t moduleUpgrade_UpgradeSet_call(const uint8_t *data, uint32_t data_len);
int32_t moduleUpgrade_UpgradeGet_call(const uint8_t *in_data, uint32_t data_len, uint8_t *out_data);
int32_t moduleUpgrade_UpgradeChange_subscribe(moduleUpgrade_UpgradeChange_subscribe_cb_f cb);
#ifdef __cplusplus
}
#endif

#endif // ModuleUpgrade_CLIENTIMPL_HPP_





