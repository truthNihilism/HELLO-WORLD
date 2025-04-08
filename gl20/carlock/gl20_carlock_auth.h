#ifndef __GL20_CARLOCK_AUTH_H__
#define __GL20_CARLOCK_AUTH_H__

#include "gl20_carlock.h"

typedef struct xpc_carlock_msg
{
    unsigned char sender;
    uint8_t cmd; /* 指令类型 */
    uint8_t step; /* step */
    uint8_t pms_exec_sta; /* PMS安全认证执行状态 */
    uint8_t ack;
    unsigned timeout;
}xpc_carlock_msg_t;

enum
{
    PMS_RESPONSE_DEFAULT,
    PMS_RESPONSE_TIMEOUT,
    PMS_RESPONSE_FAIL,
    PMS_RESPONSE_SUCCESS,
};

enum
{
    DEFAULT_SEND_CARLOCKMSG,
    MPU_SEND_CARLOCKMSG,
    MCU_SEND_CARLOCKMSG,
};

enum
{
    NEED_DEFAULT,
    NOT_NEED,
    NEED_SEND,
};

int carlock_command_send_handle(gl20_carlock_t *gl20_carlock,unsigned timeout);
void set_carlock_cmd_send_status(unsigned char st);
unsigned char get_carlock_cmd_send_status(void);
void carlcok_command_execute_check(void);
void *carlock_get_execute_result(void *arg);

#endif