#ifndef __GB32960_H__
#define __GB32960_H__
#include <stdint.h>
#include "list.h"
#include "dbc.h"
 

#define GB_TEST_CAN_CNT

typedef struct
{
    uint8_t  data[3024];
    uint32_t len;
    uint32_t seq;
    uint32_t type;
    list_t *list;
    list_t  link;
} gb_pack_t;


#define GB_VERSION_2025  2025
#define GB_VERSION_2016  2016


/* Parameter maximum definition */
#define GB_MAX_PACK_CELL 1000
#define GB_MAX_PACK_TEMP 500
#define GB_MAX_FUEL_TEMP 50
#define GB_MAX_BAT_CODE 32

#define GB_MAX_FUEL_INFO 16
#define GB_MAX_VEHI_INFO 22
#define GB_MAX_WARN_INFO 32//38  //36//32
#define GB_MAX_MOTOR_INFO 8
#define GB_MAX_ENGIN_INFO 4
#define GB_MAX_EXTR_INFO 16
#define GB_MAX_MOTOR 4

/* vehicle type */
#define GB_VEHITYPE_ELECT 0x01
#define GB_VEHITYPE_HYBIRD 0x02
#define GB_VEHITYPE_GASFUEL 0x03
#define GB_VEHITYPE_FUELECLECT  0x04
/* vehicle information index */
#define GB_VINF_STATE 0x00
#define GB_VINF_CHARGE 0x01
#define GB_VINF_SPEED 0x02
#define GB_VINF_ODO 0x03
#define GB_VINF_VOLTAGE 0x04
#define GB_VINF_CURRENT 0x05
#define GB_VINF_SOC 0x06
#define GB_VINF_DCDC 0x07
#define GB_VINF_SHIFT 0x08
#define GB_VINF_INSULAT 0x09
#define GB_VINF_ACCPAD 0x0a
#define GB_VINF_BRKPAD 0x0b
#define GB_VINF_DRVIND 0x0c
#define GB_VINF_BRKIND 0x0d
#define GB_VINF_VEHIMODE 0x0e
#define GB_VINF_CHARGE2  0x15
#define GB_VINF_MAX GB_VINF_CHARGE2 + 1

/* motor information index */
#define GB_MINF_STATE 0x00
#define GB_MINF_MCUTMP 0x01
#define GB_MINF_SPEED 0x02
#define GB_MINF_TORQUE 0x03
#define GB_MINF_MOTTMP 0x04
#define GB_MINF_VOLTAGE 0x05
#define GB_MINF_CURRENT 0x06
#define GB_MINF_MAX GB_MINF_CURRENT + 1

/* fuel cell information index */
#define GB_FCINF_VOLTAGE 0x00
#define GB_FCINF_CURRENT 0x01
#define GB_FCINF_RATE 0x02
#define GB_FCINF_MAXTEMP 0x03
#define GB_FCINF_MAXTEMPID 0x04
#define GB_FCINF_MAXCCTT 0x05
#define GB_FCINF_MAXCCTTID 0x06
#define GB_FCINF_MAXPRES 0x07
#define GB_FCINF_MAXPRESID 0x08
#define GB_FCINF_HVDCDC 0x09
#define GB_FCINF_MAX GB_FCINF_HVDCDC + 1
#define GB_FCINF_TEMPTAB 0x100

/* engine information index */
#define GB_EINF_STATE 0x00
#define GB_EINF_SPEED 0x01
#define GB_EINF_FUELRATE 0x02
#define GB_EINF_MAX GB_EINF_FUELRATE + 1

/* extremum index */
#define GB_XINF_MAXVPID 0x00
#define GB_XINF_MAXVCID 0x01
#define GB_XINF_MAXV 0x02
#define GB_XINF_MINVPID 0x03
#define GB_XINF_MINVCID 0x04
#define GB_XINF_MINV 0x05
#define GB_XINF_MAXTPID 0x06
#define GB_XINF_MAXTCID 0x07
#define GB_XINF_MAXT 0x08
#define GB_XINF_MINTPID 0x09
#define GB_XINF_MINTCID 0x0a
#define GB_XINF_MINT 0x0b
#define GB_XINF_MAX GB_XINF_MINT + 1

/* battery information index */
#define GB_BINF_VOLTAGE 0x3fe
#define GB_BINF_CURRENT 0x3ff

/* GB32960 data type */
#define GB_DATA_VEHIINFO 0x01
#define GB_DATA_MOTORINFO 0x02
#define GB_DATA_ENGINEINFO 0x04
#define GB_DATA_LOCATION 0x05
#define GB_DATA_EXTREMA 0x06
#define GB_DATA_WARNNING 0x07
#define GB_DATA_BATTVOLT 0x08
#define GB_DATA_BATTTEMP 0x09
#define GB_DATA_FUELCELL 0x0A
#define GB_DATA_VIRTUAL 0x0B
#define GB_DATA_DEFINED 0x0F


#define GB_DATA_WARNNING_2025 0x06
#define GB_DATA_BATTVOLT_2025 0x07
#define GB_DATA_BATTTEMP_2025 0x08

#define GB_DIFINE_103	   0x103
#define GB_MAX_DIFINE       800
/* report data type */
#define GB_RPTTYPE_REALTM 0x02
#define GB_RPTTYPE_DELAY 0x03

/* report packets parameter */
#define GB_MAX_REPORT   320

/* warn information index */
#define GB_WARN_ERRLEVEL    0x1C
#define GB_WARN_MAX_BIT     0x1C
#define GB_WARN_MAX_SUF     0x25

#define GB_NOWARN_DELAY_TIMES   (5*1000)  //5s 
#define GB_NOBREAK_WARN_DELAY_TIMES  (240*1000)  //240s 
#define GB_SPEED_LIMIT_VALUE  (5)  //5km/h
#define GB_BREAK_WARM_BIT  (13)    //break_warn_bit


/* battery information structure */
typedef struct
{
    unsigned voltage;
    unsigned current;
    unsigned cell[GB_MAX_PACK_CELL];
    unsigned temp[GB_MAX_PACK_TEMP];
    unsigned batcode[32];
    uint32_t cell_cnt;
    uint32_t temp_cnt;
} gb_batt_t;

/* motor information structure */
typedef struct
{
    //int info[GB_MAX_MOTOR_INFO];
    unsigned info[GB_MAX_MOTOR_INFO];
    uint8_t state_tbl[256];
} gb_motor_t;

/* vehicle information structure */
typedef struct
{
    //int info[GB_MAX_VEHI_INFO];
    unsigned info[GB_MAX_VEHI_INFO];
    uint8_t state_tbl[256];
    uint8_t mode_tbl[256];
    char shift_tbl[256];
    uint8_t charge_tbl[256];
    uint8_t dcdc_tbl[256];
    uint8_t break_tbl[256];
    uint8_t vehi_type;
} gb_vehi_t;

/* fuel cell information structure */
typedef struct
{
    //int info[GB_MAX_FUEL_INFO];
    unsigned info[GB_MAX_FUEL_INFO];
    unsigned temp[GB_MAX_FUEL_TEMP];
    int temp_cnt;
    uint8_t hvdcdc[8];
} gb_fuelcell_t;

/* engine information structure */
typedef struct
{
    //int info[GB_MAX_ENGIN_INFO];
    unsigned info[GB_MAX_ENGIN_INFO];
    uint8_t state_tbl[256];
} gb_engin_t;

typedef enum
{
    GB_VEHI_CHARGE   = 1,
    GB_VEHI_DRIVE_CHARGE,
    GB_VEHI_NO_CHARGE,
    GB_VEHI_OVER_CHARGE,
} GB_VEHI_CHARGE_TYPE;


extern int gb_is_halt(void);
extern int inspe_gb_data_get_intv(void);
extern void inspe_gb_data_set_intv(uint16_t intv);
extern void inspe_gb_data_set_pendflag(int flag);
extern int gb_data_init(void);
extern void inspe_gb_data_flush_sending(void);
extern void inspe_gb_data_flush_realtm(void);
extern void inspe_gb_data_clear_report(void);
extern void inspe_gb_data_clear_error(void);
extern int inspe_gb_data_nosending(void);
extern void inspe_gb_data_put_back(gb_pack_t *pack);
extern void inspe_gb_data_put_send(gb_pack_t *pack);
extern gb_pack_t *inspe_gb_data_get_pack(void);
extern int gb_set_battcode(char *code);
extern void gb_data_timeout_pack(void);
/* just for test */
extern void gb_data_put_to_free(gb_pack_t *pack);
extern int inspe_gb_cache_save_all(void);
int gb_handle_control(void);

// int thr_get_pm_st(void);
int gb_get_emmc_status(void);
int gb_set_wake_stamptimes(void);
extern void gb_savedat_set(uint8_t dat);
extern int gb_rptflag_set(void);
int get_gb_version(void);
void gb32960_can_st(int act);
void inspe_gb_data_ack_pack(void);
void ft_set_insp_warnflag(void);

int pwdg_food_check(unsigned int event);
#endif //__GB32960_H__