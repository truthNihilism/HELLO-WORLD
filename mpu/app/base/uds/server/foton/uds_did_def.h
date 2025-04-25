#ifndef UDS_DID_DEF_H
#define UDS_DID_DEF_H

/*DID Logistics*/
#define FT_DID_ECU_IDENTIFIER                           (0xF18C)
#define FT_DID_ECU_CODE                                 (0xF1EE)
#define FT_DID_ECU_NUMBER                               (0xF1EF)
#define FT_DID_SYSTEM_SUPPLIER_IDENTIFIER               (0xF18A)
#define FT_DID_REPAIR_SHOP_CODE                         (0xF198)
#define FT_DID_TESTER_SERIAL_NUMBER                     (0xF198)
#define FT_DID_VEHICLE_MANUFACTURER_SPARE_PART_NUMBER   (0xF187)
#define FT_DID_UDS_VIN                                  (0xF190)
#define FT_DID_PROGRAMMING_DATA                         (0xF199)
#define FT_DID_SYSTEM_NAME                              (0xF197)
#define FT_DID_ECU_HARDWARE_VERSION_NUMBER              (0xF193)
#define FT_DID_ECU_SOFTWARE_VERSION_NUMBER              (0xF195)
#define FT_DID_FINGERPRINTDATAIDENTIFIER                (0xF184)

/*DID Configuration*/
#define FT_DID_APN1_USER                                (0x4600)
#define FT_DID_APN1_ADDRESS                             (0x4601)
#define FT_DID_APN1_PASS                                (0x4602)
#define FT_DID_APN2_USER                                (0x4603)
#define FT_DID_APN2_ADDRESS                             (0x4604)
#define FT_DID_APN2_PASS                                (0x4605)
#define FT_DID_TSP_IP                                   (0x4606)
#define FT_DID_HTTP                                     (0x4607)
#define FT_DID_TSP_IP_PORT_NUMBER                       (0x4608)
#define FT_DID_AVN_SERIAL_NUMBER                        (0x4609)
#define FT_DID_PHONE                                    (0x460A)
#define FT_DID_ICCID                                    (0x460B)
#define FT_DID_IMSI                                     (0x460C)
#define FT_DID_IMEI                                     (0x460D)

#define FT_DID_VEHICLE_TYPE                             (0x460E)

/*new added did*/
#define FT_DID_TERMINAL_SN								(0x460F)

#define FT_DID_ENGINE_TYPE								(0xF101)
#define FT_DID_BRAND_PROT								(0xF105)

#define FT_DID_PROCESS_ANALOG_CARS						(0XFE16)
#define FT_DID_LOCKED_STATUS							(0XFE17)
#define FT_DID_EMERGENCY_LOCKED_RANDOM_NUM				(0XFE14)
#define FT_DID_EMERGENCY_LOCKED_KEY						(0XFE15)
#define FT_DID_PLATFORM_LOCKED_KEY						(0XFE18)
#define FT_DID_COMMUNICATION_IP							(0XF104)

#define FT_DID_TERMINAL_INFO							(0XF102)

/*DID COMMON*/
#define FT_DID_VOLTAGE                                  (0XA002)
#define FT_DID_DISTANCE                                 (0XA003)

#endif
