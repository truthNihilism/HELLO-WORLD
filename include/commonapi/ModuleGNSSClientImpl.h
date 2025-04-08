#ifndef ModuleGNSS_CLIENTIMPL_HPP_
#define ModuleGNSS_CLIENTIMPL_HPP_

#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>

typedef struct
{
    unsigned int isValid;
    unsigned int date;
    double time;
    double longitude;
    unsigned int is_east;
    double latitude;
    unsigned int is_north;
    double direction;
    double knots;       // 1kn = 1 mile/h = 1.852 km/h
    double kms;         // 1km/h = 0.5399kn
    unsigned int stateUsed;
    double msl;
    double hdop;
    double vdop;
    float acc;
} GNSS_DATA;

typedef void (*moduleGNSS_Gnss_state_subscribe_cb_f)(const uint8_t *data, uint32_t *data_len);

int32_t moduleGNSS_register_client(char *client_name);
int32_t moduleGNSS_get_gnss_state_call(uint8_t *data, uint32_t *data_len);
int32_t moduleGNSS_Gnss_state_subscribe(moduleGNSS_Gnss_state_subscribe_cb_f cb);

#ifdef __cplusplus
}
#endif

#endif // ModuleGNSS_CLIENTIMPL_HPP_





