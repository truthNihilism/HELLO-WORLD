#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#include "log_038.h"
#include "init_038.h"
#include "dev_time.h"
#include "shell_api.h"
#include "timer.h"
#include "cfg_api.h"
#include "udef_cfg_api.h"
#include "fota.h"
#include "foton_api.h"
#include "commonapi/ModuleUpgradeClientImpl.h"
#include "fota_prot.h"
#include "status.h"
#include "dev_api.h"
#include "fota_sdk.h"
#include "xpc.h"
#include "file.h"
#include "pm_api.h"
#include "internal_signals.h"


fota_status_t  fota_st = {
    .fota_allow_sleep = 1,//允许休眠
    .wakecar_mode = WAKE_CAR_CMD_POST,
    .otamode = TBOX_MODE_IDLE,
    .timeout = 0,
    .ota_starttime = 0
};

fota_ecuinfo_rpt_t fota_ecuinfo_list[FOTA_ECUINFO_LIST_SIZE];//版本信息缓冲区
unsigned int ota_arrive_time = 0;//ota预约时间
static FOTA_TBOX_UPG_PROGRESS_T fota_prog_info;//升级进度存储区
static uint8_t fota_update_flag = 0;//升级标识 0:升级完成 1:开始同步升级标识
static uint16_t  fota_ecuinfo_num = 0;//版本信息缓冲区数据包号
static uint8_t kl15_last_st = 0xff;//上一次获取kl15状态


int fota_allow_sleep_st(PM_EVT_ID id)
{
    return fota_st.fota_allow_sleep;
}


// void check_tsp_allow_sleep(void)//判断TSP进程是否休眠
// {
//     if (PM_M_REQSLEEP == pm_pmst || pm_pmst == PM_M_REQPOWEROFF)//TSP
//     {
//         if(fota_allow_sleep_st() == 0)//判断FOTA
//         {
//             // INFOR("fota forbid sleep");
//             PM_STRUCT info;
//             strcpy((char *)info.pname,"FOTA");
//             info.sleep_mode = PM_MS_WKUP;
//             modulePM_set_pm_state_call((uint8_t *)&info,sizeof(PM_STRUCT));
//         }
//     }
// }

int fota_fms_upgst_ack(int ack)
{
    INFOR("fota_tbox_post_ota_state ack:%d", ack);
    return 0;
}


FOTA_ECODE_E fota_tbox_get_car_vin(FOTA_CAR_VIN_T *vin_info)
{
    if (vin_info == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    if(param_get_by_id_string(PARA_CFG_ID_VIN, vin_info->vin, sizeof(vin_info->vin)))
    {
        ERROR("Fail to get PARA_CFG_ID_VIN from configfile");
        return FOTA_ECODE_FAILED;
    }

    vin_info->vin_len = strlen(vin_info->vin);
    INFOR("call fota_tbox_get_car_vin(), vin:%s, len:%d\n", vin_info->vin, vin_info->vin_len);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_car_sn(FOTA_CAR_SN_T *sn_info)
{
    if (sn_info == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    if(param_get_by_id_string(PARA_CFG_ID_FT_DEV_SN, sn_info->sn, sizeof(sn_info->sn)))
    {
        ERROR("Fail to get PARA_CFG_SN from configfile");
        return FOTA_ECODE_FAILED;
    }

    sn_info->sn_len = strlen(sn_info->sn);
    INFOR("call fota_tbox_get_car_sn(), sn:%s, len:%d\n", sn_info->sn, sn_info->sn_len);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_car_type(FOTA_CAR_TYPE_E *car_type)
{
    if (car_type == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    // uint32_t vehi_type;
    // param_get_by_id_string(PARA_DID_VEHICLE_TYPE, vehi_type, sizeof(vehi_type));
    // if (vehi_type != 0B00110010)
    
    *car_type = FOTA_CAR_TYPE_L5;//暂定默认L5

    INFOR("call fota_tbox_get_car_type(), car_type:%d\n", *car_type);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_tbox_info(FOTA_TBOX_INFO_T *tbox_info) //获取 TBOX 信息
{
    if (tbox_info == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    if(param_get_by_id_string(PARA_CFG_SYSTEM_NAME, tbox_info->name, sizeof(tbox_info->name)))
    {
        ERROR("Fail to get PARA_CFG_SYSTEM_NAME from configfile");
        return FOTA_ECODE_FAILED;
    }
    if(param_get_by_id_string(PARA_CFG_ID_SUPPLIER_CODE, tbox_info->supplier, sizeof(tbox_info->supplier)))
    {
        ERROR("Fail to get PARA_CFG_ID_SUPPLIER_CODE from configfile");
        return FOTA_ECODE_FAILED;
    }
    if(param_get_by_id_string(PARA_CFG_PART_NUMBER, tbox_info->partno, sizeof(tbox_info->partno)))
    {
        ERROR("Fail to get PARA_CFG_PART_NUMBER from configfile");
        return FOTA_ECODE_FAILED;
    }
    if(param_get_by_id_string(PARA_CFG_DID_ECU_HW_VER, tbox_info->vendor_hwver, sizeof(tbox_info->vendor_hwver)))
    {
        ERROR("Fail to get PARA_CFG_DID_ECU_HW_VER from configfile");
        return FOTA_ECODE_FAILED;
    }  
    if(param_get_by_id_string(PARA_CFG_DID_ECU_SW_VER, tbox_info->vendor_swver, sizeof(tbox_info->vendor_swver)))
    {
        ERROR("Fail to get PARA_CFG_DID_ECU_SW_VER from configfile");
        return FOTA_ECODE_FAILED;
    }
    memset(tbox_info->oem_hwver,0,sizeof(tbox_info->oem_hwver));//暂无主机厂版本
    memset(tbox_info->oem_swver,0,sizeof(tbox_info->oem_swver));//暂无主机厂版本

    INFOR("call fota_tbox_get_tbox_info(), name:%s, partno:%s, supplier:%s, hwver:%s, swver:%s\n", tbox_info->name, tbox_info->partno, 
        tbox_info->supplier, tbox_info->vendor_hwver, tbox_info->vendor_swver);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_tbox_ver(FOTA_TBOX_VER_T *tbox_ver) //获取 TBOX 内部版本号
{
    if (tbox_ver == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    if(inst_mpuver_read(APP_FW_VERSION_PATH, tbox_ver->mpu_ver, sizeof(tbox_ver->mpu_ver)))
    {
        ERROR("Fail to get mpu_ver from /verInfo");
        return FOTA_ECODE_FAILED;
    }
    if (inst_mcuver_read(APP_FW_VERSION_PATH, tbox_ver->mcu_ver, sizeof(tbox_ver->mcu_ver)))
    {
        ERROR("Fail to get mcu_ver from /verInfo");
        return FOTA_ECODE_FAILED;
    }
    if (inst_fwver_read(APP_FW_VERSION_PATH, tbox_ver->fw_ver, sizeof(tbox_ver->fw_ver)))
    {
        ERROR("Fail to get fw_ver from /verInfo");
        return FOTA_ECODE_FAILED;
    }

    INFOR("call fota_tbox_get_tbox_ver(),\n mpu_ver:%s\n mcu_ver:%s\n fw_ver:%s\n", tbox_ver->mpu_ver, tbox_ver->mcu_ver, tbox_ver->fw_ver);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_tsp_status(FOTA_TSP_STATUS_E *tsp_status) // 获取 TSP 连接状态
{
    if (tsp_status == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    *tsp_status = ft_get_logint_st();

    INFOR("call fota_tbox_get_tsp_status(), tsp_status:%d\n", *tsp_status);
    return FOTA_ECODE_OK;
}



FOTA_ECODE_E fota_tbox_post_ota_state(FOTA_OTA_STATE_T *ota_state) // 向 TSP 平台上报 OTA 任务状态
{
    if (ota_state == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }
    
    uint16_t cust_msgid = ota_state->id;
    INFOR("call fota_tbox_post_ota_state(), msgid:0x%x, data_len:%d\n", cust_msgid, ota_state->data_len);
    switch (cust_msgid)
    {
        case 0x8788:
        {
            if ((ota_state->data_len) > sizeof(fota_upgst_t))
            {
                ERROR("otast len error");
                return FOTA_ECODE_PARAERROR;
            }
            protocol_dump(LOG_FOTA, "fota upgst data recv", ota_state->data, ota_state->data_len, 1);
            fota_upgst_data_put((fota_upgst_t *)ota_state->data, fota_fms_upgst_ack, ota_state->data_len);
        }
        break;
        case 0x879f:
        {
            if (ota_state->data_len > FOTA_ECU_VER_REPORT_MAX)
            {
                ERROR("ecuinfo len error");
                return FOTA_ECODE_PARAERROR;
            }
            
            if (fota_ecuinfo_num >= 3)
            {
                fota_ecuinfo_num = 0;
            }
            protocol_dump(LOG_FOTA, "fota ecuver data recv", ota_state->data, ota_state->data_len, 1);
            memcpy(fota_ecuinfo_list[fota_ecuinfo_num].data,ota_state->data,ota_state->data_len);
            fota_ecuinfo_list[fota_ecuinfo_num].len = ota_state->data_len;
            fota_ecuinfo_list[fota_ecuinfo_num].used = 1;
            fota_ecuinfo_num++;
        }
        break;
        default:
        {
            ERROR("msgid error:0x%x",cust_msgid);
            return FOTA_ECODE_NOT_SUPPORT;
        }
        break;
    }

    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_self_upg(FOTA_TBOX_PKG_PATH_T *file_path) // TBOX 自升级触发
{
    if (!file_path->path_len || file_path->path == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    if (access(file_path->path, F_OK) != 0) {
        ERROR("file path error: %s",file_path->path);
        return FOTA_ECODE_PARAERROR;
    }

    int ret1;
    if ((ret1 = file_copy(file_path->path,UPDATE_FILE_PATH))){
        ERROR("copy update file not exist!!!: %s(%d)",UPDATE_FILE_PATH,ret1);
        return	FOTA_ECODE_FAILED;
    }
    sync();
    
    Upgrade_struct req, rsp;
    memset(&req, 0, sizeof(req));
    memset(&rsp, 0, sizeof(rsp));
    strncpy(req.m_header.m_sender, "FOTA", sizeof(req.m_header.m_sender));
    strncpy(req.m_msgBody, UPDATE_FILE_PATH, 128);
    req.m_header.m_type = UPG_REQ_MSG_TYPE_UPDATE;
    INFOR("Send upg msg to tb_upg: %s",req.m_msgBody);
    int ret = moduleUpgrade_UpgradeGet_call((uint8_t *)&req, sizeof(req), (uint8_t *)&rsp);
    INFOR("moduleUpgrade_UpgradeGet_call ret :%d, rsp.m_msgBody[0] = %d",ret,rsp.m_msgBody[0]);
    if (rsp.m_msgBody[0] != 3) { /* 1 -- upgrading, 2 -- syncing, 3 -- succ */
        WARNN("Trigger failed, reply %d", rsp.m_msgBody[0]);
        return FOTA_ECODE_FAILED;
    }
    fota_update_flag = 1;
    fota_st.ota_starttime = tm_get_time();
    INFOR("fota start upgrade, time:%u\n", fota_st.ota_starttime);
    param_set_by_id_u64(PARA_CFG_OTA_START_TIME,fota_st.ota_starttime,1);

    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_power_state(FOTA_POWER_STATE_E *state) // 获取车辆电源状态(TBOX KL15电状态)
{
    if (state == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    if(dev_get_KL15_signal() == 0)//IGN OFF
    {
        *state = POWER_STATE_OFF;
    } 
    else
    {
        *state = POWER_STATE_ON;
    }
    INFOR("call fota_tbox_get_power_state(), state:%d\n", *state);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_set_power_state(FOTA_POWER_STATE_E state) // 设置车辆电源状态(某信号)
{
    return FOTA_ECODE_NOT_SUPPORT;
}

FOTA_ECODE_E fota_tbox_get_car_state_by_singal(FOTA_CAR_SIG_GET_T *signal, uint8_t nums) // 车辆总线信号获取
{
    if (signal == NULL || nums == 0)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    INFOR("Get sig nums:%d",nums);
    for (uint8_t i = 0; i < nums; i++)
    {
        switch (signal[i].signal_type)
        {
            case CAR_SIGNAL_GET_POWER_STATE:
                if(dev_get_KL15_signal() == 0){
                    signal[i].signal_value = POWER_STATE_OFF;
                } else {
                    signal[i].signal_value = POWER_STATE_ON;
                }
                break;
            case CAR_SIGNAL_GET_SPEED:
                signal[i].signal_value = get_OTA_VehicleSpeed(); 
                break;
            case CAR_SIGNAL_GET_GEAR:
                signal[i].signal_value = get_vehi_GEAR(); 
                break;
            case CAR_SIGNAL_GET_HANDBRAKE:
                signal[i].signal_value = get_OTA_ParkingBrake(); 
                break;
            case CAR_SIGNAL_GET_ENGINE_SPEED:
                signal[i].signal_value = 0xffffffff; 
                break;
            case CAR_SIGNAL_GET_HIGH_VOL_STATE:
                signal[i].signal_value = get_OTA_HVConnect_st(); 
                break;
            case CAR_SIGNAL_GET_CHARGE_STATE:
                signal[i].signal_value = get_vehi_charge(); 
                break;
            case CAR_SIGNAL_GET_BATTERY_VOLTAGE:
                signal[i].signal_value = (internal_sig_get_workvolt()/1000);
                break;
            default:
                ERROR("unknown signal type:%d,num:%d", signal[i].signal_type, i);
                return FOTA_ECODE_PARAERROR;
        }
        INFOR("Get car signal[%d]: type=%d, value=%.2f(0x%x)", i, signal[i].signal_type, signal[i].signal_value, signal[i].signal_value);
    }
    
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_set_car_state_by_singal(FOTA_CAR_SIG_SET_T *signal, uint8_t nums) // 车辆总线信号设置(远程升级模式信号)
{
    return FOTA_ECODE_NOT_SUPPORT;
}

FOTA_ECODE_E fota_tbox_send_can_message(FOTA_CAN_MESSAGE_T *can_msg, uint32_t nums) // 车辆总线原始报文发送
{
    if (can_msg == NULL || nums == 0)
    {
        ERROR("Invalid para");
        return FOTA_ECODE_PARAERROR;
    }

    INFOR("call fota_tbox_send_can_message(), nums:%d\n", nums);
    for (int i = 0; i < nums; i++, can_msg++)
    {
        // unsigned p = 0;//port
        // unsigned d = can_msg->msg_id;
        // unsigned c = 0;//cycle
        // unsigned char m[8] = {0};
        // memcpy(m,can_msg->msg_data,sizeof(m));
        // INFOR("send num(%d)| port: %u, id: %X, c: %u, size: %u", i, p, d, c, sizeof(m));
        // int ret = 0, retv = 0;
        // ret = xpc_call("ota_can_send", &retv, "%u%u%u%*p%u", p, d, c, sizeof(m), m, sizeof(m));
        // if (ret || retv) {
        //     ERROR("ret = %d, retv = %d", ret, retv);
        //     return FOTA_ECODE_FAILED;
        // }
        mpu_can_bc_msg_t can_bc_msg;
        memset(&can_bc_msg,0,sizeof(can_bc_msg));
        can_bc_msg.send_type = MSG_SENDTYPE_EVENT;//事件报文
        can_bc_msg.fast_reption = 1;//次数
        can_bc_msg.fast_cycle = 50;//事件型报文周期(只发1帧无效)
        can_bc_msg.cycle = 0;

        can_bc_msg.pdu.msid = can_msg->id;
        can_bc_msg.pdu.size = can_msg->dlc;
        memcpy(can_bc_msg.pdu.da08,can_msg->data,can_msg->dlc);//数据
        if (can_msg->port == 1){
            can_bc_msg.pdu.port = 0;
        }else if (can_msg->port == 2){
            can_bc_msg.pdu.port = 1;
        }else{
            ERROR("can port error:%d", can_msg->port);
            return FOTA_ECODE_FAILED;
        }
        can_bc_msg.pdu.edl = can_msg->edl;//扩展帧
        can_bc_msg.pdu.brs = can_msg->brs;//canfd标识
        INFOR("send num(%d)| port: %u, id: 0x%X, size: %u, reption:%u, cycle:%u, edl:%u, brs:%u", i, can_bc_msg.pdu.port, can_bc_msg.pdu.msid, 
            can_bc_msg.pdu.size, can_bc_msg.fast_reption, can_bc_msg.fast_cycle, can_bc_msg.pdu.edl, can_bc_msg.pdu.brs);

        int ret = can_bc_updata_msg(BC_MSG_REG_MSG,(const void *)&can_bc_msg ,sizeof(can_bc_msg));
        if (ret)
        {
            ERROR("can send error,ret = %d", ret);
            return FOTA_ECODE_FAILED;
        }
        
    }
    
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_set_timer(uint64_t unix_time) // 设置预约时间
{
    int retv;
    unsigned code = 0;
    code = MPU_OTA_SET_RTC_ALARM;
    ota_arrive_time = unix_time;
    
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,(unsigned)sizeof(ota_arrive_time),&ota_arrive_time,sizeof(ota_arrive_time));
    INFOR("fota_tbox_set_timer, data:%04u,retv:%d",ota_arrive_time,retv);
    if(errno || retv)
    {
        ERROR("xpc_call ota_set_timer = %d : error :%d,retv = %d\n",code, errno, retv);
        return FOTA_ECODE_FAILED;
    }

    INFOR("call fota_tbox_set_timer(), timer:%d\n", ota_arrive_time);
    return FOTA_ECODE_OK;
}


FOTA_ECODE_E fota_tbox_set_wake_car(FOTA_WAKE_CAR_CMD_E mode) // 唤醒整车
{
    if (mode != WAKE_CAR_CMD_POST && mode != WAKE_CAR_CMD_WAKE)
    {
        ERROR("Invalid wake car command: %d", mode);
        return FOTA_ECODE_PARAERROR;
    }

    int retv;
    unsigned code = 0;
    unsigned data[2] = {0};

    if (WAKE_CAR_CMD_WAKE == mode)
    {
        // PM_STRUCT info;
        // strcpy((char *)info.pname,"fota");
        // info.sleep_mode = PM_MS_WKUP;
        // modulePM_set_pm_state_call((uint8_t *)&info,sizeof(PM_STRUCT));

        // STRUCT_CMD_REQ cmd_info = {1, "fota"};
        // ring_out_set((void *)&cmd_info, sizeof(STRUCT_CMD_REQ));

        code = MPU_OTA_WAKE;
        memset(data, 0, sizeof(data));
        data[0] = 1;//唤醒
        data[1] = (30 * 60);   // 全局超时时间(s)
        errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,sizeof(data),data,sizeof(data));
        INFOR("fota_tbox_set_wake_car, data[0]:%02x,retv:%d",data[0],retv);
        if(errno || retv)
        {
            ERROR("xpc_call ota_wake = %d : error :%d,retv = %d\n",code, errno, retv);
            return FOTA_ECODE_FAILED;
        }
        fota_st.timeout = SET_TIMEOUT_TIMES;
    }
    else if (WAKE_CAR_CMD_POST == mode)
    {
        code = MPU_OTA_WAKE;
        memset(data, 0, sizeof(data));
        data[0] = 0;
        errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,sizeof(data),data,sizeof(data));
        INFOR("fota_tbox_set_wake_car, data[0]:%02x,retv:%d",data[0],retv);
        if(errno || retv)
        {
            ERROR("xpc_call ota_wake = %d : error :%d,retv = %d\n",code, errno, retv);
            return FOTA_ECODE_FAILED;
        }
    }

    fota_st.wakecar_mode = mode;
    INFOR("set wake car mode: %d", mode);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_set_sleep(FOTA_SLEEP_CMD_E cmd) // 设置 TBOX 休眠状态
{
    if (cmd != SLEEP_CMD_FORBID && cmd != SLEEP_CMD_ALLOW)
    {
        ERROR("Invalid para: %d", cmd);
        return FOTA_ECODE_PARAERROR;
    }

    if (SLEEP_CMD_FORBID == cmd)
    {
        fota_st.fota_allow_sleep = SLEEP_CMD_FORBID;//禁止休眠
        fota_st.timeout = SET_TIMEOUT_TIMES;
    }
    else if (SLEEP_CMD_ALLOW == cmd)
    {
        fota_st.fota_allow_sleep = SLEEP_CMD_ALLOW;//允许休眠
    }
    
    INFOR("set sleep cmd: %d", cmd);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_set_tbox_mode(FOTA_TBOX_MODE_E mode) // 设置 TBOX OTA 模式
{
    if (mode < TBOX_MODE_IDLE || mode > TBOX_MODE_RMD_DIAG)
    {
        ERROR("Invalid TBOX mode: %d", mode);
        return FOTA_ECODE_PARAERROR;
    }

    unsigned ota_mode = 0;
    
    if(param_get_by_id_u32(PARAM_OTA_MODE,&ota_mode))
    {
        ERROR("Fail to get PARAM_OTA_MODE from configfile");
        return FOTA_ECODE_FAILED;
    }

    //后续需使用其他标志判断远控和远程诊断执行
    if (ota_mode == TBOX_MODE_RMD_CTRL)//判断远控执行
    {
        if (mode == TBOX_MODE_OTA_BRUSH)
        {
            ERROR("remote ctrl exe in progress");
            return FOTA_ECODE_FAILED;
        }
    }
    else if (ota_mode == TBOX_MODE_RMD_DIAG)//判断远程诊断执行
    {
        if (mode == TBOX_MODE_OTA_BRUSH || mode == TBOX_MODE_OTA_ECU_VER)
        {
            ERROR("remote diag exe in progress");
            return FOTA_ECODE_FAILED;
        }
    }

    if(param_set_by_id_u64(PARAM_OTA_MODE,(uint32_t)mode,1))
    {
        ERROR("Fail to set PARAM_OTA_MODE from configfile");
        return FOTA_ECODE_FAILED;
    }
    if (mode == TBOX_MODE_OTA_BRUSH || mode == TBOX_MODE_OTA_ECU_VER)
    {
        fota_st.timeout = SET_TIMEOUT_TIMES;
    }

    fota_st.otamode = mode;
    INFOR("set tbox ota mode: %d", mode);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_tbox_mode(FOTA_TBOX_MODE_E *mode) // 获取 TBOX 当前工作模式
{
    if (mode == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    unsigned ota_mode = 0;
    if(param_get_by_id_u32(PARAM_OTA_MODE,&ota_mode))
    {
        ERROR("Fail to get PARAM_OTA_MODE from configfile");
        return FOTA_ECODE_FAILED;
    }
    *mode = ota_mode;

    INFOR("get tbox ota mode: %d", *mode);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_set_ota_tmout(uint32_t tmout) // 更新 TBOX 端 OTA 状态维持时间
{
    if (tmout == 0 || tmout > 65000)
    {
        ERROR("Invalid para: %d", tmout);
        return FOTA_ECODE_PARAERROR;
    }

    if ((fota_st.fota_allow_sleep != SLEEP_CMD_FORBID) && (fota_st.otamode != TBOX_MODE_OTA_BRUSH && fota_st.otamode != TBOX_MODE_OTA_ECU_VER) 
        && (fota_st.wakecar_mode != WAKE_CAR_CMD_WAKE))
    {
        ERROR("condition not met");
        return FOTA_ECODE_FAILED;
    }

    int retv;
    unsigned code = 0;
    unsigned data[2];

    code = MPU_OTA_WAKE;
    memset(data, 0, sizeof(data));
    data[0] = 1;//唤醒
    data[1] = tmout;          // 全局超时时间(s)
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,sizeof(data),data,sizeof(data));
    INFOR("fota_tbox_set_ota_tmout, data[0]:%02x,retv:%d",data[0],retv);
    if(errno || retv)
    {
        ERROR("xpc_call ota_wake = %d : error :%d,retv = %d\n",code, errno, retv);
        return FOTA_ECODE_FAILED;
    }
    fota_st.timeout = tmout;
    param_set_by_id_u64(PARA_CFG_OTA_WAKE_TIMEOUT,(uint32_t)fota_st.timeout,1);
    INFOR("set ota timeout: %d", fota_st.timeout);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_net_intf_name(FOTA_TBOX_NET_INTF_T *net_intf)                 // 获取TBOX公网/私网名称
{
    if (net_intf == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    switch(net_intf->type){
        case TBOX_NET_TYPE_PRIVATE_NET://
        {    
            int ret = param_get_by_id_string(PARA_CFG_NET_APN1_IFACE, net_intf->name, sizeof(net_intf->name));
            if (ret) {
                ERROR("get apn1 interface failure");
                return FOTA_ECODE_FAILED;
            } 
        }
        break;
        case TBOX_NET_TYPE_PUBLIC_NET:
        {    
            int ret = param_get_by_id_string(PARA_CFG_NET_APN2_IFACE, net_intf->name, sizeof(net_intf->name));
            if (ret) {
                ERROR("get apn2 interface failure");
                return FOTA_ECODE_FAILED;
            } 
        }
        break;
        default:
        ERROR("unknown network type:%d",net_intf->type);
        return FOTA_ECODE_PARAERROR;
    }
    INFOR("get tbox network interface name: %s(%s)",net_intf->name,(net_intf->type == TBOX_NET_TYPE_PUBLIC_NET) ? "public":"private");
    return FOTA_ECODE_OK;
}

int tbox_sync_upg_progress(void) //TBOX 升级进度推送
{
    UPG_upgradeState_t state;
    int ret = 0;
    Upgrade_struct upg_req={0},upg_rsp={0};
    memset((uint8_t *)&upg_req,0,sizeof(upg_req));
    memset((uint8_t *)&upg_rsp,0,sizeof(upg_rsp));
    upg_req.m_header.m_type = UPG_REQ_MSG_TYPE_GET_PROC;

    int retry_num = 0;
    while ((ret = moduleUpgrade_UpgradeGet_call((uint8_t *)&upg_req,sizeof(upg_req),(uint8_t *)&upg_rsp)) && (retry_num++ < 3))
    {
        ERROR("moduleUpgrade_UpgradeGet_call fail,ret:%d,retry:%d",ret,retry_num);
        if (retry_num > 3)
        {
            ERROR("retry count exceed max");
            return -1;
        }
    }

    memcpy(&state,&upg_rsp.m_msgBody,sizeof(UPG_upgradeState_t));
    switch (state.status)
    {
        case UPG_ING: {
            fota_prog_info.type = 1;
            // fota_prog_info.progress = ((tm_get_time() - fota_st.ota_starttime)/OTA_UPG_TIME);
            fota_prog_info.progress = state.progressBar;
            INFOR("upgrade ing");
        }break;
        case UPG_ERR: {
            INFOR("upgrade faild,reason:%s",state.errInfo);
            fota_prog_info.type = 2;
            fota_prog_info.result = state.errCode;
            fota_update_flag = 0;

        }break;
        case UPG_SUCC: {
            INFOR("upgrade success");
            fota_prog_info.type = 2;
            fota_prog_info.result = 0;
            fota_prog_info.progress = 100;
            fota_update_flag = 0;
        }break;
        default:
            ERROR("upgrade unknown st");
        break;
    }

    retry_num = 0;
    while ((FOTA_ECODE_OK != (ret = fota_tbox_post_upg_progress(&fota_prog_info))) && (retry_num++ < 3))
    {
        ERROR("fota_tbox_post_upg_progress fail,ret:%d,retry:%d",ret,retry_num);
    }
    INFOR("upg progress sync, type:%d, progress:%d, result:%d\n", fota_prog_info.type, fota_prog_info.progress, fota_prog_info.result);
    return 0;
}

void sync_update_st(void)
{
    if (fota_update_flag)
    {
        tbox_sync_upg_progress();
    }
}

static int fota_set_wake(uint8_t wake_mode,uint32_t timeout) //FOTA 通过MCU唤醒整车
{
    int retv;
    unsigned code = 0;
    unsigned data[2];

    code = MPU_OTA_WAKE;
    memset(data, 0, sizeof(data));
    data[0] = wake_mode;//唤醒
    data[1] = timeout;          // 全局超时时间(s)
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,sizeof(data),data,sizeof(data));
    INFOR("fota_set_wake, data[0]:%02x,retv:%d",data[0],retv);
    if(errno || retv)
    {
        ERROR("xpc_call ota_wake = %d : error :%d,retv = %d\n",code, errno, retv);
        return -1;
    }
    return 0;
}

static void fota_check_istimeout(void) //OTA 超时处理
{
    static uint64_t ringout_waketime = 0;

    // if(fota_allow_sleep == SLEEP_CMD_FORBID){
    if(fota_st.timeout){
        if(ringout_waketime == 0){
            int retry_num = 0;
            ringout_waketime = tm_get_time()+ fota_st.timeout;//计时TMOUT 时间到达时间戳
            while (fota_set_wake(1,fota_st.timeout) && (retry_num++ < 3))//若重启 此处可重新维持唤醒
            {
                ERROR("xpc wake mcu fail,retry = %d\n",retry_num);
            }
            param_set_by_id_u64(PARA_CFG_OTA_WAKE_TIMEOUT,(uint32_t)fota_st.timeout,1);
            INFOR("fota set timeout cfg:%d",fota_st.timeout);
        }
        if(tm_get_time() >= ringout_waketime)
        {
            /*
            1、将车辆设置接口 FOTA_CAR_SIGNAL_SET_E 中的所有 CAN 信号设置为 0 (fota_tbox_set_car_state_by_singal)
            2、若 TBOX 无其他业务需要，应允许车辆进入休眠模式
            3、若 TBOX 无其他业务需要，应允许 TBOX 进入休眠模式
            4、将 fota_tbox_set_tbox_mode 接口设置的 TBOX 工作模式设置为 0
            */
            int retry_num = 0;
            fota_st.fota_allow_sleep = SLEEP_CMD_ALLOW;
            ringout_waketime = 0;
            fota_st.timeout = 0;
            while (fota_set_wake(0,fota_st.timeout) && (retry_num++ < 3))
            {
                ERROR("xpc wake mcu fail,retry = %d\n",retry_num);
            }
            fota_st.otamode = TBOX_MODE_IDLE;
            param_set_by_id_u64(PARAM_OTA_MODE,(uint32_t)fota_st.otamode,1);
            INFOR("fota timeout,set status is idle");
        }
    }
    else{
        ringout_waketime = 0;
    }

    // if (sync_ota_arrive_flag){//重启后恢复闹钟(若mcu重启不丢失闹钟则删除此段)
    //     sync_ota_arrive_flag = 0;
    //     if (ota_arrive_time && (tm_get_time() < ota_arrive_time)){//ota闹钟存在，且当前未超过预约时间
    //         int retv;
    //         unsigned code = 0;
    //         code = MPU_OTA_SET_RTC_ALARM;
    //         errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,(unsigned)sizeof(ota_arrive_time),&ota_arrive_time,sizeof(ota_arrive_time));
    //         INFOR("sync ota_arrive_time, data:%04u,retv:%d",ota_arrive_time,retv);
    //         if(errno || retv)
    //         {
    //             ERROR("xpc_call ota_arrive_time = %d : error :%d,retv = %d\n",code, errno, retv);
    //         }
    //     }
        
    // }
    
}

void manual_trigger(int type) //PM变化相关的事件触发传递到FOTA
{
    INFOR("fota trigger type:%d\n", type);
    FOTA_TRIGGER_T trigger =
        {
            .type = type,
            .arg = {0},
            .arg_len = 0
        };
    fota_tbox_trigger(&trigger);
}

int fota_task_trigger(uint8_t *data, int len)
{
    FOTA_TRIGGER_T trigger = {0};
    int try_nums = 0,ret = -1;

    trigger.type = FOTA_TRIGGER_TSP;
    trigger.arg_len = len;
    memcpy(trigger.arg,data,len);

    while ((ret = fota_tbox_trigger(&trigger)) != FOTA_ECODE_OK)
    {
        ERROR("call fota_tbox_trigger() fail, ret:%d", ret);
        usleep(100);
        if (try_nums++ >= 3)
        {
            return -1;
        }
    }

    INFOR("call fota_tbox_trigger() success, len:%d", len);
    return 0;
}


static void check_pmst_trigger(int pmst) //检查PM变化类型,通知OTA状态改变
{
    if (PM_M_SLEEPIND == pmst)
    {
        manual_trigger(FOTA_TRIGGER_GOTO_SLEEP);
    }
    else if (PM_M_POWEROFFIND == pmst)
    {
        manual_trigger(FOTA_TRIGGER_HMI);
    } 
}

static void check_kl15_trigger(uint8_t kl15_st) //检查KL15变化,通知OTA状态改变
{
    INFOR("kl15 state change:%d",kl15_st);
    if (kl15_st == 0)
    {//IGN OFF
        manual_trigger(FOTA_TRIGGER_POWER_OFF);
    }else
    {//IGN ON
        manual_trigger(FOTA_TRIGGER_POWER_ON);
    }
}

static void check_VIN_change(void) //检查VIN变化时,通知OTA状态改变
{
    
    char vin[32] = {0};    // 车辆VIN
    static char last_vin[32] = {0};

    if(param_get_by_id_string(PARA_CFG_ID_VIN, vin, sizeof(vin)))
    {
        ERROR("Fail to get PARA_CFG_ID_VIN from configfile");
        return;
    }

    if (memcmp(vin,last_vin,strlen(vin)))
    {
        INFOR("VIN change,last vin(%s),new vin(%s)",last_vin,vin);
        manual_trigger(FOTA_TRIGGER_HMI);//通知
        memcpy(last_vin,vin,strlen(vin)+1);
    }
}

static uint32_t FOTA_msgid[] = {0x3A5, 0x3A2, 0x5A5, 0x18FF3197, 0x3A7, 0x18FFDF97, 0x5A7, 0x18FF0917, 0x18FFDE4A, 0x18FFDF17};

int fota_can_fitter(uint32_t id)
{
    int i;
    for ( i= 0;  i < (sizeof(FOTA_msgid) / sizeof(uint32_t));  i++)
    {
        if (id == FOTA_msgid[i])
        {
            return 0;
        }
    }
    return -1;
}

static void cancb_fota_getcan(unsigned event, long arg1, long arg2)
{
    FOTA_CAN_MESSAGE_T can_msg[20];
    uint32_t nums = 0;
    
    switch (event) {
    case CANEV_TAG:
        /*
            TAG帧id为-1，非实际报文
        */
        if (!arg2){
            return;
        }
        canpdu_t *pdu = (void*)arg2;
        if (pdu->msid != -1){
            return;
        }
        
        if (!fota_can_fitter(pdu->msid))
        {
            nums = 1;
            memcpy(can_msg[0].data,pdu->da08,pdu->size);
            can_msg[0].id = pdu->msid;
            can_msg[0].port = pdu->port;
            can_msg[0].brs = 0xff;
            can_msg[0].edl = 0xff;
            can_msg[0].dlc = pdu->size;
            fota_tbox_post_can_message(can_msg,nums);
        }

        break;  
    case CANEV_DATA:
        if (!arg1){
            return;
        }
        int msg_num = arg2;
        int j = 0;
        for (canpdu_t *pdu = (void*)arg1; msg_num; msg_num--, pdu = CAN_NEXT_PDU(pdu)) {
            if (pdu->msid != -1){//
                    if (!fota_can_fitter(pdu->msid))
                    {
                        memcpy(can_msg[j].data,pdu->da08,pdu->size);
                        can_msg[j].id = pdu->msid;
                        can_msg[j].port = pdu->port;
                        can_msg[j].brs = 0xff;
                        can_msg[j].edl = 0xff;
                        can_msg[j].dlc = pdu->size;
                        nums++;
                        j++;
                        // INFOR("FOTA msgid:0x%x",pdu->msid); 
                    }
                    if (nums >= (sizeof(can_msg)/sizeof(FOTA_CAN_MESSAGE_T)))
                    {
                        fota_tbox_post_can_message(can_msg,nums);
                        nums = 0;
                        j = 0;
                    }
            }
        }
        if (nums)
        {
            fota_tbox_post_can_message(can_msg,nums);
        }

        break;
    case CANEV_DEACTIVE:
        break;
    }
}
DECLARE_CANCB(fota_getcan);

static FOTA_FUNC_T fota_func;
static void task_FOTA(void)
{
    static uint64_t readvin_time = 0, sync_time = 0;
    int pmst = PM_INVALID,last_pmst = PM_INVALID;
    uint8_t kl15_st;
	int retval = -1;
    INFOR("FOTA SDK therad running ");

    fota_func.fota_tbox_get_car_vin = fota_tbox_get_car_vin;
    fota_func.fota_tbox_get_car_sn = fota_tbox_get_car_sn;
    fota_func.fota_tbox_get_car_type = fota_tbox_get_car_type;
    fota_func.fota_tbox_get_tbox_info = fota_tbox_get_tbox_info;
    fota_func.fota_tbox_get_tbox_ver = fota_tbox_get_tbox_ver;
    fota_func.fota_tbox_get_tsp_status = fota_tbox_get_tsp_status;
    fota_func.fota_tbox_post_ota_state = fota_tbox_post_ota_state;
    fota_func.fota_tbox_self_upg = fota_tbox_self_upg;
    fota_func.fota_tbox_get_power_state = fota_tbox_get_power_state;
    fota_func.fota_tbox_set_power_state = fota_tbox_set_power_state;
    fota_func.fota_tbox_get_car_state_by_singal = fota_tbox_get_car_state_by_singal;
    fota_func.fota_tbox_set_car_state_by_singal = fota_tbox_set_car_state_by_singal;
    fota_func.fota_tbox_send_can_message = fota_tbox_send_can_message;
    fota_func.fota_tbox_set_timer = fota_tbox_set_timer;
    fota_func.fota_tbox_set_wake_car = fota_tbox_set_wake_car;
    fota_func.fota_tbox_set_sleep = fota_tbox_set_sleep;
    fota_func.fota_tbox_set_tbox_mode = fota_tbox_set_tbox_mode;
    fota_func.fota_tbox_get_tbox_mode = fota_tbox_get_tbox_mode;
    fota_func.fota_tbox_set_ota_tmout = fota_tbox_set_ota_tmout;
    fota_func.fota_tbox_get_net_intf_name = fota_tbox_get_net_intf_name;

    // 注册TBOX功能回调函数
    INFOR("Registering TBOX function callbacks...");
    retval = fota_tbox_func_cb_register(&fota_func);
    INFOR("Init func retval=%d", retval);

    sleep(5);
    
    //tbox获取文件版本号
    FOTA_VER_T lib_ver,ota_ver;
    memset(&lib_ver, 0, sizeof(lib_ver));
    memset(&ota_ver, 0, sizeof(ota_ver));
    FOTA_ECODE_E ret1,ret2;
    ret1 = fota_tbox_get_lib_ver(&lib_ver);
    ret2 = fota_tbox_get_ota_ver(&ota_ver);
    INFOR("LIBRARY VERSION: %s(%d), ret:%d", lib_ver.ver, lib_ver.ver_len, ret1);
    INFOR("    OTA VERSION: %s(%d), ret:%d", ota_ver.ver, ota_ver.ver_len, ret2);

    int ret3 = param_get_by_id_u32(PARA_CFG_OTA_WAKE_TIMEOUT,&fota_st.timeout);
    INFOR("OTA wake timeout time: %d, ret:%d", fota_st.timeout, ret3);
    int ret4 = param_get_by_id_u64(PARA_CFG_OTA_START_TIME,&fota_st.ota_starttime);
    INFOR("OTA start time: %d, ret:%d", fota_st.ota_starttime, ret4);
    int ret5 = param_get_by_id_u8(PARAM_OTA_MODE,&fota_st.otamode);
    INFOR("OTA mode: %d, ret:%d", fota_st.otamode, ret5);
    if (fota_st.otamode == TBOX_MODE_OTA_BRUSH)
    {
        fota_update_flag = 1;
    }

	while (1)
	{
        pmst = thr_get_pm_st();
        if (pmst != last_pmst)
        { 
            check_pmst_trigger(pmst);
            last_pmst = pmst;
        }

        kl15_st = dev_get_KL15_signal();
        if (kl15_last_st != kl15_st)
        {
            check_kl15_trigger(kl15_st);
            kl15_last_st = kl15_st;
        }

        fota_check_istimeout();

        if (tm_get_time() - readvin_time > READVIN_TIMES)
        {
            readvin_time = tm_get_time();
            check_VIN_change();
        }
        
        if (tm_get_time() - sync_time > SYNC_PROG_TIMES)
        {
            sync_time = tm_get_time();//
            sync_update_st();
        }
        
		usleep(500);
	}

    return;
}
DECLARE_TASK(FOTA,TASK_TYPE_EXTERN);
// DECLARE_INIT(fota_init);

static int shcmd_fotaupg(unsigned argc, const char** argv)
{
    FOTA_TBOX_PKG_PATH_T file_path = {0};

    if (0 == argc)
    {
        shellprintf(" error:fotaupg error!\r\n");
        shellprintf(" usage: fotaupg [upgpack path]\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (access(argv[0], F_OK) == 0) {
            shellprintf("upgpack is exist\n");
            uint8_t len = 0;
            if ((len = strlen(argv[0])) > sizeof(file_path.path))
            {
                shellprintf("path is too long\r\n");
                return SHELL_INVALID_PARAMETER;
            }
            else
            {
                memcpy(file_path.path,argv[0],len+1);
                file_path.path_len = len;
                fota_tbox_self_upg(&file_path);
                fota_st.otamode = TBOX_MODE_OTA_BRUSH;
                param_set_by_id_u64(PARAM_OTA_MODE,(uint32_t)fota_st.otamode,1);
            }
            
        }
        else
        {
            shellprintf("upgpack is not exist\n");
        }
    }

    return 0;
}
DECLARE_SHCMD(fotaupg, "fotaupg", "Usage:fotaupg path\n");

static int shcmd_fotagetinfo(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotagetinfo error!\r\n");
        shellprintf(" usage: fotagetinfo [0/1/2/3]\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (argv[0][0] == '0'){
            if (fota_func.fota_tbox_get_car_vin == NULL){
                shellprintf(" error:func NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                FOTA_CAR_VIN_T vin_info = {0};
                fota_func.fota_tbox_get_car_vin(&vin_info);
                shellprintf("\r\n get vin info:%s(%d)\r\n",vin_info.vin,vin_info.vin_len);
            }
        }
        else if (argv[0][0] == '1'){
            if (fota_func.fota_tbox_get_car_sn == NULL){
                shellprintf(" error:func NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                FOTA_CAR_SN_T sn_info = {0};
                fota_func.fota_tbox_get_car_sn(&sn_info);
                shellprintf("\r\n get sn info:%s(%d)\r\n",sn_info.sn,sn_info.sn_len);
            }
        }
        else if (argv[0][0] == '2'){
            if (fota_func.fota_tbox_get_car_type == NULL){
                shellprintf(" error:func NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                FOTA_CAR_TYPE_E car_type;
                fota_func.fota_tbox_get_car_type(&car_type);
                shellprintf("\r\n get car type info:%s\r\n",(car_type == FOTA_CAR_TYPE_L5)? "L5" : "unknown");
            }
        }
        else if (argv[0][0] == '3'){
            if (fota_func.fota_tbox_get_tbox_info == NULL){
                shellprintf(" error:func NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                FOTA_TBOX_INFO_T tbox_info = {0};
                fota_func.fota_tbox_get_tbox_info(&tbox_info);
                shellprintf("\r\n get tbox_info:\r\n{\n name:%s\n partno:%s\n supplier:%s\n hwver:%s\n swver:%s\n hwver(oem):%s\n swver(oem):%s\n}\r\n", tbox_info.name, 
                 tbox_info.partno, tbox_info.supplier, tbox_info.vendor_hwver, tbox_info.vendor_swver, tbox_info.oem_hwver, tbox_info.oem_swver);
            }
        }
        else if (argv[0][0] == '4'){
            if (fota_func.fota_tbox_get_tbox_ver == NULL){
                shellprintf(" error:func NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                FOTA_TBOX_VER_T tbox_ver = {0};
                fota_func.fota_tbox_get_tbox_ver(&tbox_ver);
                shellprintf("\r\n get VER info:\n mpu_ver:%s\n mcu_ver:%s\n fw_ver:%s\n", tbox_ver.mpu_ver, tbox_ver.mcu_ver, tbox_ver.fw_ver);
            }
        }
        else if (argv[0][0] == '5'){
            if (fota_func.fota_tbox_get_tsp_status == NULL){
                shellprintf(" error:func NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                FOTA_TSP_STATUS_E tsp_status;
                fota_func.fota_tbox_get_tsp_status(&tsp_status);
                shellprintf("\r\n get tsp st: %s\r\n", tsp_status ? "login" : "logout");
            }
        }
        else if (argv[0][0] == '6'){
            if (fota_func.fota_tbox_get_power_state == NULL){
                shellprintf(" error:func NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                FOTA_POWER_STATE_E status;
                fota_func.fota_tbox_get_power_state(&status);
                shellprintf("\r\n get power st: %s\r\n", (status == POWER_STATE_OFF) ? "OFF" : "ON");
            }
        }
    }

    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotagetinfo, "fotagetinfo", "Usage:fotagetinfo <num>\n");

static int shcmd_fotapost(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotapost error!\r\n");
        shellprintf(" usage: fotapost [8788/879f]\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (memcmp(argv[0],"8788",5) == 0){
            FOTA_OTA_STATE_T ota_state = {0};
            ota_state.data_len = sizeof(fota_upgst_t);
            ota_state.id = 0x8788;
            fota_func.fota_tbox_post_ota_state(&ota_state);
        }else if (memcmp(argv[0],"879f",5) == 0 || memcmp(argv[0],"879F",5) == 0){
            FOTA_OTA_STATE_T ota_state = {0};
            ota_state.data_len = 1024;
            ota_state.id = 0x879f;
            fota_func.fota_tbox_post_ota_state(&ota_state);
        }else{
            shellprintf("unknown msgid:%s\r\n",argv[0]);
        }
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotapost, "fotapost", "Usage:fotapost <msgid>\n");

static int shcmd_fotacansend(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotacansend error!\r\n");
        shellprintf(" usage: fotacansend <0/1>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (argv[0][0] == '0'){//一帧
            FOTA_CAN_MESSAGE_T can_msg = {0};
            can_msg.id = 0x18F;
            can_msg.edl = 1;
            unsigned char m[8] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
            memcpy(can_msg.data,m,8);
            fota_func.fota_tbox_send_can_message(&can_msg,1);
        }
        // if (argv[0][0] == '1'){//3帧
        //     FOTA_CAN_MESSAGE_T can_msg[3] = {0};
        //     can_msg[0].msg_id = 0x2F1;
        //     can_msg[1].msg_id = 0x2F2;
        //     can_msg[2].msg_id = 0x2F3;
        //     fota_func.fota_tbox_send_can_message(can_msg,3);
        // }
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotacansend, "fotacansend", "Usage:fotacansend <0/1>\n");

static int shcmd_fotasettimer(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotasettimer error!\r\n");
        shellprintf(" usage: fotasettimer <time>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        unsigned int ota_time = 0;
        if (sscanf(argv[0], "%u", &ota_time) != 1)
        {
            shellprintf(" error: \"%s\" is a invalid time\r\n", argv[1]);
            return -1;
        }
        fota_func.fota_tbox_set_timer(ota_time);
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotasettimer, "fotasettimer", "Usage:fotasettimer time\n");

static int shcmd_fotawakecar(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotawakecar error!\r\n");
        shellprintf(" usage: fotawakecar <0/1>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (argv[0][0] == '0'){//
            fota_func.fota_tbox_set_wake_car(WAKE_CAR_CMD_POST);
            shellprintf("ctrl sleep \r\n");
        }
        if (argv[0][0] == '1'){//
            fota_func.fota_tbox_set_wake_car(WAKE_CAR_CMD_WAKE);
            shellprintf("ctrl wake \r\n");
        }
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotawakecar, "fotawakecar", "Usage:fotawakecar <0/1>\n");

static int shcmd_fotasetsleep(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotasetsleep error!\r\n");
        shellprintf(" usage: fotasetsleep <0/1>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (argv[0][0] == '0'){
            fota_func.fota_tbox_set_sleep(SLEEP_CMD_FORBID);
        }
        if (argv[0][0] == '1'){
            fota_func.fota_tbox_set_sleep(SLEEP_CMD_ALLOW);
        }
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotasetsleep, "fotasetsleep", "Usage:fotasetsleep <0/1>\n");

static int shcmd_fotasetmode(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotasetmode error!\r\n");
        shellprintf(" usage: fotasetmode <0/1/2/3/4>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (argv[0][0] == '0'){
            fota_func.fota_tbox_set_tbox_mode(TBOX_MODE_IDLE);
        }else if (argv[0][0] == '1'){
            fota_func.fota_tbox_set_tbox_mode(TBOX_MODE_OTA_BRUSH);
        }else if (argv[0][0] == '2'){
            fota_func.fota_tbox_set_tbox_mode(TBOX_MODE_OTA_ECU_VER);
        }else if (argv[0][0] == '3'){
            fota_func.fota_tbox_set_tbox_mode(TBOX_MODE_RMD_CTRL);
        }else if (argv[0][0] == '4'){
            fota_func.fota_tbox_set_tbox_mode(TBOX_MODE_RMD_DIAG);
        }else if (argv[0][0] == 'g' || argv[0][0] == 'G'){
            FOTA_TBOX_MODE_E mode;
            fota_func.fota_tbox_get_tbox_mode(&mode);
            shellprintf("\r\n get tbox mode: %d\r\n", mode);
        }
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotasetmode, "fotasetmode", "Usage:fotasetmode <0/1/2/3/4>\n");

static int shcmd_fotasettmout(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotasetmode error!\r\n");
        shellprintf(" usage: fotasetmode <0/1/2/3/4>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        unsigned int ota_timeout = 0;
        if (sscanf(argv[0], "%u", &ota_timeout) != 1)
        {
            sh_print(" error: \"%s\" is a invalid time\r\n", argv[1]);
            return -1;
        }
        fota_func.fota_tbox_set_ota_tmout(ota_timeout);
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotasettmout, "fotasettmout", "Usage:fotasettmout time\n");

static int shcmd_fotagetsigst(unsigned argc, const char** argv)
{
    if (0 == argc)
    { 
        char *note[] = {"void","power st","speed","gear","handbrake","eng spe","high vol","charge st","bat vol"};
        FOTA_CAR_SIG_GET_T signal[CAR_SIGNAL_GET_MAX_NUM] = {0};
        for (int i = 1; i < CAR_SIGNAL_GET_MAX_NUM; i++)
        {
            signal[i-1].signal_type = i;
        }
        fota_tbox_get_car_state_by_singal((FOTA_CAR_SIG_GET_T *)&signal,CAR_SIGNAL_GET_MAX_NUM);
        for (int j = 1; j < CAR_SIGNAL_GET_MAX_NUM; j++)
        {
            shellprintf("sig(%s)<%02d>:val:%f\r\n",note[j],signal[j-1].signal_type,signal[j-1].signal_value);
        }
    }else{
        shellprintf(" error:fotagetsigst error!\r\n");
        shellprintf(" usage: fotagetsigst\r\n");
        return SHELL_INVALID_PARAMETER;
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotagetsigst, "fotagetsigst", "Usage:fotagetsigst\n");

static int shcmd_fotagetiface(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotasetmode error!\r\n");
        shellprintf(" usage: fotasetmode <0/1/2/3/4>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (argv[0][0] == '0'){
            FOTA_TBOX_NET_INTF_T net_info = {
                .type = TBOX_NET_TYPE_PRIVATE_NET,
                .name = {0},
            };
            fota_func.fota_tbox_get_net_intf_name(&net_info);
            shellprintf("get interface %s\r\n",net_info.name);
        }else if (argv[0][0] == '1'){
            FOTA_TBOX_NET_INTF_T net_info = {
                .type = TBOX_NET_TYPE_PUBLIC_NET,
                .name = {0},
            };
            fota_func.fota_tbox_get_net_intf_name(&net_info);
            shellprintf("get interface %s\r\n",net_info.name);
        }
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotagetiface, "fotagetiface", "Usage:fotagetiface <0/1>\n");