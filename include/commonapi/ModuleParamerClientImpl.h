#ifndef ModuleParamer_CLIENTIMPL_HPP_
#define ModuleParamer_CLIENTIMPL_HPP_

#ifdef __cplusplus
extern "C" {
#endif

#include <inttypes.h>

typedef struct {
    uint8_t path[128];
    union {
        uint8_t  val_s[256];
        int64_t  val_i;
        uint64_t val_u;
        double   val_f;
    };
} paramer_struct;


typedef struct {
    uint16_t id;
    paramer_struct info;
} paramer_id_struct;


#define C_STRING              "%s"
#define C_LONGLONG_INT        "%i"
#define C_LONGLONG_UINT       "%u"
#define C_DOUBLE              "%f"

//foton:3.DID - Logistics
#define PARA_DID_ECU_IDENTIFIER                 {"customer:L5/ecu_identifier="C_STRING,                 .val_s= {"00000000"}                    }   //0xF18C 8
#define PARA_DID_ECU_CODE                       {"sys:dev/ecu_code="C_STRING,                           .val_s= {"00000000000000"}              }   //0xF1EE 14
#define PARA_DID_ECU_NUMBER                     {"sys:dev/ecu_number="C_STRING,                         .val_s= "YLB04"                        }   //0xF1EF 10
#define PARA_DID_SYSTEM_SUPPLIER_IDENTIFIER     {"sys:dev/system_supplier_identifier="C_STRING,         .val_s= "A6878"                         }   //0xF18A 5
#define PARA_DID_REPAIR_SHOP_CODE               {"customer:dev/repair_shop_code="C_STRING,              .val_s= "0000000000"                    }   //0xF198 10
#define PARA_PART_NUMBER                        {"sys:dev/vehicle_manufacturer="C_STRING,               .val_s= "L579400000001"                 }   //0xF187 13
#define PARA_VIN                                {"sys:dev/tbox_vin="C_STRING,                            .val_s= "00000000000000000"            }   //0xF190 17
#define PARA_DID_PROGRAMMING_DATA               {"sys:uds/programming_data="C_STRING,                   .val_s= "00000000"                      }   //0xF199 4(hex2str)
#define PARA_DID_SYSTEM_NAME                    {"sys:dev/system_name="C_STRING,                        .val_s= "TBOX"                          }   //0xF197 14
#define PARA_DID_HW_VER                         {"sys:uds/Manufac_ECU_HW_Ver="C_STRING,                 .val_s= "L5794A6878H001001"             }   //0xF191 17
#define PARA_DID_SW_VER                         {"sys:uds/Manufac_ECU_SW_Ver="C_STRING,                 .val_s= "L5794A6878S001001"             }   //0xF189 17
#define PARA_DID_FINGERPRINTDATAIDENTIFIER      {"customer:dev/fingerprintdataidentifier="C_STRING,     .val_s= "000000000000000000"            }   //0xF184 14(4hex2str+10str)
//foton:4.DID - Configuration
#define PARA_DID_APN1_USER                      {"tmp:net/apn1_user="C_STRING,                          .val_s= "0000000000"                    }   //0x4600 64
#define PARA_DID_APN1_ADDRESS                   {"tmp:net/apn1_address="C_STRING,                       .val_s= "0000000000"                    }   //0x4601 32
#define PARA_DID_APN1_PASS                      {"tmp:net/apn1_pass="C_STRING,                          .val_s= "0000000000"                    }   //0x4602 32
#define PARA_DID_APN2_USER                      {"tmp:net/apn2_user="C_STRING,                          .val_s= "0000000000"                    }   //0x4603 64
#define PARA_DID_APN2_ADDRESS                   {"tmp:net/apn2_address="C_STRING,                       .val_s= "0000000000"                    }   //0x4604 32
#define PARA_DID_APN2_PASS                      {"tmp:net/apn2_pass="C_STRING,                          .val_s= "0000000000"                    }   //0x4605 32
#define PARA_DID_TSP_IP                         {"tmp:net/tsp_ip="C_STRING,                             .val_s= "0000000000"                    }   //0x4606 32
#define PARA_DID_HTTP                           {"tmp:net/http="C_STRING,                               .val_s= "0000000000"                    }   //0x4607 32
#define PARA_DID_TSP_IP_PORT_NUMBER             {"tmp:net/tsp_ip_port_number="C_STRING,                 .val_s= "00"                            }   //0x4608 6
#define PARA_DID_AVN_SERIAL_NUMBER              {"tmp:net/avn_serial_number="C_STRING,                  .val_s= "0000000000000000"              }   //0x4609 16
#define PARA_DID_PHONE                          {"customer:sim/msisdn="C_STRING,                        .val_s= "0000000000"                    }   //0x460A 15
#define PARA_DID_ICCID                          {"customer:sim/sim_card_iccid="C_STRING,                .val_s= "00000000000000000000"          }   //0x460B 20
#define PARA_DID_IMSI                           {"customer:sim/imsi="C_STRING,                          .val_s= "000000000000000"               }   //0x460C 15
#define PARA_DID_IMEI                           {"customer:sim/imei="C_STRING,                          .val_s= "000000000000000"               }   //0x460D 15
#define PARA_DID_VEHICLE_TYPE                   {"customer:dev/vehicle_type="C_LONGLONG_UINT,           .val_u= 0xFF                            }   //0x460E 1
#define PARA_DID_TERMINAL_SN                    {"customer:dev/terminal_sn="C_STRING,                   .val_s= "0000000000"                    }   //0x460F 13
#define PARA_DID_BRAND_PORT                     {"customer:dev/brand_port="C_LONGLONG_UINT,             .val_u= 0                               }   //0xF105 1
#define PARA_DID_ENGINE_TYPE                    {"customer:dev/engine_type="C_LONGLONG_UINT,            .val_u= 0                               }   //0xF101 1
#define PARA_DID_PROCESS_ANALOG_CARS            {"customer:dev/process_analog_cars="C_LONGLONG_UINT,    .val_u= 0                               }   //0XFE16 1
#define PARA_DID_LOCKED_STATUS                  {"customer:dev/locked_status="C_LONGLONG_UINT,          .val_u= 0                               }   //0XFE17 1
#define PARA_DID_EMERGENCY_LOCKED_RANDOM_NUM    {"customer:dev/emergency_locked_random_num="C_STRING,   .val_s= "0000000000"                    }   //0XFE14 10(hex2str)
#define PARA_DID_EMERGENCY_LOCKED_KEY           {"customer:dev/emergency_locked_key="C_STRING,          .val_s= "0000000000"                    }   //0XFE15 6(hex2str)
#define PARA_DID_PLATFORM_LOCKED_KEY            {"customer:dev/platform_locked_key="C_STRING,           .val_s= "0000000000"                    }   //0XFE18 8(hex2str)
#define PARA_DID_COMMUNICATION_IP               {"customer:dev/communication_ip="C_LONGLONG_UINT,       .val_u= 0                               }   //0XF104 4(hex2str)
#define PARA_DID_TERMINAL_INFO                  {"customer:dev/terminal_info="C_LONGLONG_UINT,          .val_u= 0                               }   //0XF102 3
#define PARA_DID_RECORD_STATUS_CODE             {"customer:dev/record_status_code="C_LONGLONG_UINT,     .val_u= 0                               }   //0x4610 1
#define PARA_DID_RECORD_INFO                    {"customer:dev/record_info="C_LONGLONG_UINT,            .val_u= 0                               }   //0x4611 1
#define PARA_DID_PLATFORM_STATIC_INFO           {"customer:dev/platform_static_info="C_LONGLONG_UINT,   .val_u= 0                               }   //0x4612 1
#define PARA_DID_PRINTER_TEST                   {"customer:dev/printer_test="C_LONGLONG_UINT,           .val_u= 0                               }   //0xF103 1
#define PARA_DID_PLATFORM_CFG_CHAR              {"customer:dev/platform_cfg_char="C_STRING,             .val_s= "0000000000"                    }   //0xF1A1 80(hex2str)
#define PARA_DID_SUPPLY_VOLTAGE                 {"cycle:diag/supply_voltage="C_LONGLONG_UINT,           .val_u= 0                               }   //0XA002 1
#define PARA_DID_ODOMETER_DISTANCE              {"cycle:diag/odometer_distance="C_LONGLONG_UINT,        .val_u= 0                               }   //0XA003 3
#define PARA_TBOX_DTC                           {"cycle:diag/tbox_dtc="C_STRING,                        .val_s={"00000000"}}   
#define PARA_GPS_HW_VERINFO                     {"sys:version/gps_hwverinfo="C_STRING,                        .val_s={"00"} }
#define PARA_GPS_HW_SERIAL                      {"sys:version/gps_hwserial="C_STRING,                         .val_s={"00"} }
#define  PARA_CFG_ITEM_LASTCHG_LAT                   {"cycle:gnss/lastchg_latitude="C_DOUBLE, .val_f= 0.0}
#define  PARA_CFG_ITEM_LASTCHG_LON                   {"cycle:gnss/lastchg_longitude="C_DOUBLE, .val_f= 0.0}

//TBD:
#define  PARA_EOL_CFG_ITEM_FT_TID               {"customer:/eol/FOTON_TerminalID="C_STRING,.val_s={""}}  
#define  PARA_EOL_CFG_ITEM_FT_SIM               {"customer:sim/msisdn="C_STRING,.val_s={""}}
#define  PARA_EOL_CFG_ITEM_FT_DTN               {"customer:/eol/FOTON_DevicesTN="C_STRING,.val_s={""}}
#define  PARA_EOL_CFG_ITEM_FOTON_REGSTAT        {"customer:/eol/FOTON_registation_status="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_EOL_CFG_ITEM_SN_NUM               {"customer:/eol/Terminal_Addr="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_WHITE_LIST               {"customer:xcall/Call_white_list="C_STRING,.val_s={"4008199199;01057071491;"}} 
#define  PARA_CFG_ITEM_INTEST_HW                {"sys:dev/INTEST_HW="C_STRING,.val_s={"0"}}
#define  PARA_CFG_ITEM_HARD_TYPE                {"sys:dev/hard_type="C_LONGLONG_UINT, .val_u= 0} //50:L5 51:P4
#define  PARA_CFG_ITEM_FT_HBINTV                {"sys:dev/FOTON_Heart_intv="C_LONGLONG_UINT, .val_u= 15}
#define  PARA_CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER        {"customer:bigdata/FTBIGDATA_averamb_temper="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_FTBIGDATA_AVER_AMB_TEMPER_TIME   {"customer:bigdata/FTBIGDATA_averamb_tempertime="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_FTBIGDATA_AVER_AMB_INTV          {"customer:bigdata/FTBIGDATA_averamb_temperintv="C_LONGLONG_UINT, .val_u= 3600*5}
#define  PARA_CFG_ITEM_FTBIGDATA_TRIPINTV               {"customer:bigdata/FTBIGDATA_Trip intv="C_LONGLONG_UINT, .val_u= 1800}
#define  PARA_CFG_ITEM_FTBIGDATA_TRIPTOURNO             {"customer:bigdata/FTBIGDATA_Trip_tourno="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_FTBIGDATA_TRIP_ENDTIME           {"customer:bigdata/FTBIGDATA_Trip_endtime="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_FTBIGDATA_TRIP_AVER_AMB_INTV     {"customer:bigdata/FTBIGDATA_Trip_averambtempintv="C_LONGLONG_UINT, .val_u= 3600*5}
#define  PARA_CFG_ITEM_FTZK_HW_VERSION                  {"cycle:version/CFG_ITEM_FTZK_HW_VERSION="C_STRING,.val_s={"K2201"}}
#define  PARA_CFG_ITEM_FTZK_SW_VERSION                  {"cycle:version/CFG_ITEM_FTZK_SW_VERSION="C_STRING,.val_s={"K1L01"}}
#define  PARA_CFG_ITEM_FTBIGDATA_CHARGE_ENDTIME         {"customer:bigdata/FTBIGDATA_Charge_endtime="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_EVENT_REPOTR_ENABLE              {"customer:bigdata/FT_event_report_enable="C_LONGLONG_UINT, .val_u= 1}
#define  PARA_CFG_ITEM_FTBIGDATA_NO_REPOTR_DATA_TIME    {"customer:bigdata/FTBIGDATA_no_reportdata_tm="C_LONGLONG_UINT, .val_u= 5*60}
#define  PARA_CFG_ITEM_EVENT_LOCKKEY                    {"customer:event/FT_LOCK_KEY="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_EVENT_LCKTIME                    {"customer:event/FT_LOCK_TIME="C_LONGLONG_UINT, .val_u= 12}
#define  PARA_CFG_ITEM_EVENT_LOCKTYPE                   {"customer:event/FT_LOCK_TYPE="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_EVENT_VCUNUM                     {"customer:event/FT_LOCK_VCUNUM="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_EVENT_LOCKID                     {"customer:event/FT_LOCK_ID="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_EYUNLOCKGLAG                     {"customer:emergeny/FT_emergencyflag="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_RUNNINGTIME                      {"customer:emergeny/Emergeny_unlock_runningtime="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_LOCKCARSTATU                     {"customer:emergeny/Foton_lockcar_status="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_KEY                              {"customer:emergeny/Emergeny_unlock_key="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_LOCKID                           {"customer:emergeny/FT_lock_ID="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_TRANS_CANMSG_FUNCCONTROL         {"customer:switch/FT_trans_canmsg_funccontrol="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_BIGDATA_FUNCCONTROL              {"customer:switch/FT_bigdata_funccontrol="C_LONGLONG_UINT, .val_u= 1}
#define  PARA_CFG_ITEM_FAULTCODE_COLL_FUNCCONTROL       {"customer:switch/FT_faultcode_collfunccontrol="C_LONGLONG_UINT, .val_u= 1}
#define  PARA_CFG_ITEM_LOCK_BIND_TIMESTAMP              {"customer:emergeny/CFG_ITEM_LOCK_BIND_TIMESTAMP="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_LOCK_LOCK_TIMESTAMP              {"customer:emergeny/CFG_ITEM_LOCK_LOCK_TIMESTAMP="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_FT_HTTP_POST_VERTBL_SERVER       {"customer:httppost/HttpPostVerTblServer="C_STRING,.val_s={"http://gate.itink.com.cn:8280/v1/gate/configVersion"}}
#define  PARA_CFG_ITEM_FT_HTTP_POST_DATA_SERVER         {"customer:httppost/HttpPostDataServer="C_STRING,.val_s={"http://gate.itink.com.cn:8280/v1/gate/canData"}}
#define  PARA_CFG_ITEM_FT_HTTP_POST_TBLVERSION          {"customer:httppost/HttpPostTblVer="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_FT_HTTP_POST_UPDATETIME          {"customer:httppost/HttpPostUpdateTime="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_FT_HTTP_POST_HASTBL              {"customer:httppost/HttpPostHasTbl="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_RAWCAN_HTTP_PACKSEQ_NO           {"customer:httppost/rawcanhttpPackSeq="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_RAWCAN_HTTP_SENDSEQ_NO           {"customer:httppost/rawcanhttpSendSeq="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MIN_NO       {"customer:httppost/rawcanhttpEmmcMinSeq="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MAX_NO       {"customer:httppost/rawcanhttpEmmcMaxSeq="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_DISSUM                        {"customer:zd/zoneddata_discharge_powersum="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_DISCAP                        {"customer:zd/zoneddata_discharge_capsum="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_TRIPTIME                      {"customer:zd/zoneddata_ready_runningtime="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_IDLETIME                      {"customer:zd/zoneddata_ready_idletime="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_LASTDAY                       {"customer:zd/zoneddata_lastday="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_LASTCHG_ENDTIME               {"customer:zd/zoneddata_lastchg_endtime="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_LASTCHG_ENDSOC                {"customer:zd/zoneddata_lastchg_endsoc="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_LASTCHG_MILEAGE               {"customer:zd/zoneddata_lastchg_mileage="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_LASTCHG_LAT                   {"customer:zd/zoneddata_lastchg_latitude="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_LASTCHG_LON                   {"customer:zd/zoneddata_lastchg_longitude="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_HTTP_MAIN_SERVER              {"customer:zd/HttpPostTblVer_Main="C_STRING,.val_s={"http://gate.itink.com.cn:8280/v1/gate/vehicleBehavior"}}
#define  PARA_CFG_ITEM_ZD_HTTP_EVT_SERVER               {"customer:zd/HttpPostEvtTblVer_Evt="C_STRING,.val_s={"http://gate.itink.com.cn:8280/v1/gate/event"}}
#define  PARA_CFG_ITEM_ZD_REPORT_MODE                   {"customer:zd/zoneddata_report_mode="C_LONGLONG_UINT, .val_u= 1}
#define  PARA_CFG_ITEM_ZD_REPORT_SETTIME                {"customer:zd/zoneddata_report_settime="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_REPORT_LASTTIME               {"customer:zd/zoneddata_report_lasttime="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_STARTMIL                      {"customer:zd/zoneddata_discharge_startmil="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_ENDMIL                        {"customer:zd/zoneddata_discharge_endmil="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_ZD_CRITICAL_CNT                  {"customer:zd/zoneddata_critical_cnt="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_FDA_HTTP_SERVER                  {"customer:zd/fda_http_server="C_STRING,.val_s={"http://gate.itink.com.cn:8280/v1/gate/uploadfile"}}
#define  PARA_CFG_ITEM_ODO_DATA_SAVE                    {"customer:config/ODO_DATA_BACK_SAVE="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_FT_SOC_VALUE_BACKUP                       {"customer:config/SOC_VALUE_BACKUP ="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_FT_RDS_ADAPTIVE_CFG                       {"customer:config/RDS_ADAPTIVE_CFG ="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_FDA_FUNCCONTROL                  {"customer:config/FT_FDA_funccontrol="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_PKI_ENABLE                       {"customer:pki/FOTON_pki_enable="C_LONGLONG_UINT, .val_u= 1}
#define  PARA_CFG_ITEM_PKI_FOTON_PORT                   {"customer:pki/FOTON_PKI_port="C_LONGLONG_UINT, .val_u= 10033}
#define  PARA_CFG_ITEM_CERT_NET_ADDRESS                 {"customer:pki/CMS_net_IP="C_STRING,.val_s={"pkicms.foton.com.cn"}}
#define  PARA_CFG_ITEM_CERT_NET_PORT                    {"customer:pki/CMS_net_port="C_LONGLONG_UINT, .val_u= 4443}
#define  PARA_CFG_ITEM_CERT_USED                        {"customer:pki/cert_checkflag="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_MCU_LC_PARA_BACK                 {"customer:config/mcu_lock_parameter_back="C_STRING,.val_s={"0"}}
#define  PARA_CFG_ITEM_BCM_CONTACT_ID_KEY               {"customer:config/BCM_contact_ID_Key="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_TSP_CONTACT_ID                   {"customer:config/TSP_contact_ID="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_ID_KEY_PLATFROM_RESPONSE         {"customer:config/TSP_Id_Key_Response="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_XML_FILE_VERSION                 {"cycle:version/TSP_XML_File_Version="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_SPE_EVENT_SWITCH                 {"customer:switch/FOTON_Event_switch  ="C_STRING,.val_s={"FFFFFFFFFFFFFFFFFFFFFFFF"}} //hex(0xFF)
#define  PARA_CFG_ITEM_SPE_CFG_SWITCH                   {"customer:switch/FOTON_Event_CFG_switch="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_SPE_FILE_SEQ                     {"customer:switch/FOTON_spe_file_seq="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_SPE_FILE_NUMBER                  {"customer:switch/FOTON_spe_file_numer="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_CCS_FUNC_SWITCH                  {"customer:canbus/FT_CCS_func_switch="C_LONGLONG_UINT, .val_u= 1}
#define  PARA_CFG_ITEM_FT_CANACQ_HTTP_SERVER            {"customer:canbus/FT_CANACQ_Http_report_server="C_STRING,.val_s={"http://gate.itink.com.cn:8280/v1/gate/canData"}}
#define  PARA_CFG_ITEM_FT_CANACQ_FUNC_SWITCH            {"customer:canbus/ft_canacq_function_swtich="C_LONGLONG_UINT, .val_u= 1}
#define  PARA_CFG_ITEM_BATTERY_HEART                    {"customer:canbus/battery_heart_info="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_NET_SMS_WAKEUP                   {"tmp:net/sms_wakeup="C_LONGLONG_UINT,                       .val_u=0}
#define  PARA_CFG_ITEM_SPE_CFG_DYN_SERVER               {"customer:canbus/FOTON_Dynamicserver="C_STRING,.val_s={"http://gate.itink.com.cn:8280/v1/gate/configSpecialAlarmVersion"}}
#define  PARA_CFG_ITEM_DYN_UPDATE_VERSION       		{"cycle:version/FOTON_Dynamicserver="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_DYN_UPDATE_TIME          		{"customer:canbus/FOTON_Dynamic_time="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_REMOTE_COLD              		{"customer:canbus/FOTON_open_cold="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_REMOTE_DEF              		       {"customer:canbus/FOTON_open_def="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_REMOTE_AIR              		    {"customer:canbus/FOTON_open_air="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_REMOTE_SEAT              		{"customer:canbus/FOTON_open_seat="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_REMOTE_STEERING              	{"customer:canbus/FOTON_open_steering="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_REMOTE_MIRROR              		{"customer:canbus/FOTON_open_mirror="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_V2G_SWITCH                       {"customer:canbus/FT_V2G_switch="C_LONGLONG_UINT, .val_u= 0}

#define  PARA_CFG_ITEM_fuel_cell                {"customer:gb32960/fuel_cell="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_GB32960_REGINTV          {"customer:gb32960/NEVLINK_login_interval="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_GB32960_0_URL            {"customer:gb32960/NEVLINK0_serverurl="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_GB32960_0_PORT           {"customer:gb32960/NEVLINK0_serverport="C_LONGLONG_UINT, .val_u= 0xFFFF}
#define  PARA_CFG_ITEM_GB32960_0_INTERVAL       {"customer:gb32960/NEVLINK0_report_interval="C_LONGLONG_UINT, .val_u= 10}
#define  PARA_CFG_ITEM_GB32960_0_REGINTV        {"customer:gb32960/NEVLINK0_login_interval="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_GB32960_0_TIMEOUT        {"customer:gb32960/NEVLINK0_network_timeout="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_GB32960_0_REGSEQ         {"customer:gb32960/NEVLINK0_login_sequence="C_LONGLONG_UINT, .val_u= 5}
#define  PARA_CFG_ITEM_GB32960_1_URL            {"customer:gb32960/NEVLINK1_serverurl="C_STRING,.val_s={""}}
#define  PARA_CFG_ITEM_GB32960_1_PORT           {"customer:gb32960/NEVLINK1_serverport="C_LONGLONG_UINT, .val_u= 0xFFFF}
#define  PARA_CFG_ITEM_GB32960_1_INTERVAL       {"customer:gb32960/NEVLINK1_report_interval="C_LONGLONG_UINT, .val_u= 10}
#define  PARA_CFG_ITEM_GB32960_1_REGINTV        {"customer:gb32960/NEVLINK1_login_interval="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_GB32960_1_TIMEOUT        {"customer:gb32960/NEVLINK1_network_timeout="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_GB32960_1_REGSEQ         {"customer:gb32960/NEVLINK1_login_sequence="C_LONGLONG_UINT, .val_u= 5}
#define  PARA_CFG_ITEM_GB32960_ENABLE           {"customer:gb32960/GB32960_SWITCH="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_GB32960_0_ENABLE         {"customer:gb32960/nevlink0_SWITCH="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_CFG_ITEM_GB32960_1_ENABLE         {"customer:gb32960/nevlink1_SWITCH="C_LONGLONG_UINT, .val_u= 0}
#define  PARA_DiagActivePort                    {"tmp:tbox/DiagActivePort="C_LONGLONG_UINT, .val_u=0}
#define  PARA_Veh_PowerMode                     {"tmp:tbox/Veh_PowerMode="C_LONGLONG_UINT,  .val_u=0} 

/* cycle */
#define  PARA_SYNCTIME_STATUS                   {"cycle:synctiem/status="C_LONGLONG_UINT, .val_u=0}



/*/usrdata/tbox_cfg/param/sys_paramer.json*/
/**************************************************************************************************************************************/
#define PARA_SN                 {"sys:dev/sn="C_STRING,                                       .val_s={"0"}              }
#define PARA_APN1               {"sys:apn/tbox_apn1="C_STRING,                                .val_s={"CHMTMGXBWFT.GX"}     }  
#define PARA_APN2               {"sys:apn/tbox_apn2="C_STRING,                                .val_s={"CMIOT;UG"}          }
#define PARA_APN3               {"sys:apn/tbox_apn3="C_STRING,                                .val_s={"0"} }
#define PARA_APN4               {"sys:apn/tbox_apn4="C_STRING,                                .val_s={"0"} }
#define PARA_VEHICLE_VER_NUM    {"sys:dev/vehicle_version_num="C_STRING,                      .val_s={"V001.000.0000[.001]"}}//车辆版本号编号

#define PARA_DIAG_ECU_SN        {"sys:dev/ecu_serial_number="C_STRING,                        .val_s={"00000001"}} 
#define PARA_MANUFAC_DATE       {"sys:dev/manufac_date="C_STRING,                             .val_s={"20230101"}} 
#define PARA_ECU_NAME           {"sys:dev/System_Name="C_STRING,                              .val_s={"TBOX"}}
#define PARA_DBC_PATH           {"sys:dev/dbc_path="C_STRING,                                 .val_s={"/oemapp/current/data/dbc/default.dbc"}} 
/**************************************************************************************************************************************/
#define PARA_PROG_CONFIG_DATE   {"sys:uds/Prog_Config_Date="C_STRING,                  .val_s={"20000101"}}
#define PARA_DIAG_VER           {"sys:uds/Diag_Version="C_STRING,                      .val_s={"03010201"}}
#define PARA_FUNC_CONFIG        {"sys:uds/Function_Config="C_STRING,                   .val_s={"0"} }
#define PARA_NET_CONFIG         {"sys:uds/Network_Config="C_STRING,                    .val_s={"0"} }

/*/usrdata/tbox_cfg/param/customer_paramer.json*/
/**************************************************************************************************************************************/
#define PARA_BARCODE            {"customer:dev/barcode="C_STRING,                             .val_s={"000000000000000000000000000000"} }
#define PARA_FINGER_ID          {"customer:dev/finger_identifier="C_STRING,                   .val_s={"20230101FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF"} /*0xF184 [14] [hex:0-3][SN:10 CAMP:36 PAD:F]*/}
#define PARA_TESTER_SN          {"customer:dev/tester_serial_num="C_STRING,                   .val_s={"0000000001"} /*0xF198 [10]**/           } 
#define PARA_INSTALL_DATE       {"customer:dev/ecu_installation_date="C_STRING,               .val_s={"230101" }  /*0xF19D [4] [hex:0-3] 0xF1A2**/    } 
#define PARA_GB32960_URL        {"customer:gb32960/gb32960_url="C_STRING,                     .val_s=""                  }
#define PARA_GB32960_PORT       {"customer:gb32960/gb32960_port="C_LONGLONG_UINT,             .val_u=0xFFFF                         }
#define PARA_GB32960_INTV       {"customer:gb32960/gb32960_intv="C_LONGLONG_UINT,             .val_u=10                               }
#define PARA_GB32960_TMOUT      {"customer:gb32960/gb32960_tmout="C_LONGLONG_UINT,            .val_u=5                                }
#define PARA_GB32960_CACHSIZE   {"customer:gb32960/gb32960_cachsize="C_LONGLONG_UINT,         .val_u=362880                               }
#define PARA_GB32960_DATSAVE    {"customer:gb32960/gb32960_datsize="C_LONGLONG_UINT,          .val_u=5                                }
#define PARA_GB32960_BATCODE    {"customer:gb32960/gb32960_batcode="C_STRING,                 .val_s={"000000000000000000000000"}                                }
#define PARA_GB32960_ACTIVE     {"customer:gb32960_inspe/gb32960_activest="C_LONGLONG_UINT,          .val_u=0                                }
#define PARA_GB32960_VERSION    {"customer:gb32960_inspe/gb32960_version="C_LONGLONG_UINT,          .val_u=2016                                }
#define PARA_GB32960_INSPECTION_URL        {"customer:gb32960_inspe/gb32960_url="C_STRING,                     .val_s=""                  }
#define PARA_GB32960_INSPECTION_PORT       {"customer:gb32960_inspe/gb32960_port="C_LONGLONG_UINT,             .val_u=0xFFFF                         }
#define PARA_GB32960_INSPECTION_PKI_ENABLE {"customer:gb32960_inspe/gb32960_pki_enable="C_LONGLONG_UINT, .val_u= 0}
#define PARA_GB32960_INSPECTION_DATAINTV     {"customer:gb32960_inspe/regintv="C_LONGLONG_UINT, .val_u= 10}
#define PARA_GB32960_INSPECTION_REGSEQ       {"customer:gb32960_inspe/regseq="C_LONGLONG_UINT, .val_u= 0}
#define PARA_GB32960_INSPECTION_CACHSIZE     {"customer:gb32960_inspe/gb32960_cachsize="C_LONGLONG_UINT,         .val_u=262144                               }

#define PARA_G6_URL             {"customer:g6/g6_url="C_STRING,                               .val_s={""}            }
#define PARA_G6_PORT            {"customer:g6/g6_port="C_LONGLONG_UINT,                       .val_u=0             }
#define PARA_G6_DATA_INTV       {"customer:g6/g6_data_intv="C_LONGLONG_UINT,                       .val_u=10            }
#define PARA_G6_TMOUT           {"customer:g6/g6_tmout="C_LONGLONG_UINT,                      .val_u=5             }
#define PARA_G6_REGINTV         {"customer:g6/g6_regintv="C_LONGLONG_UINT,                     .val_u=180             }
#define PARA_G6_REGSEQ          {"customer:g6/g6_regseq="C_LONGLONG_UINT,                      .val_u=0             }
#define PARA_G6_REGDATE          {"customer:g6/g6_regdate="C_LONGLONG_UINT,                      .val_u=0             }

#define PARA_G6_MSGSEQ          {"customer:g6/g6_msgseq="C_LONGLONG_UINT,                      .val_u=0                    }
#define PARA_G6_PWRDOWNMSGSEQ   {"customer:g6/g6_pwrdownmsgseq="C_LONGLONG_UINT,               .val_u=0                    }
#define PARA_G6_CACHSIZE        {"customer:g6/g6_cachsize="C_LONGLONG_UINT,                    .val_u=5                    }
#define PARA_G6_SEID_SFR        {"customer:g6/g6_seid_sfr="C_STRING,                           .val_s={""}                 }
#define PARA_G6_SE_INIT_FLAG    {"customer:g6/g6_se_init_flag="C_LONGLONG_UINT,                .val_u=0                    }
#define PARA_G6_SE_ID           {"customer:g6/g6_seid="C_STRING,                               .val_s={"1234567812345678"} }
#define PARA_G6_SE_STATU        {"customer:g6/g6_se_status="C_LONGLONG_UINT,                   .val_u=0}
#define PARA_G6_SE_ADAPTIVE     {"customer:g6/g6_se_adaptive="C_LONGLONG_UINT,                 .val_u=0                    }

#define PARA_G6_ACTIVE_FLAG    {"customer:g6/g6_active_flag="C_LONGLONG_UINT,                  .val_u=0            }
#define PARA_G6_ACTIVE_URL     {"customer:g6/g6_active_url="C_STRING,                          .val_s={""}         }
#define PARA_G6_ACTIVE_PORT    {"customer:g6/g6_active_port="C_LONGLONG_UINT,                  .val_u=0            }
#define PARA_G6_ACTIVE_INTV    {"customer:g6/g6_active_intv="C_LONGLONG_UINT,                  .val_u=0            }

#define PARA_ECALL_NUMBER       {"customer:xcall/ecall_number="C_STRING,                      .val_s={"01057071491"}}
#define PARA_BCALL_NUMBER       {"customer:xcall/bcall_number="C_STRING,                      .val_s={"4008199199"}} 
#define PARA_ICALL_NUMBER       {"customer:xcall/icall_number="C_STRING,                      .val_s={"4008199199"}} 

//#define PARA_ECU_SUPPLY_ID      {"sys:dev/ecu_supply_id="C_STRING,                            .val_s={"270062"} } 
// #define PARA_GL10_URL           {"customer:gl10/url="C_STRING,                          .val_s="gcv.geelycv.com"                      }
// #define PARA_GL10_PORT          {"customer:gl10/port="C_LONGLONG_UINT,                  .val_u=19006                                  }
// #define PARA_GL10_INTV          {"customer:gl10/intv="C_LONGLONG_UINT,                  .val_u=10                                     }
// #define PARA_GL10_TIMEOUT       {"customer:gl10/timeout="C_LONGLONG_UINT,               .val_u=10                                     }
// //#define PARA_GL10_BARCODE       {"customer:gl10/barcode="C_STRING,                      .val_s="00000000000000000000000"              }
// #define PARA_GL10_SELF_SN1      {"customer:gl10/self_def_sn1="C_STRING,                 .val_s="00000000000000000000000"              }
// #define PARA_GL10_SELF_SN2      {"customer:gl10/self_def_sn2="C_LONGLONG_UINT,          .val_u= 0              }
// #define PARA_GL10_COMVERSION    {"customer:gl10/comversion="C_STRING,                 .val_s= "0100001001"              }
// #define PARA_GL10_VEHI_FAC      {"customer:gl10/vehi_fac="C_LONGLONG_UINT,              .val_u= 0              }
// #define PARA_GL10_VEHI_TYPE     {"customer:gl10/vehi_type="C_LONGLONG_UINT,              .val_u= 1              }
// #define PARA_GL10_OEMSN         {"customer:gl10/oemsn="C_STRING,                        .val_s= "0000"              }
// #define PARA_GL10_SERVER_CHK    {"customer:gl10/server_chk="C_LONGLONG_UINT,                       .val_u=0}
// #define PARA_GL10_ACTIVE        {"customer:gl10/active="C_LONGLONG_UINT,                       .val_u=0}

#define PARA_PCC_DEV_ID         {"customer:pcc/dev_id="C_STRING,                                 .val_s={"0"}} /**/   
#define PARA_PCC_LICENCE_REQ    {"customer:pcc/DHU_PCCLicence_Req="C_LONGLONG_UINT,              .val_u=0}

// #define PARA_GL20_URL              {"customer:gl20_tsp/url="C_STRING,                           .val_s={"gcvtsp-mqtt-nopki.geely.com"}}
// #define PARA_GL20_PORT             {"customer:gl20_tsp/port="C_LONGLONG_UINT,                   .val_u=40003}
// #define PARA_GL20_SINGLE_URL       {"customer:gl20_tsp/single_url="C_STRING,                    .val_s={"gcvtsp-mqtt-single.geely.com"}}   
// #define PARA_GL20_SINGLE_PORT      {"customer:gl20_tsp/single_port="C_LONGLONG_UINT,            .val_u=40001}
// #define PARA_GL20_DOUBLE_URL       {"customer:gl20_tsp/double_url="C_STRING,                    .val_s={"gcvtsp-mqtt-dual.geely.com"}}  
// #define PARA_GL20_DOUBLE_PORT      {"customer:gl20_tsp/double_port="C_LONGLONG_UINT,            .val_u=40000}
// #define PARA_GL20_ACTIVE_FLAG      {"customer:gl20_tsp/active_flag="C_LONGLONG_UINT,            .val_u=0}
// #define PARA_GL20_USR              {"customer:gl20_tsp/usr="C_STRING,                           .val_s={"geely"}}
// #define PARA_GL20_PSWD             {"customer:gl20_tsp/pswd="C_STRING,                          .val_s={"Geely@$2019"}} 
// #define PARA_GL20_TMOUT            {"customer:gl20_tsp/timeout="C_LONGLONG_UINT,                .val_u=5000}
// #define PARA_GL20_RECHARGE_VOLVAL  {"customer:gl20_tsp/recharge_volval="C_LONGLONG_UINT,        .val_u=230} // µÍµçÑ¹±¨¾¯ãÐÖµ
// #define PARA_GL20_EXCAN_FILE_SIZE  {"customer:gl20_tsp/excan_file_size="C_LONGLONG_UINT,        .val_u=65536}
// #define PARA_GL20_VEHI_NAME        {"customer:gl20_tsp/vehicle_name="C_STRING,                  .val_s={"00"}}
// #define PARA_GL20_UPGRADE_URL      {"customer:gl20_tsp/upgrade_url="C_STRING,                   .val_s={"00"}}
// #define PARA_GL20_LINK_TYPE        {"customer:gl20_tsp/link_type="C_LONGLONG_UINT,              .val_u=0}
// #define PARA_GL20_CARLOCK_SEQID    {"customer:gl20_tsp/carlock_seqid="C_STRING,                 .val_s={"0000000000000000000"}}
// #define PARA_GL20_CARLOCK_WAIT_RESP    {"customer:gl20_tsp/carlock_wait_resp="C_LONGLONG_UINT,  .val_u= 0}
// #define PARA_GL20_CARLOCK_WAIT_TIMES   {"customer:gl20_tsp/carlock_wait_times="C_LONGLONG_UINT, .val_u= 0}
// #define PARA_GL20_TBOXLOG_UPLOAD_PATH  {"customer:gl20_tsp/tboxlog_upload_path="C_STRING,     .val_s= "0"}
// #define PARA_GL20_RPT_INTERVAL     {"customer:gl20_tsp/rpt_interval="C_LONGLONG_UINT,         .val_u=10}
// #define PARA_GL20_DIGITALKEY_CONF  {"customer:gl20_tsp/digitalkey_lockunlock_conf="C_LONGLONG_UINT, .val_u=0}
// #define PARA_GL20_SET_CERTST       {"customer:gl20_tsp/set_certst="C_LONGLONG_UINT, .val_u=0}
// #define PARA_GL20_SELFDIAG_ST      {"customer:gl20_tsp/selfdiag_st="C_LONGLONG_UINT,            .val_u=0}
// #define PARA_GL20_LIFETIME_ST      {"customer:gl20_tsp/lifetime_st="C_LONGLONG_UINT,            .val_u=0}
// #define PARA_GL20_LOCATION_SERICES_ST  {"customer:gl20_tsp/location_services_st="C_LONGLONG_UINT,            .val_u=0}
// #define PARA_GL20_CERT_PLAT     {"customer:gl20_tsp/cert_plat="C_LONGLONG_UINT,            .val_u=0}
// #define PARA_GL20_INTECHARG_VOLVAL {"customer:gl20_tsp/intecharg_volval="C_LONGLONG_UINT,       .val_u=247} // ÖÇÄÜ²¹µçãÐÖµ


#define PARA_VEHICLE_NAME       {"customer:uds/Vehicle_Name="C_STRING,                        .val_s={"N72"}} //0xF112 [8]
#define PARA_VEHC_MANFAC_PARTNUM {"customer:uds/Vehc_ManFac_PartNum="C_STRING,                 .val_s={"0000000000000000"}}//0xF18E [16]
#define PARA_PROG_COUNT         {"customer:uds/Prog_Count="C_LONGLONG_UINT,                   .val_u=0}//0x0200[1]
#define PARA_PROG_ATTEMP_COUNT  {"customer:uds/Prog_Attemp_Count="C_LONGLONG_UINT,            .val_u=0}//0x0201[1]
#define PARA_CONFIG_CODE_BK4    {"customer:uds/Backup_config_infor4="C_STRING,                .val_s={"0"}}//0xDFEC[1]
#define PARA_CONFIG_CODE_BK3    {"customer:uds/Backup_config_infor3="C_STRING,                .val_s={"0"}}//0xDFED[1]
#define PARA_CONFIG_CODE_BK2    {"customer:uds/Backup_config_infor2="C_STRING,                .val_s={"0"}}//0xDFEE[1]
#define PARA_CONFIG_CODE_BK1    {"customer:uds/Backup_config_infor1="C_STRING,                .val_s={"0"}}//0xDFEF[1]
#define PARA_SE_CHIP_ID         {"customer:SE/CHIP_ID="C_STRING,                              .val_s={"0"}}//0x7328[16]
#define PARA_SE_PUB_KEY         {"customer:SE/SE_PUB_KEY="C_STRING,                           .val_s={"0"}}//0x7330[64]
#define PARA_SE_SE_TYPE         {"customer:SE/SE_TYPE="C_STRING,                               .val_s={"SM2"}}//0x7331[20]
#define PARA_SE_SEID_PREFIX     {"customer:SE/SEID_PREFIX="C_STRING,                          .val_s={"000"}}//0x7350[3]
#define PARA_UDS_CONF_PATH      {"customer:uds/uds_conf_path="C_STRING,                       .val_s={"/oemapp/current/data/image/uds.conf"}}
#define PARA_SIM_ICCID          {"customer:sim/sim_card_iccid="C_STRING,                           .val_s={"00000000000000000000"} /*[20] 0x4604**/ }//0x732D 1
#define PARA_SIM_IMSI           {"customer:sim/imsi="C_STRING,                                     .val_s={0}}//0x7326[15]
#define PARA_SIM_IMEI           {"customer:sim/imei="C_STRING,                                     .val_s={0}}//0x7326[15]
#define PARA_SIM_MSISDN         {"customer:sim/msisdn="C_STRING,                                   .val_s={0}}//0x7327[13]
#define PARA_SIM_STATUS         {"customer:sim/SIM_Card_St="C_LONGLONG_UINT,                       .val_u=0}
#define PARA_NET_NW_MODE        {"customer:net/nw_mode="C_LONGLONG_UINT,                           .val_u=0x50}
#define PARA_XCALL_MAX_NUM      {"customer:xcall/max_num="C_LONGLONG_UINT,                         .val_u= 30}

/*/usrdata/tbox_cfg/param/cycle_paramer.json*/
/**************************************************************************************************************************************/
#define PARA_BOOT_SW_VERSION    {"cycle:version/boot_sw_ver="C_STRING,                          .val_s={"7.6"}} 
#define PARA_SUPP_CALI_SW_VER   {"cycle:version/Supp_Cali_sw_ver="C_STRING,                     .val_s={"CV001.001"}} 
#define PARA_VERSION_MCU_APP    {"cycle:version/mcu_app="C_STRING,                              .val_s={"SW000.0001"}}
#define PARA_VERSION_MCU_CORE   {"cycle:version/mcu_core="C_STRING,                             .val_s={"SW000.0001"}}
#define PARA_VERSION_MCU_BOOT   {"cycle:version/mcu_boot="C_STRING,                             .val_s={"SW000.0001"}}
#define PARA_TBOX_BTE_VER       {"cycle:version/ble_version="C_STRING,                          .val_s={"SW001.001"}}
#define PARA_VERSION_TB_UPG     {"cycle:version/tb_upg="C_STRING,                             .val_s={"0"}}
#define PARA_VERSION_TB_OTA_PROXY   {"cycle:version/tb_ota_proxy="C_STRING,                   .val_s={""}}

#define PARA_CFG_ITEM_FOTON_URL        {"customer:config/FOTON_serverurl="C_STRING,.val_s={"gate.itink.com.cn"}}
#define PARA_CFG_ITEM_FOTON_PORT       {"customer:config/FOTON_serverport="C_LONGLONG_UINT, .val_u= 10033}
#define PARA_CFG_ITEM_FOTON_INTERVAL   {"customer:config/FOTON_reportinterval="C_LONGLONG_UINT, .val_u= 10}
#define PARA_CFG_ITEM_FOTON_REGINTV    {"customer:config/FOTON_logininterval="C_LONGLONG_UINT, .val_u= 30}
#define PARA_CFG_ITEM_FOTON_TIMEOUT    {"customer:config/FOTON_networktimeout="C_LONGLONG_UINT, .val_u= 5}

#define PARA_GB32960_REGSEQ     {"cycle:gb32960/gb32960_regseq="C_LONGLONG_UINT,              .val_u=5                                  }
#define PARA_G6_TSP_REGSEQ      {"cycle:g6_tsp/tbox_tsp_regseq="C_LONGLONG_UINT,              .val_u=0                                  }
#define PARA_G6_ONLINE          {"customer:g6_tsp/online="C_LONGLONG_UINT,                    .val_u=0                                  }
#define PARA_FOTON_ONLINE       {"customer:ft_tsp/online="C_LONGLONG_UINT,                    .val_u=0                                  }
#define PARA_AEBS_TSP_FLOWID    {"customer:ft_tsp/aebs_flowid="C_LONGLONG_UINT,               .val_u= 0                                 }


// #define PARA_GL10_TSP_REGSEQ    {"cycle:gl10_tsp/gl10_tsp_regseq="C_LONGLONG_UINT,           .val_u=0                                }
// #define PARA_GL20_TSP_REGSEQ    {"cycle:gl20_tsp/tbox_tsp_regseq="C_LONGLONG_UINT,           .val_u=0                                }
// #define PARA_GL20_ONLINE        {"customer:gl20_tsp/online="C_LONGLONG_UINT,                 .val_u=0                                }
// #define PARA_GL10_ONLINE        {"customer:gl10_tsp/online="C_LONGLONG_UINT,                 .val_u=0                                }
// #define PARA_PKI_CERT_CANNST    {"customer:gl20_tsp/PKI_CERT_CANNST="C_LONGLONG_UINT,        .val_u=0                                }

#define PARA_UPG_STATU          {"cycle:upg/upgrade_status="C_STRING,                         .val_s={"00"} /*[01] 0x0100  [hex:0] */   }
#define PARA_OTA_UPG            {"cycle:upg/ota_upgrade="C_STRING,                            .val_s={"00"} /*[01] 0x0108  [hex:0] */   }
#define PARA_NET_MODLE_STATE    {"tmp:net/5G_Molde_state="C_LONGLONG_UINT,                       .val_u=0}
#define PARA_NET_REG_STATE      {"tmp:net/reg_state="C_LONGLONG_UINT,                       .val_u=0}//
#define PARA_NET_TYPE           {"tmp:net/net_type="C_LONGLONG_UINT,                        .val_u=0}//
#define PARA_NET_APN1_ACT       {"tmp:net/net_apn1_active="C_LONGLONG_UINT,                        .val_u=0}//
#define PARA_NET_APN2_ACT       {"tmp:net/net_apn2_active="C_LONGLONG_UINT,                        .val_u=0}//
#define PARA_NET_APN3_ACT       {"tmp:net/net_apn3_active="C_LONGLONG_UINT,                        .val_u=0}//
#define PARA_NET_APN4_ACT       {"tmp:net/net_apn4_active="C_LONGLONG_UINT,                        .val_u=0}
#define PARA_NET_APN1_IP        {"tmp:net/net_apn1_ip="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN1_IFACE     {"tmp:net/net_apn1_iface="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN1_DNS        {"tmp:net/net_apn1_dns="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN1_GW        {"tmp:net/net_apn1_gw="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN2_IP        {"tmp:net/net_apn2_ip="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN2_IFACE        {"tmp:net/net_apn2_iface="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN2_DNS        {"tmp:net/net_apn2_dns="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN2_GW        {"tmp:net/net_apn2_gw="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN3_IP        {"tmp:net/net_apn3_ip="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN3_IFACE        {"tmp:net/net_apn3_iface="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN3_DNS        {"tmp:net/net_apn3_dns="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN3_GW        {"tmp:net/net_apn3_gw="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN4_IP        {"tmp:net/net_apn4_ip="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN4_IFACE        {"tmp:net/net_apn4_iface="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN4_DNS        {"tmp:net/net_apn4_dns="C_STRING,                        .val_s={0}}//
#define PARA_NET_APN4_GW        {"tmp:net/net_apn4_gw="C_STRING,                        .val_s={0}}//
#define PARA_NET_SINGAL_LEVEL   {"tmp:net/singal_level="C_LONGLONG_UINT,                    .val_u=0}//
#define PARA_NET_SINGAL_STRENGTH {"tmp:net/signal_strength="C_LONGLONG_UINT,                 .val_u=0}
#define PARA_NET_NET_RSRQ       {"tmp:net/rsrq="C_LONGLONG_UINT,                 .val_u=0}
#define PARA_NET_AT_CFUN_VAL     {"tmp:net/at_cfun="C_LONGLONG_UINT,                            .val_u=0}
#define PARA_NET_SMS_WAKEUP     {"tmp:net/sms_wakeup="C_LONGLONG_UINT,                      .val_u=0}
#define PARA_NET_SMS_WAKEUP_T     {"tmp:net/sms_wakeup_hold_timer="C_LONGLONG_UINT,         .val_u=0}
#define PARA_NET_AT_CFUN_SW     {"tmp:net/at_cfun_switch="C_LONGLONG_UINT,                            .val_u=0}

#define PARA_NET_NW_OPERATOR     {"cycle:net/operator_mcc_mnc="C_STRING,         .val_s={0}}
#define PARA_BATTERY_STATUS     {"cycle:diag/Battery_Status="C_LONGLONG_UINT,               .val_u=0}
//#define PARA_MODULE_STATUS      {"cycle:diag/5G_Module_Status="C_LONGLONG_UINT,             .val_u=0}
//#define PARA_MOBILE_NET_STATUS  {"cycle:diag/5G_Status="C_LONGLONG_UINT,                    .val_u=0}

#define PARA_PKI_CERT_REQ       {"cycle:diag/PKI_CERT_REQ="C_LONGLONG_UINT,                .val_u=0}
// #define PARA_PKI_P10_REQ        {"cycle:diag/PKI_P10_REQ="C_LONGLONG_UINT,                 .val_u=0}
// #define PARA_GL10_REGSEQ        {"cycle:gl10/gl10_regseq="C_LONGLONG_UINT,           .val_u=0                                  }
// #define PARA_GL10_UPG_CN        {"cycle:gl10/upg_couter="C_LONGLONG_UINT,           .val_u=0                                  }
// #define PARA_GL10_ODO           {"cycle:gl10/odo="C_LONGLONG_UINT,           .val_u=0                                  }

#define PARA_G6_ODO             {"cycle:g6/odo="C_LONGLONG_UINT,           .val_u=0                                  }

#define PARA_GB32960_FUEL       {"cycle:gb32960/fuelcell_new="C_LONGLONG_UINT,           .val_u=0                                 }

#define PARA_UPG_ERR_REASONS    {"cycle:uds/upgrade_status="C_LONGLONG_INT,                   .val_i=0                               }



#define PARA_DHU_COMM_STS      {"tmp:diag/DHU_comm_Sts="C_LONGLONG_UINT,                .val_u=0}//0x7351[1]
#define PARA_PHY_LNK_STS       {"tmp:diag/PHY_Link_Sts="C_LONGLONG_UINT,                .val_u=0}//0x7351[1]
#define PARA_EMMC_STS          {"tmp:mcuproxy/EMMC_Sts="C_LONGLONG_UINT,                    .val_u=0}//0x7351[1]
#define PARA_IMU_STS           {"tmp:mcuproxy/IMU_Sts="C_LONGLONG_UINT,                     .val_u=0}//0x7351[1]
#define PARA_MAIN_ANT_STS      {"tmp:mcuproxy/Main_Ant_Sts="C_LONGLONG_UINT,                .val_u=0}//0x7351[1]
#define PARA_GPS_ANT_STS       {"tmp:mcuproxy/GPS_ANT_Sts="C_LONGLONG_UINT,                 .val_u=0}//0x7351[1]
#define PARA_SEC_ANT_STS       {"tmp:mcuproxy/SEC_ANT_Sts="C_LONGLONG_UINT,                 .val_u=0}//0x7351[1]


#define PARA_TBOX_ON            {"tmp:tbox/on_kl15="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_ACC           {"tmp:tbox/acc_kl75="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_OVER_VOLT     {"tmp:tbox/OverVoltage="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_LOW_VOLT      {"tmp:tbox/LowVoltage="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_PM_KL30       {"tmp:tbox/pm_kl30="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_USB           {"tmp:tbox/usb_state="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_ADB           {"tmp:tbox/adb_state="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_MCU_BLECONNECT     {"tmp:tbox/ble_connect="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_5G_ANT_SLAVE  {"tmp:tbox/5G_ANT_slave="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_MIMO_ANT1     {"tmp:tbox/MIMO_ANT1="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_MIMO_ANT2     {"tmp:tbox/MIMO_ANT2="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_BATT_STATE    {"tmp:tbox/batt_state="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_BTE_STATE     {"tmp:tbox/ble_state="C_LONGLONG_UINT,                   .val_u=0                               }
#define PARA_TBOX_CAN1_BUSOFF   {"tmp:tbox/can1_busoff="C_LONGLONG_UINT,                            .val_u=0                               }
#define PARA_TBOX_CAN2_BUSOFF   {"tmp:tbox/can2_busoff="C_LONGLONG_UINT,                            .val_u=0                               }
#define PARA_TBOX_CAN3_BUSOFF   {"tmp:tbox/can3_busoff="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_CAN1_BUSOFF_SLOW   {"tmp:tbox/can1_busoff_slow="C_LONGLONG_UINT,                            .val_u=0                               }
#define PARA_TBOX_CAN2_BUSOFF_SLOW   {"tmp:tbox/can2_busoff_slow="C_LONGLONG_UINT,                            .val_u=0                               }
#define PARA_TBOX_CAN3_BUSOFF_SLOW   {"cycle:tbox/can3_busoff_slow="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_ECALL_BTN_EVENT   {"tmp:tbox/ecall_btn_event="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_ECALL_BTN_FAULT   {"tmp:tbox/ecall_btn_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_SPK_FAULT         {"tmp:tbox/SPK_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_MIC_FAULT         {"tmp:tbox/MIC_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_BLE_S1_FAULT   {"tmp:tbox/BLE_S1_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_BLE_S2_FAULT   {"tmp:tbox/BLE_S2_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_BLE_S3_FAULT   {"tmp:tbox/BLE_S3_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_MCU_SE_FAULT   {"tmp:tbox/MCU_SE_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_MCU_BATT_VOL   {"tmp:tbox/MCU_batt_volt="C_LONGLONG_UINT,                    .val_u=0      }  //新增
#define PARA_TBOX_MCU_BATT_TEMP   {"tmp:tbox/MCU_batt_temp="C_LONGLONG_UINT,                    .val_u=0      } //新增
#define PARA_SRS_PHY_EVENT      {"tmp:vehice/srs_phy_event="C_LONGLONG_UINT,                       .val_u=0       }
#define PARA_TBOX_CAN1_ST   {"tmp:tbox/can1_st="C_LONGLONG_UINT,                            .val_u=0                               }
#define PARA_TBOX_CAN2_ST   {"tmp:tbox/can2_st="C_LONGLONG_UINT,                            .val_u=0                               }
#define PARA_TBOX_CAN3_ST   {"tmp:tbox/can3_st="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_BLE_M_RSSI   {"tmp:tbox/ble_m_st="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_BLE_S1_RSSI   {"tmp:tbox/ble_s1_st="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_BLE_S2_RSSI   {"tmp:tbox/ble_s2_st="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_POWER_MODE         {"tmp:tbox/power_mode="C_LONGLONG_UINT,                           .val_u=0 }
#define PARA_OTA_MODE           {"cycle:upg/ota_mode="C_LONGLONG_UINT,                             .val_u=0} //OTA模式 0:空闲 1:刷写 2:读版本 3:远控 4:远程诊断
#define PARA_OTA_WAKE_TIMEOUT   {"cycle:upg/ota_wake_timeout="C_LONGLONG_UINT,                             .val_u=0}
#define PARA_OTA_START_TIME     {"cycle:upg/ota_start_time="C_LONGLONG_UINT,                             .val_u=0}
#define PARA_OTA_Scheduled_Wake_TIME     {"cycle:upg/ota_sched_wake_time="C_LONGLONG_UINT,                             .val_u=0}
#define PARA_TBOX_THEFT_ST   {"tmp:tbox/theft_st="C_LONGLONG_UINT,                           .val_u=0             }

#define PARA_TBOX_MCU_WAKESRC   {"tmp:tbox/mcu_wakesrc="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_MCU_CANNM     {"tmp:tbox/mcu_cannm="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_KL30_VOLT     {"tmp:tbox/kl30_volt="C_LONGLONG_UINT,                             .val_u=0               }
#define PARA_DHU_ECALL_EVENT    {"tmp:vehice/dhu_event_ecall="C_LONGLONG_UINT,                     .val_u=0       }
#define PARA_DHU_BCALL_EVENT    {"tmp:vehice/dhu_event_bcall="C_LONGLONG_UINT,                     .val_u=0       }
#define PARA_DHU_ICALL_EVENT    {"tmp:vehice/dhu_event_icall="C_LONGLONG_UINT,                     .val_u=0       }
#define PARA_DHU_XCALL_Dial_REQ {"tmp:vehice/dhu_event_calldial="C_LONGLONG_UINT,                  .val_u=0 }

#define PARA_ACU_CRASH_EVENT    {"tmp:vehice/acu_crash_event="C_LONGLONG_UINT,                       .val_u=0       }
#define PARA_BCALL_STATE        {"tmp:tbox/bcall_state="C_LONGLONG_UINT,                       .val_u=0       }
#define PARA_ECALL_STATE        {"tmp:tbox/ecall_state="C_LONGLONG_UINT,                       .val_u=0       }
#define PARA_ICALL_STATE        {"tmp:tbox/icall_state="C_LONGLONG_UINT,                       .val_u=0       }
#define PARA_XCALL_CUR_NUM      {"tmp:xcall/cur_num="C_LONGLONG_UINT,                         .val_u= 0}
/*UDS 20230627*/
//22 DID
#define PARA_PHY_SQI_THOLD          {"cycle:phy/sqi_threshold="C_LONGLONG_UINT,                       .val_u=0}
#define PARA_PHY_POL_DETE_STATE     {"cycle:phy/polarity_detect_state="C_LONGLONG_UINT,               .val_u=0}
#define PARA_PHY_MAC_ADD            {"cycle:phy/mac_address="C_STRING,                                .val_s="0"}
#define PARA_PHY_SIG_LINE_OPEN      {"cycle:phy/signal_lines_open ="C_LONGLONG_UINT,                  .val_u=0}
#define PARA_PHY_MAS_STATE          {"cycle:phy/Master_state="C_LONGLONG_UINT,                        .val_u=0}
#define PARA_PHY_TEST_MODE_STATE    {"cycle:phy/test_mode_state="C_LONGLONG_UINT,                     .val_u=0}

#define PARA_GPS_MODULE_STATE     {"cycle:gnss/GPS_module_state="C_LONGLONG_UINT,                   .val_u=0}
#define PARA_GPS_LOCA_STATE       {"cycle:gnss/GPS_locating_state="C_LONGLONG_UINT,                 .val_u=0}
//#define PARA_POWER_MODE           {"cycle:diag/power_mode="C_LONGLONG_UINT,                         .val_u=0}
#define PARA_TBOX_STATU           {"cycle:diag/tbox_status="C_LONGLONG_UINT,                        .val_u=0}
//#define PARA_RM_CONTROL_STATU     {"cycle:diag/remote_control_status="C_LONGLONG_UINT,              .val_u=1}     //Ä¬ÈÏ
//#define PARA_RM_LOCK_CONTROL_STATU        {"cycle:carlock/remote_lock_control_status="C_LONGLONG_UINT, .val_u=1}  //Ä¬ÈÏ
#define PARA_TAMPER_SWITCH        {"cycle:diag/tamper_switch="C_LONGLONG_UINT,                      .val_u=1}     //Ä¬ÈÏ
#define PARA_GB_CHECK_STATU       {"cycle:diag/GB32960_check_status="C_LONGLONG_UINT,               .val_u=0}     //Ä¬ÈÏ
#define PARA_GB_CHECK_ERROR_CODE          {"cycle:diag/GB32960_check_error_code="C_STRING,          .val_s="0"}   //Ä¬ÈÏ

#define PARA_PROTOCOL             {"cycle:diag/protocol="C_LONGLONG_UINT,                           .val_u=0}     //Ä¬ÈÏ
#define PARA_WRT_SK_STATU         {"cycle:diag/write_sk_statu="C_LONGLONG_UINT,                     .val_u=0}
#define PARA_BLUE_KEY_STATU       {"cycle:diag/blue_key_statu="C_LONGLONG_UINT,                     .val_u=0}
#define PARA_P10_REQ_CERTL        {"cycle:MES_P10_REQ_CERT="C_STRING,                               .val_s="00"}//暂时返回0，后面添加标志位

//19 DTC
#define PARA_TBOX_4G_STATE        {"cycle:diag/4G_state="C_LONGLONG_UINT,                           .val_u=0}
#define PARA_TBOX_SOS_ERROR       {"cycle:diag/sos_key_error="C_LONGLONG_UINT,                      .val_u=0}//sos按键故障
#define PARA_TBOX_ADCS_LINK       {"cycle:diag/adcs_link="C_LONGLONG_UINT,                          .val_u=0}
#define PARA_TBOX_CDCS_LINK       {"cycle:diag/cdcs_link="C_LONGLONG_UINT,                          .val_u=0}
#define PARA_ETH                  {"cycle:diag/eth="C_LONGLONG_UINT,                                .val_u=0}
#define PARA_ETH_LOSS             {"cycle:diag/eth_loss="C_LONGLONG_UINT,                           .val_u=0}
#define PARA_ETH_SQL              {"cycle:diag/eth_sql="C_LONGLONG_UINT,                            .val_u=0}
#define PARA_ETH_TCP              {"cycle:diag/eth_tcp="C_LONGLONG_UINT,                            .val_u=0}
#define PARA_ETH_OPEN             {"cycle:diag/eth_open="C_LONGLONG_UINT,                           .val_u=0}
#define PARA_ETH_SHORT            {"cycle:diag/eth_short="C_LONGLONG_UINT,                          .val_u=0}
#define PARA_DTC_PKI_CER_APPLY_FAULT            {"tmp:tbox/pki_cer_apply_fault="C_LONGLONG_UINT,        .val_u=0                               }   //9C1500
#define PARA_DTC_PKI_CHECK_SELF_RESULT          {"tmp:tbox/pki_check_self_result="C_LONGLONG_UINT,      .val_u=0                               }   //9C1600
#define PARA_DTC_PKI_TWO_WAY_AUTH_FAULT         {"tmp:tbox/pki_two_way_auth_fault="C_LONGLONG_UINT,     .val_u=0                               }   //9C1700
#define PARA_DTC_PKI_CA_FAULT                   {"tmp:tbox/pki_ca_fault="C_LONGLONG_UINT,             	.val_u=0                               }   //9C1800
#define PARA_DTC_PKI_ONE_WAY_AUTH_FAULT         {"tmp:tbox/pki_one_way_auth_fault="C_LONGLONG_UINT,     .val_u=0                               }   //9C1900

//2E DID
#define PARA_WRT_SK               {"customer:diag/write_sk="C_STRING,                                  .val_s="4F4E4D494B5253555666668888888888"}
#define PARA_ERA_SK               {"customer:diag/erase_sk="C_STRING,                                  .val_s="0"}
/*UDS 20230627 END*/
#define PARA_FACTORY_MODEL        {"customer:diag/factory_model="C_LONGLONG_UINT,                      .val_u=1}

#define PARA_TBOX_TSP_LINK01_STATUS      {"tmp:tboxtsp/link01_status="C_LONGLONG_UINT,            .val_u=0                                  }
#define PARA_TBOX_TSP_LINK02_STATUS     {"tmp:tboxtsp/link02_status="C_LONGLONG_UINT,           .val_u=0                                  }
#define PARA_TBOX_TSP_LINK03_STATUS     {"tmp:tboxtsp/link03_status="C_LONGLONG_UINT,           .val_u=0                                  }
#define PARA_TBOX_TSP_LINK04_STATUS     {"tmp:tboxtsp/link04_status="C_LONGLONG_UINT,           .val_u=0                                  }

#define PARA_WIFI_AP_CONNSTS     {"tmp:tbox/ap_connstatus="C_LONGLONG_UINT,           .val_u=0                                  }
#define PARA_WIFI_STA_CONNSTS     {"tmp:tbox/sta_connstatus="C_LONGLONG_UINT,           .val_u=0                                  }

//tsp 2.0参数保存*/
#define PARA_GL20_SOC                   {"cycle:tsp20/soc_val="C_LONGLONG_UINT,                   .val_u=0}
#define PARA_GL20_SOH                   {"cycle:tsp20/soh_val="C_LONGLONG_UINT,                   .val_u=0}
#define PARA_GL20_BATTERY_LEVEL         {"cycle:tsp20/battery_level="C_LONGLONG_UINT,                   .val_u=0}  //单位*10；
#define PARA_GL20_DTE_BATTERY           {"cycle:tsp20/dte_battery="C_LONGLONG_UINT,                   .val_u=0}
#define PARA_GL20_DTE_FUEL              {"cycle:tsp20/dte_fuel="C_LONGLONG_UINT,                   .val_u=0}
#define PARA_GL20_FUEL_LEVEL            {"cycle:tsp20/fuel_level="C_LONGLONG_UINT,                   .val_u=0}

typedef void (*moduleParamer_ParamerChange_subscribe_cb_f)(const uint8_t *data, uint32_t *data_len);

int32_t moduleParamer_register_client(char *client_name);
int32_t moduleParamer_ParamerSetOpt_call(const uint8_t *data, uint32_t data_len, uint8_t broad_flag);
int32_t moduleParamer_ParamerSet_call(const uint8_t *data, uint32_t data_len);
int32_t moduleParamer_ParamerGet_call(const uint8_t *in_data, uint32_t data_len, uint8_t *out_data);
int32_t moduleParamer_ParamerSync_call(const uint8_t *data, uint32_t data_len);
int32_t moduleParamer_ParamerChange_subscribe(moduleParamer_ParamerChange_subscribe_cb_f cb);
#ifdef __cplusplus
}
#endif

#endif // ModuleParamer_CLIENTIMPL_HPP_





