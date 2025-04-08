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

/*/usrdata/tbox_cfg/param/sys_paramer.json*/
/**************************************************************************************************************************************/
#define PARA_SN                 {"sys:dev/sn="C_STRING,                                       .val_s={"0"}              }
#define PARA_VIN                {"sys:dev/tbox_vin="C_STRING,                                 .val_s={"0"} /*0xF190 [17]**/    }
#define PARA_APN1               {"sys:apn/tbox_apn1="C_STRING,                                .val_s={"0"} /*"APN/USR/PWR;UG;DNS:;LIST"*/            }  
#define PARA_APN2               {"sys:apn/tbox_apn2="C_STRING,                                .val_s={"0"} /*"APN/USR/PWR;UG;DNS:;LIST"*/          }
#define PARA_APN3               {"sys:apn/tbox_apn3="C_STRING,                                .val_s={"0"} }
#define PARA_APN4               {"sys:apn/tbox_apn4="C_STRING,                                .val_s={"0"} }
#define PARA_VEHICLE_VER_NUM    {"sys:dev/vehicle_version_num="C_STRING,                      .val_s={"V001.000.0000[.001]"}}//车辆版本号编号

#define PARA_DIAG_ECU_SN        {"sys:dev/ecu_serial_number="C_STRING,                        .val_s={"00000001"}}
#define PARA_PART_NUMBER        {"sys:dev/part_number="C_STRING,                              .val_s={"9900220026"}} 
#define PARA_ECU_SUPPLY_ID      {"sys:dev/ecu_supply_id="C_STRING,                            .val_s={"270062"} } 
#define PARA_MANUFAC_DATE       {"sys:dev/manufac_date="C_STRING,                             .val_s={"20230101"}} 
#define PARA_ECU_NAME           {"sys:dev/System_Name="C_STRING,                              .val_s={"TBOX"}}
#define PARA_DBC_PATH           {"sys:dev/dbc_path="C_STRING,                                 .val_s={"/oemapp/current/data/dbc/default.dbc"}} 
/**************************************************************************************************************************************/
#define PARA_PROG_CONFIG_DATE   {"sys:uds/Prog_Config_Date="C_STRING,                  .val_s={"20000101"}}
#define PARA_MF_ECU_HW_VER      {"sys:uds/Manufac_ECU_HW_Ver="C_STRING,                .val_s={"HW001.001"}}
#define PARA_MF_ECU_SW_VER      {"sys:uds/Manufac_ECU_SW_Ver="C_STRING,                .val_s={"SW001.001"}}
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
#define PARA_GB32960_PORT       {"customer:gb32960/gb32960_port="C_LONGLONG_UINT,             .val_u=0                         }
#define PARA_GB32960_INTV       {"customer:gb32960/gb32960_intv="C_LONGLONG_UINT,             .val_u=10                               }
#define PARA_GB32960_TMOUT      {"customer:gb32960/gb32960_tmout="C_LONGLONG_UINT,            .val_u=5                                }
#define PARA_GB32960_CACHSIZE   {"customer:gb32960/gb32960_cachsize="C_LONGLONG_UINT,         .val_u=362880                               }
#define PARA_GB32960_DATSAVE    {"customer:gb32960/gb32960_datsize="C_LONGLONG_UINT,          .val_u=5                                }
#define PARA_GB32960_BATCODE    {"customer:gb32960/gb32960_batcode="C_STRING,                 .val_s={"000000000000"}                                }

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

#define PARA_G6_ACTIVE_FLAG    {"customer:g6/g6_active_flag="C_LONGLONG_UINT,                  .val_u=0            }
#define PARA_G6_ACTIVE_URL     {"customer:g6/g6_active_url="C_STRING,                          .val_s={""}         }
#define PARA_G6_ACTIVE_PORT    {"customer:g6/g6_active_port="C_LONGLONG_UINT,                  .val_u=0            }
#define PARA_G6_ACTIVE_INTV    {"customer:g6/g6_active_intv="C_LONGLONG_UINT,                  .val_u=0            }

#define PARA_ECALL_NUMBER       {"customer:xcall/ecall_number="C_STRING,                      .val_s={"4000615566"}                                }
#define PARA_BCALL_NUMBER       {"customer:xcall/ecall_number="C_STRING,                      .val_s={"4000615566"}                                }
#define PARA_ICALL_NUMBER       {"customer:xcall/icall_number="C_STRING,                      .val_s={"4000615566"}   }

#define PARA_GL10_URL           {"customer:gl10/url="C_STRING,                          .val_s="gcv.geelycv.com"                      }
#define PARA_GL10_PORT          {"customer:gl10/port="C_LONGLONG_UINT,                  .val_u=19006                                  }
#define PARA_GL10_INTV          {"customer:gl10/intv="C_LONGLONG_UINT,                  .val_u=10                                     }
#define PARA_GL10_TIMEOUT       {"customer:gl10/timeout="C_LONGLONG_UINT,               .val_u=10                                     }
//#define PARA_GL10_BARCODE       {"customer:gl10/barcode="C_STRING,                      .val_s="00000000000000000000000"              }
#define PARA_GL10_SELF_SN1      {"customer:gl10/self_def_sn1="C_STRING,                 .val_s="00000000000000000000000"              }
#define PARA_GL10_SELF_SN2      {"customer:gl10/self_def_sn2="C_LONGLONG_UINT,          .val_u= 0              }
#define PARA_GL10_COMVERSION    {"customer:gl10/comversion="C_STRING,                 .val_s= "0100001001"              }
#define PARA_GL10_VEHI_FAC      {"customer:gl10/vehi_fac="C_LONGLONG_UINT,              .val_u= 0              }
#define PARA_GL10_VEHI_TYPE     {"customer:gl10/vehi_type="C_LONGLONG_UINT,              .val_u= 1              }
#define PARA_GL10_OEMSN         {"customer:gl10/oemsn="C_STRING,                        .val_s= "0000"              }
#define PARA_GL10_SERVER_CHK    {"customer:gl10/server_chk="C_LONGLONG_UINT,                       .val_u=0}
#define PARA_GL10_ACTIVE        {"customer:gl10/active="C_LONGLONG_UINT,                       .val_u=0}
#define PARA_PCC_DEV_ID         {"customer:pcc/dev_id="C_STRING,                                 .val_s={"0"}} /**/   
#define PARA_PCC_LICENCE_REQ    {"customer:pcc/DHU_PCCLicence_Req="C_LONGLONG_UINT,              .val_u=0}

#define PARA_GL20_URL              {"customer:gl20_tsp/url="C_STRING,                           .val_s={"gcvtsp-mqtt-nopki.geely.com"}}
#define PARA_GL20_PORT             {"customer:gl20_tsp/port="C_LONGLONG_UINT,                   .val_u=40003}
#define PARA_GL20_SINGLE_URL       {"customer:gl20_tsp/single_url="C_STRING,                    .val_s={"gcvtsp-mqtt-single.geely.com"}}   
#define PARA_GL20_SINGLE_PORT      {"customer:gl20_tsp/single_port="C_LONGLONG_UINT,            .val_u=40001}
#define PARA_GL20_DOUBLE_URL       {"customer:gl20_tsp/double_url="C_STRING,                    .val_s={"gcvtsp-mqtt-dual.geely.com"}}  
#define PARA_GL20_DOUBLE_PORT      {"customer:gl20_tsp/double_port="C_LONGLONG_UINT,            .val_u=40000}
#define PARA_GL20_ACTIVE_FLAG      {"customer:gl20_tsp/active_flag="C_LONGLONG_UINT,            .val_u=0}
#define PARA_GL20_USR              {"customer:gl20_tsp/usr="C_STRING,                           .val_s={"geely"}}
#define PARA_GL20_PSWD             {"customer:gl20_tsp/pswd="C_STRING,                          .val_s={"Geely@$2019"}} 
#define PARA_GL20_TMOUT            {"customer:gl20_tsp/timeout="C_LONGLONG_UINT,                .val_u=5000}
#define PARA_GL20_RECHARGE_VOLVAL  {"customer:gl20_tsp/recharge_volval="C_LONGLONG_UINT,        .val_u=230} // µÍµçÑ¹±¨¾¯ãÐÖµ
#define PARA_GL20_EXCAN_FILE_SIZE  {"customer:gl20_tsp/excan_file_size="C_LONGLONG_UINT,        .val_u=65536}
#define PARA_GL20_VEHI_NAME        {"customer:gl20_tsp/vehicle_name="C_STRING,                  .val_s={"00"}}
#define PARA_GL20_UPGRADE_URL      {"customer:gl20_tsp/upgrade_url="C_STRING,                   .val_s={"00"}}
#define PARA_GL20_LINK_TYPE        {"customer:gl20_tsp/link_type="C_LONGLONG_UINT,              .val_u=0}
#define PARA_GL20_CARLOCK_SEQID    {"customer:gl20_tsp/carlock_seqid="C_STRING,                 .val_s={"0000000000000000000"}}
#define PARA_GL20_CARLOCK_WAIT_RESP    {"customer:gl20_tsp/carlock_wait_resp="C_LONGLONG_UINT,  .val_u= 0}
#define PARA_GL20_CARLOCK_WAIT_TIMES   {"customer:gl20_tsp/carlock_wait_times="C_LONGLONG_UINT, .val_u= 0}
#define PARA_GL20_TBOXLOG_UPLOAD_PATH  {"customer:gl20_tsp/tboxlog_upload_path="C_STRING,     .val_s= "0"}
#define PARA_GL20_RPT_INTERVAL     {"customer:gl20_tsp/rpt_interval="C_LONGLONG_UINT,         .val_u=10}
#define PARA_GL20_DIGITALKEY_CONF  {"customer:gl20_tsp/digitalkey_lockunlock_conf="C_LONGLONG_UINT, .val_u=0}
#define PARA_GL20_SET_CERTST       {"customer:gl20_tsp/set_certst="C_LONGLONG_UINT, .val_u=0}
#define PARA_GL20_SELFDIAG_ST      {"customer:gl20_tsp/selfdiag_st="C_LONGLONG_UINT,            .val_u=0}
#define PARA_GL20_LIFETIME_ST      {"customer:gl20_tsp/lifetime_st="C_LONGLONG_UINT,            .val_u=0}
#define PARA_GL20_LOCATION_SERICES_ST  {"customer:gl20_tsp/location_services_st="C_LONGLONG_UINT,            .val_u=0}
#define PARA_GL20_CERT_PLAT     {"customer:gl20_tsp/cert_plat="C_LONGLONG_UINT,            .val_u=0}
#define PARA_GL20_INTECHARG_VOLVAL {"customer:gl20_tsp/intecharg_volval="C_LONGLONG_UINT,       .val_u=247} // ÖÇÄÜ²¹µçãÐÖµ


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
#define PARA_ECU_HW_VERSION     {"cycle:version/ecu_hw_ver="C_STRING,                           .val_s={"HW001.001"}} 
#define PARA_ECU_SW_VERSION     {"cycle:version/ecu_sw_ver="C_STRING,                           .val_s={"SW001.001"}} 
#define PARA_BOOT_SW_VERSION    {"cycle:version/boot_sw_ver="C_STRING,                          .val_s={"BV001.001"}} 
#define PARA_SUPP_CALI_SW_VER   {"cycle:version/Supp_Cali_sw_ver="C_STRING,                     .val_s={"CV001.001"}} 
#define PARA_VERSION_MCU_APP    {"cycle:version/mcu_app="C_STRING,                              .val_s={"SW000.0001"}}
#define PARA_VERSION_MCU_CORE   {"cycle:version/mcu_core="C_STRING,                             .val_s={"SW000.0001"}}
#define PARA_VERSION_MCU_BOOT   {"cycle:version/mcu_boot="C_STRING,                             .val_s={"SW000.0001"}}
#define PARA_TBOX_BTE_VER       {"cycle:version/ble_version="C_STRING,                          .val_s={"SW001.001"}}
#define PARA_VERSION_TB_UPG     {"cycle:version/tb_upg="C_STRING,                             .val_s={"0"}}
#define PARA_VERSION_TB_OTA_PROXY   {"cycle:version/tb_ota_proxy="C_STRING,                   .val_s={""}}

#define PARA_GB32960_REGSEQ     {"cycle:gb32960/gb32960_regseq="C_LONGLONG_UINT,              .val_u=0                                  }
#define PARA_GL10_TSP_REGSEQ    {"cycle:gl10_tsp/gl10_tsp_regseq="C_LONGLONG_UINT,           .val_u=0                                  }
#define PARA_GL20_TSP_REGSEQ    {"cycle:gl20_tsp/tbox_tsp_regseq="C_LONGLONG_UINT,            .val_u=0                                  }
#define PARA_G6_TSP_REGSEQ      {"cycle:g6_tsp/tbox_tsp_regseq="C_LONGLONG_UINT,              .val_u=0                                  }
#define PARA_GL20_ONLINE        {"customer:gl20_tsp/online="C_LONGLONG_UINT,        .val_u=0}
#define PARA_GL10_ONLINE        {"customer:gl10_tsp/online="C_LONGLONG_UINT,        .val_u=0}
#define PARA_G6_ONLINE          {"customer:g6_tsp/online="C_LONGLONG_UINT,          .val_u=0}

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
#define PARA_PKI_CERT_CANNST    {"customer:gl20_tsp/PKI_CERT_CANNST="C_LONGLONG_UINT,             .val_u=0}
#define PARA_PKI_P10_REQ        {"cycle:diag/PKI_P10_REQ="C_LONGLONG_UINT,                 .val_u=0}

#define PARA_GL10_REGSEQ        {"cycle:gl10/gl10_regseq="C_LONGLONG_UINT,           .val_u=0                                  }
#define PARA_GL10_UPG_CN        {"cycle:gl10/upg_couter="C_LONGLONG_UINT,           .val_u=0                                  }
#define PARA_GL10_ODO           {"cycle:gl10/odo="C_LONGLONG_UINT,           .val_u=0                                  }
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
#define PARA_TBOX_SPK_FAULT   {"tmp:tbox/SPK_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_MIC_FAULT   {"tmp:tbox/MIC_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_BLE_S1_FAULT   {"tmp:tbox/BLE_S1_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_BLE_S2_FAULT   {"tmp:tbox/BLE_S2_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_BLE_S3_FAULT   {"tmp:tbox/BLE_S3_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_MCU_SE_FAULT   {"tmp:tbox/MCU_SE_fault="C_LONGLONG_UINT,                    .val_u=0      }
#define PARA_TBOX_MCU_BATT_VOL   {"tmp:tbox/MCU_batt_volt="C_LONGLONG_UINT,                    .val_u=0      }   //新增
#define PARA_TBOX_MCU_BATT_TEMP   {"tmp:tbox/MCU_batt_temp="C_LONGLONG_UINT,                    .val_u=0      } //新增
#define PARA_SRS_PHY_EVENT      {"tmp:vehice/srs_phy_event="C_LONGLONG_UINT,                       .val_u=0       }
#define PARA_TBOX_CAN1_ST   {"tmp:tbox/can1_st="C_LONGLONG_UINT,                            .val_u=0                               }
#define PARA_TBOX_CAN2_ST   {"tmp:tbox/can2_st="C_LONGLONG_UINT,                            .val_u=0                               }
#define PARA_TBOX_CAN3_ST   {"tmp:tbox/can3_st="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_BLE_M_RSSI   {"tmp:tbox/ble_m_st="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_BLE_S1_RSSI   {"tmp:tbox/ble_s1_st="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_TBOX_BLE_S2_RSSI   {"tmp:tbox/ble_s2_st="C_LONGLONG_UINT,                           .val_u=0             }
#define PARA_POWER_MODE         {"tmp:tbox/power_mode="C_LONGLONG_UINT,                           .val_u=0 }
#define PARA_OTA_MODE           {"tmp:tbox/ota_mode="C_LONGLONG_UINT,                             .val_u=0}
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





