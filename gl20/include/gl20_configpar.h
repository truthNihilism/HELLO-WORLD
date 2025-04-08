#ifndef __GL20_CONFIGPAR_H__
#define __GL20_CONFIGPAR_H__

#include "gl20_prot.h"
#include "gl20_file_proc.h"
#include "gl20_pki.h"

#define CONFIG_MAX_KEY_NAME   64
#define CONFIG_MAX_ITEMS      64
#define CONFIG_MAX_STRING_LEN 64

typedef int (*CONFIG_FN)(int32_t intval, char *stringval, int boolval);
typedef int (*CONFIG_GET)(unsigned char *val, unsigned int *len);

typedef enum CONFIG_DATA_TYPE
{
    CONFIG_DATA_UINT = 0,
    CONFIG_DATA_USHORT,
    CONFIG_DATA_UCHAR,
    CONFIG_DATA_STRING,
    CONFIG_DATA_DOUBLE,
    CONFIG_DATA_TIME,
    DIAG_DATA_INVALID = 0xff,
} CONFIG_DATA_TYPE;
    
typedef struct
{
    char key[CONFIG_MAX_KEY_NAME];
    uint32_t configres;
}glpb_config_status_t;

typedef struct
{
    glpb_config_status_t item[CONFIG_MAX_ITEMS];
    uint8_t cnt;
    uint8_t res;
}glpb_config_result_t;


typedef struct
{
    char key[CONFIG_MAX_KEY_NAME];
    CONFIG_DATA_TYPE      type;
    CONFIG_FN config_fn;
    CONFIG_GET config_get;
} gl20_config_item_t;


int gl20_get_itemnum(void);
int gl20_configpar_rec_handle(VehicleParam *msg_VehicleParam);
int gl20_configpar_do_report(MainParam *msg_MainParam, gl20_t *gl20);
int gl20_pb_get_config_pack(VehicleParam_Configuration *des);
int gl20_pb_release_configuration(VehicleParam_Configuration *des);
int gl20_get_oemsn_from_barcode();
int gl20_configpar_ack(MainParam *msg_MainParam, gl20_t *gl20);

#endif

