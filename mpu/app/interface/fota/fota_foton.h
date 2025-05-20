#ifndef __FOTA_FOTON_H__
#define __FOTA_FOTON_H__

typedef struct
{
	unsigned char MP5_Support_hmi;
	unsigned char IC_Support_hmi;
	unsigned char VDR_Support_hmi;
	unsigned char brake_Support_hmi;
	unsigned char result;
}fota_hmi_priority_t;

extern int foton_erase(uint32_t base, int size,char select_ecu);
extern int foton_check0(char select_ecu);
extern int foton_check1(char select_ecu);
extern int foton_check2(char select_ecu);
extern int foton_security(uint8_t *seed, int *par, uint8_t *key, int keysz,char select_ecu);
extern int foton_ecuname(uint8_t *buff, int size, int did);
extern int foton_partno(uint8_t *buff, int size, int did);
extern int foton_supplier(uint8_t *buff, int size, int did);
extern int foton_system_hwver(uint8_t *hwver, int size, int did);
extern int foton_vendor_hwver(uint8_t *hwver, int size, int did);
extern int foton_hwver(uint8_t *hwver, int size, int system_did, int vendor_did);
extern int foton_system_swver(uint8_t *swver, int size, int did);
extern int foton_vendor_swver(uint8_t *swver, int size, int did);
extern int foton_swver(uint8_t *swver, int size, int system_did, int vendor_did);
extern int foton_ver(uint8_t *ver, int size, uint8_t *ver1, uint8_t *ver2);
extern const char *foton_verstr(uint8_t *ver, int size);
extern int foton_update_ecu_info(void);
extern int ecu_info_set(int argc, const char **argv);
extern int fota_get_tbox_info(void* info);
#endif
