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
#include "aes_e.h"
#include "FuncRegister.h"
#include "lcctrl_sm.h"


fota_status_t  fota_st = {
    .fota_allow_sleep = 1,//允许休眠
    .wakecar_mode = WAKE_CAR_CMD_POST,
    .otamode = TBOX_MODE_IDLE,
    .timeout = 0,
    .ota_starttime = 0,
    .reqfail_porg_num = 0,
    .ota_wake_unix_time = 0,
};

fota_ecuinfo_rpt_t fota_ecuinfo_list[FOTA_ECUINFO_LIST_SIZE];//版本信息缓冲区
unsigned int ota_arrive_time = 0;//ota预约时间
static FOTA_TBOX_UPG_PROGRESS_T fota_prog_info;//升级进度存储区
static uint8_t fota_update_flag = 0;//升级标识 0:升级完成 1:开始同步升级标识
static uint16_t  fota_ecuinfo_num = 0;//版本信息缓冲区数据包号
static uint8_t kl15_last_st = 0xff;//上一次获取kl15状态
static int pmst = PM_INVALID;

static pthread_mutex_t fota_datmtx  = PTHREAD_MUTEX_INITIALIZER;
#define FOTA_DAT_LOCK()          pthread_mutex_lock(&fota_datmtx)
#define FOTA_DAT_UNLOCK()        pthread_mutex_unlock(&fota_datmtx)

/**
 * @brief 检查是否处于OTA模式
 * @return 1-处于OTA模式, 0-非OTA模式
 */
int get_ota_mode(void)
{
    if ((fota_st.otamode & MODE_OTA_BRUSH) || (fota_st.otamode & MODE_OTA_ECU_VER))
    {
        return 1;//处于OTA模式下
    }
    return 0;
}

/**
 * @brief 设置远程控制进行中(远程诊断sdk以及OTA可获取)
 * @param set_mode 设置模式: 1-开启, 0-关闭
 * @return 0-成功, -1-失败(OTA进行中)
 */
int set_rmd_ctrl_mode(unsigned char set_mode)
{
    FOTA_DAT_LOCK();
    if (fota_st.otamode & MODE_RMD_DIAG)//判断远程诊断执行
    {
        INFOR("remote diag exe in progress");
    }
    else if (get_ota_mode())//判断OTA执行
    {
        ERROR("ota in progress");
        FOTA_DAT_UNLOCK();
        return -1;
    }

    if (set_mode == 1) {
        fota_st.otamode |= MODE_RMD_DIAG;
    } else if (set_mode == 0) {
        fota_st.otamode &= ~(MODE_RMD_DIAG);
    }

    INFOR("set tbox ota mode: %d %02x", set_mode, fota_st.otamode);
    FOTA_DAT_UNLOCK();
	return 0;
}

int fota_allow_sleep_st(PM_EVT_ID id)
{
    // INFOR("fota_allow_sleep:%d", fota_st.fota_allow_sleep);
    return fota_st.fota_allow_sleep;
}

int fota_fms_upgst_ack(int ack)
{
    INFOR("fota_tbox_post_ota_state ack:%d", ack);
    return 0;
}

// ==================== AES-128 核心实现 ====================

// S盒（Substitution Box）
static const uint8_t sbox[256] = {
    0x63, 0x7C, 0x77, 0x7B, 0xF2, 0x6B, 0x6F, 0xC5, 0x30, 0x01, 0x67, 0x2B, 0xFE, 0xD7, 0xAB, 0x76,
    0xCA, 0x82, 0xC9, 0x7D, 0xFA, 0x59, 0x47, 0xF0, 0xAD, 0xD4, 0xA2, 0xAF, 0x9C, 0xA4, 0x72, 0xC0,
    0xB7, 0xFD, 0x93, 0x26, 0x36, 0x3F, 0xF7, 0xCC, 0x34, 0xA5, 0xE5, 0xF1, 0x71, 0xD8, 0x31, 0x15,
    0x04, 0xC7, 0x23, 0xC3, 0x18, 0x96, 0x05, 0x9A, 0x07, 0x12, 0x80, 0xE2, 0xEB, 0x27, 0xB2, 0x75,
    0x09, 0x83, 0x2C, 0x1A, 0x1B, 0x6E, 0x5A, 0xA0, 0x52, 0x3B, 0xD6, 0xB3, 0x29, 0xE3, 0x2F, 0x84,
    0x53, 0xD1, 0x00, 0xED, 0x20, 0xFC, 0xB1, 0x5B, 0x6A, 0xCB, 0xBE, 0x39, 0x4A, 0x4C, 0x58, 0xCF,
    0xD0, 0xEF, 0xAA, 0xFB, 0x43, 0x4D, 0x33, 0x85, 0x45, 0xF9, 0x02, 0x7F, 0x50, 0x3C, 0x9F, 0xA8,
    0x51, 0xA3, 0x40, 0x8F, 0x92, 0x9D, 0x38, 0xF5, 0xBC, 0xB6, 0xDA, 0x21, 0x10, 0xFF, 0xF3, 0xD2,
    0xCD, 0x0C, 0x13, 0xEC, 0x5F, 0x97, 0x44, 0x17, 0xC4, 0xA7, 0x7E, 0x3D, 0x64, 0x5D, 0x19, 0x73,
    0x60, 0x81, 0x4F, 0xDC, 0x22, 0x2A, 0x90, 0x88, 0x46, 0xEE, 0xB8, 0x14, 0xDE, 0x5E, 0x0B, 0xDB,
    0xE0, 0x32, 0x3A, 0x0A, 0x49, 0x06, 0x24, 0x5C, 0xC2, 0xD3, 0xAC, 0x62, 0x91, 0x95, 0xE4, 0x79,
    0xE7, 0xC8, 0x37, 0x6D, 0x8D, 0xD5, 0x4E, 0xA9, 0x6C, 0x56, 0xF4, 0xEA, 0x65, 0x7A, 0xAE, 0x08,
    0xBA, 0x78, 0x25, 0x2E, 0x1C, 0xA6, 0xB4, 0xC6, 0xE8, 0xDD, 0x74, 0x1F, 0x4B, 0xBD, 0x8B, 0x8A,
    0x70, 0x3E, 0xB5, 0x66, 0x48, 0x03, 0xF6, 0x0E, 0x61, 0x35, 0x57, 0xB9, 0x86, 0xC1, 0x1D, 0x9E,
    0xE1, 0xF8, 0x98, 0x11, 0x69, 0xD9, 0x8E, 0x94, 0x9B, 0x1E, 0x87, 0xE9, 0xCE, 0x55, 0x28, 0xDF,
    0x8C, 0xA1, 0x89, 0x0D, 0xBF, 0xE6, 0x42, 0x68, 0x41, 0x99, 0x2D, 0x0F, 0xB0, 0x54, 0xBB, 0x16
};

// 轮常数（Rcon）
static const uint8_t Rcon[11] = {
    0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36
};

// 字节替换（SubBytes）
static void SubBytes(uint8_t state[4][4]) {
	int i = 0;
	int j = 0;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            state[i][j] = sbox[state[i][j]];
        }
    }
}

// 行移位（ShiftRows）
static void ShiftRows(uint8_t state[4][4]) {
    uint8_t temp;
    
    // 第1行左移1字节
    temp = state[1][0];
    state[1][0] = state[1][1];
    state[1][1] = state[1][2];
    state[1][2] = state[1][3];
    state[1][3] = temp;
    
    // 第2行左移2字节
    temp = state[2][0];
    state[2][0] = state[2][2];
    state[2][2] = temp;
    temp = state[2][1];
    state[2][1] = state[2][3];
    state[2][3] = temp;
    
    // 第3行左移3字节（相当于右移1字节）
    temp = state[3][3];
    state[3][3] = state[3][2];
    state[3][2] = state[3][1];
    state[3][1] = state[3][0];
    state[3][0] = temp;
}

// 伽罗瓦域乘法（GF(2^8)）
static uint8_t gf_mul(uint8_t a, uint8_t b) {
    uint8_t res = 0;
	int i = 0;
	uint8_t carry = 0;
    for (i = 0; i < 8; i++) {
        if (b & 1) res ^= a;
        carry = a & 0x80;
        a <<= 1;
        if (carry) a ^= 0x1b; // x^8 + x^4 + x^3 + x + 1
        b >>= 1;
    }
    return res;
}

// 列混合（MixColumns）
static void MixColumns(uint8_t state[4][4]) {
    uint8_t tmp[4];
	int col = 0;
	int i = 0;
    for (col = 0; col < 4; col++) {
        tmp[0] = gf_mul(0x02, state[0][col]) ^ gf_mul(0x03, state[1][col]) ^ state[2][col] ^ state[3][col];
        tmp[1] = state[0][col] ^ gf_mul(0x02, state[1][col]) ^ gf_mul(0x03, state[2][col]) ^ state[3][col];
        tmp[2] = state[0][col] ^ state[1][col] ^ gf_mul(0x02, state[2][col]) ^ gf_mul(0x03, state[3][col]);
        tmp[3] = gf_mul(0x03, state[0][col]) ^ state[1][col] ^ state[2][col] ^ gf_mul(0x02, state[3][col]);
        
        for (i = 0; i < 4; i++) {
            state[i][col] = tmp[i];
        }
    }
}

// 轮密钥加（AddRoundKey）
static void AddRoundKey(uint8_t state[4][4], const uint8_t roundKey[4][4]) {
	int i = 0;
	int j = 0;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            state[i][j] ^= roundKey[i][j];
        }
    }
}

// 密钥扩展（Key Expansion）
static void KeyExpansion(const uint8_t *key, uint8_t roundKeys[11][4][4]) {
    uint8_t temp[4];
	int i = 0;
	int j = 0;
	int round = 1;
	int col = 1;
    // 初始轮密钥直接复制输入密钥
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            roundKeys[0][i][j] = key[i + j * 4];
        }
    }
    
    // 生成后续轮密钥
    for (round = 1; round <= 10; round++) {
        // 处理第一列（特殊处理）
        for (i = 0; i < 4; i++) {
            temp[i] = roundKeys[round-1][(i + 1) % 4][3];
            temp[i] = sbox[temp[i]];
        }
        temp[0] ^= Rcon[round];
        
        for (i = 0; i < 4; i++) {
            roundKeys[round][i][0] = roundKeys[round-1][i][0] ^ temp[i];
        }
        
        // 处理剩余三列
        for (col = 1; col < 4; col++) {
            for (i = 0; i < 4; i++) {
                roundKeys[round][i][col] = roundKeys[round][i][col-1] ^ roundKeys[round-1][i][col];
            }
        }
    }
}

// AES-128 加密单块（16字节）
static void AES128_Encrypt(const uint8_t *key, const uint8_t *input, uint8_t *output) {
    uint8_t state[4][4];
    uint8_t roundKeys[11][4][4];
	int i = 0;
	int j = 0;
	int round = 1;
    // 1. 密钥扩展
    KeyExpansion(key, roundKeys);
    
    // 2. 初始化状态矩阵（按列填充）
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            state[j][i] = input[i * 4 + j];
        }
    }
    
    // 3. 初始轮密钥加
    AddRoundKey(state, (const uint8_t (*)[4])roundKeys[0]);
    
    // 4. 主轮循环（10轮）
    for (round = 1; round <= 10; round++) {
        SubBytes(state);
        ShiftRows(state);
        if (round < 10) {
            MixColumns(state);
        }
        AddRoundKey(state, (const uint8_t (*)[4])roundKeys[round]);
    }
    
    // 5. 输出密文（按列提取）
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            output[i * 4 + j] = state[j][i];
        }
    }
}

// ==================== CMAC 实现 start====================

// 左移1位并处理进位
static void leftShiftOneBit(const uint8_t *input, uint8_t *output) {
    uint8_t overflow = 0;
	int i = 0;
    for (i = 15; i >= 0; i--) {
        output[i] = (input[i] << 1) | overflow;
        overflow = (input[i] & 0x80) ? 1 : 0;
    }
}

// 字节异或
static void xorBytes(const uint8_t *a, const uint8_t *b, uint8_t *out, size_t len) {
	size_t i = 0;
    for (i = 0; i < len; i++) {
        out[i] = a[i] ^ b[i];
    }
}

// 计算 AES-128 CMAC
void AES128_CMAC(
    const uint8_t *key,       // 16字节密钥
    const uint8_t *message,   // 输入消息
    size_t msg_len,           // 消息长度（字节）
    uint8_t *mac              // 输出16字节MAC
) {
    uint8_t K1[16], K2[16];
    uint8_t X[16] = {0};      // 初始向量（全0）
    uint8_t Y[16];
    uint8_t M_last[16];
    uint8_t L[16];
    uint8_t zero[16] = {0};
    const uint8_t Rb[16] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                            0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x87};
    int n = 0;
    int flag = 0;
	int i = 0;
	
    // 1. 生成子密钥 K1 和 K2
    AES128_Encrypt(key, zero, L);  // L = AES128(key, 0)
    
    // 计算 K1
    if ((L[0] & 0x80) == 0) {
        leftShiftOneBit(L, K1);
    } else {
        leftShiftOneBit(L, K1);
        xorBytes(K1, Rb, K1, 16);
    }
    
    // 计算 K2
    if ((K1[0] & 0x80) == 0) {
        leftShiftOneBit(K1, K2);
    } else {
        leftShiftOneBit(K1, K2);
        xorBytes(K2, Rb, K2, 16);
    }
    
    // 2. 处理消息分组
    n = (msg_len + 15) / 16;  // 计算分组数
    flag = (msg_len == 0) ? 0 : ((msg_len % 16 == 0) ? 1 : 0);
    
    if (n == 0) {
        n = 1;
        flag = 0;
    }
    
    // 处理最后一个分组
    if (flag) {
        // 完整分组: M_last = last_block ^ K1
        xorBytes(&message[16*(n-1)], K1, M_last, 16);
    } else {
        if (msg_len == 0) {
            // 空消息: M_last = K2 ^ (0x80...0)
            memset(M_last, 0, 16);
            M_last[0] = 0x80;
            xorBytes(M_last, K2, M_last, 16);
        } else {
            // 不完整分组: 填充 100...0 后 ^ K2
            size_t rem = msg_len % 16;
            memcpy(M_last, &message[16*(n-1)], rem);
            M_last[rem] = 0x80;
            memset(M_last + rem + 1, 0, 16 - rem - 1);
            xorBytes(M_last, K2, M_last, 16);
        }
    }
    
    // 3. CBC-MAC 计算
    for (i = 0; i < n-1; i++) {
        xorBytes(X, &message[16*i], Y, 16);
        AES128_Encrypt(key, Y, X);
    }
    xorBytes(X, M_last, Y, 16);
    AES128_Encrypt(key, Y, mac);
}
// ==================== CMAC 实现 End ====================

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
    memset(tbox_info->system_hwver,0,sizeof(tbox_info->system_hwver));//暂无主机厂版本
    memset(tbox_info->system_swver,0,sizeof(tbox_info->system_swver));//暂无主机厂版本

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
            IDUMP("fota 0x8788 data recv", ota_state->data, ota_state->data_len);
            fota_upgst_data_put(ota_state->data, fota_fms_upgst_ack, ota_state->data_len);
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
            IDUMP("fota 0x879f data recv", ota_state->data, ota_state->data_len);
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
   
    if (strcmp(file_path->path,UPDATE_FILE_PATH)){
        file_delete(UPDATE_FILE_PATH);
        int ret1 = file_copy(file_path->path,UPDATE_FILE_PATH);
        if (ret1){
            ERROR("copy update file fail!!!: %s(0x%x)",UPDATE_FILE_PATH,ret1);
            return	FOTA_ECODE_FAILED;
        }
        // sync();
        system("sync");
        if (file_exists(UPDATE_FILE_PATH)){
            INFOR("copy update file ok, path:%s, size:%ld k",file_path->path,file_size(UPDATE_FILE_PATH)/1024);
        }else{
            ERROR("copy update file not ok: %s",file_path->path);
            return	FOTA_ECODE_FAILED;
        }
        
    }
    
    Upgrade_struct req, rsp;
    memset(&req, 0, sizeof(req));
    memset(&rsp, 0, sizeof(rsp));
    strncpy(req.m_header.m_sender, "FOTA", sizeof(req.m_header.m_sender));
    strncpy(req.m_msgBody, UPDATE_FILE_PATH, 128);
    req.m_header.m_type = UPG_REQ_MSG_TYPE_UPDATE;
    INFOR("Send upg msg to tb_upg: %s",req.m_msgBody);
    int ret = moduleUpgrade_UpgradeGet_call((uint8_t *)&req, sizeof(req), (uint8_t *)&rsp);
    INFOR("moduleUpgrade_UpgradeGet_call ret :%d, rsp.m_msgBody[0] = %d",ret,rsp.m_msgBody[0]);
    if (rsp.m_msgBody[0] != 1) { /*0 -- fail  1 -- succ */
        WARNN("Trigger failed, reply %d", rsp.m_msgBody[0]);
        return FOTA_ECODE_FAILED;
    }
    fota_update_flag = 1;
    fota_st.reqfail_porg_num = 0;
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
            case CAR_SIGNAL_GET_BATTERY_SOC:
                signal[i].signal_value = get_OTA_SOC(); 
                break;
            case CAR_SIGNAL_GET_AMB_TEMP:
                signal[i].signal_value = get_OTA_AmbAirT(); 
                break;
            case CAR_SIGNAL_GET_VEHI_LOCK:
                signal[i].signal_value = get_OTA_CabAntitheftSts(); 
                break;
            case CAR_SIGNAL_GET_VOID:
                break;
            default:
                ERROR("unknown signal type:%d,num:%d", signal[i].signal_type, i);
                return FOTA_ECODE_PARAERROR;
        }
        INFOR("Get car signal[%d]: type=%d, value=%.2f(0x%x)", i, signal[i].signal_type, signal[i].signal_value, signal[i].signal_value);
    }
    
    return FOTA_ECODE_OK;
}

int fota_NM_status_send_handle(uint8_t ctrl_type)
{
    int retv = 0;
    unsigned code = 0;
    //unsigned ackcnt = 0;
    RVT_SCOM_SYNC_ST command_dat = {0};

    code = MPU_CMD_RMT;
    command_dat.ctrl_type = OTA_UPG_SET; 
    command_dat.id = ctrl_type;
    command_dat.cmd = 0;

    IDUMP("CMD SEND:",&command_dat,sizeof(command_dat));
    // 通过xpc_call接口发送命令，参数格式为：code + 数据指针 + 数据长度
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code, (unsigned)sizeof(command_dat), (void*)&command_dat, sizeof(command_dat));
    if(errno || retv)
    {
        ERROR("xpc_call remote_cmd = %d : error :%d,retv = %d \n",command_dat.id, errno, retv);
        return -1;
    }
    INFOR("xpc_call remote_cmd ok \n");

    return 0;
}

FOTA_ECODE_E fota_tbox_set_car_state_by_singal(FOTA_CAR_SIG_SET_T *signal, uint8_t nums) // 车辆总线信号设置(远程升级模式信号)
{
    if (signal == NULL || nums == 0)
    {
        ERROR("Invalid para");
        return FOTA_ECODE_PARAERROR;
    }
    
    INFOR("call fota_tbox_send_can_message(), nums:%d\n", nums);
    for (int i = 0; i < nums; i++, signal++)
    {
        INFOR("set num(%d)| type: %u, value: %.2f(0x%x)", i, signal->signal_type, signal->signal_value, signal->signal_value);
        switch (signal->signal_type)
        {
            case CAR_SIGNAL_SET_OTA_REMOTE:
            {
                if (signal->signal_value == 0) {
                    fota_NM_status_send_handle(0);
                } else if (signal->signal_value == 1) {
                    fota_NM_status_send_handle(1);
                } else {
                    return FOTA_ECODE_PARAERROR;
                }
                
            }break;
            default:
            {
                ERROR("unknown signal type:%d,num:%d", signal->signal_type, i);
                return FOTA_ECODE_PARAERROR;
            }break;
        }
    }

    return FOTA_ECODE_OK;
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

//设置唤醒
int tbox_set_scheduled_wake_timer(unsigned int ota_arrive_time)
{
    int retv;
    unsigned code = 0;
    code = MPU_OTA_SET_RTC_ALARM;
    
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,(unsigned)sizeof(ota_arrive_time),&ota_arrive_time,sizeof(ota_arrive_time));
    INFOR("fota_tbox_set_timer, data:%04u,retv:%d",ota_arrive_time,retv);
    if(errno || retv)
    {
        ERROR("xpc_call ota_set_timer = %d : error :%d,retv = %d\n",code, errno, retv);
        return -1;
    }
    return 0;
}

FOTA_ECODE_E fota_tbox_set_timer(uint64_t unix_time) // 设置预约时间
{
    uint64_t cur_time = 0;
    tm_get_second(&cur_time);

    if (unix_time == 0) {//取消
        INFOR("(unix_time:%lld),cancel appointment",unix_time);
        ota_arrive_time = 0;
    } else if (unix_time < cur_time) {//当前时间已超过设置时间
        INFOR("(cur:%lld) > (arrive_time:%lld)",cur_time,unix_time);
        return FOTA_ECODE_FAILED;
    } else {//正常设置
        INFOR("cur:%lld,arrive_time:%lld",cur_time,unix_time);
        ota_arrive_time = (unix_time - cur_time);//秒
    }

    if (tbox_set_scheduled_wake_timer(ota_arrive_time))
    {
        return FOTA_ECODE_FAILED;
    }

    INFOR("call fota_tbox_set_timer(), timer:%u\n", ota_arrive_time);
    fota_st.ota_wake_unix_time = unix_time;
    param_set_by_id_u64(PARA_CFG_OTA_Scheduled_Wake_TIME,fota_st.ota_wake_unix_time,1);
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
        fota_st.timeout = 0;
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
        fota_st.timeout = 0;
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

    FOTA_DAT_LOCK();
    if (fota_st.otamode & MODE_RMD_CTRL)//判断远控执行
    {
        if (mode == TBOX_MODE_OTA_BRUSH)
        {
            ERROR("remote ctrl exe in progress");
            FOTA_DAT_UNLOCK();
            return FOTA_ECODE_FAILED;
        }
    }
    else if (fota_st.otamode & MODE_RMD_DIAG)//判断远程诊断执行
    {
        if (mode == TBOX_MODE_OTA_BRUSH || mode == TBOX_MODE_OTA_ECU_VER)
        {
            ERROR("remote diag exe in progress");
            FOTA_DAT_UNLOCK();
            return FOTA_ECODE_FAILED;
        }
    }

    if (mode == TBOX_MODE_OTA_BRUSH) {
        fota_st.otamode |= MODE_OTA_BRUSH;
    } else if (mode == TBOX_MODE_OTA_ECU_VER) {
        fota_st.otamode |= MODE_OTA_ECU_VER;
    } else if (mode == TBOX_MODE_RMD_CTRL) {
        fota_st.otamode |= MODE_RMD_CTRL;
    } else if (mode == TBOX_MODE_RMD_DIAG) {
        fota_st.otamode |= MODE_RMD_DIAG;
    } else if (mode == TBOX_MODE_IDLE) {
        fota_st.otamode &= ~(MODE_OTA_BRUSH | MODE_OTA_ECU_VER);
    }
    
    if(param_set_by_id_u64(PARAM_OTA_MODE,fota_st.otamode,1))
    {
        ERROR("Fail to set PARAM_OTA_MODE from configfile");
        return FOTA_ECODE_FAILED;
    }
    if (mode == TBOX_MODE_OTA_BRUSH || mode == TBOX_MODE_OTA_ECU_VER)//非0值
    {
        fota_st.timeout = SET_TIMEOUT_TIMES;
    }

    INFOR("set tbox ota mode: %d", mode);
    FOTA_DAT_UNLOCK();
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_tbox_mode(FOTA_TBOX_MODE_E *mode) // 获取 TBOX 当前工作模式
{
    if (mode == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    if (fota_st.otamode & MODE_RMD_DIAG) {
        *mode = TBOX_MODE_RMD_DIAG;
    } else if (fota_st.otamode & MODE_RMD_CTRL) {
        *mode = TBOX_MODE_RMD_CTRL;
    } else if (fota_st.otamode & MODE_OTA_BRUSH) {
        *mode = TBOX_MODE_OTA_BRUSH;
    } else if (fota_st.otamode & MODE_OTA_ECU_VER) {
        *mode = TBOX_MODE_OTA_ECU_VER;
    } else {
        *mode = TBOX_MODE_IDLE;
    }

    INFOR("get tbox ota mode: %d %x", *mode, fota_st.otamode);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_set_ota_tmout(uint32_t tmout) // 更新 TBOX 端 OTA 状态维持时间
{
    if (tmout > 65000)
    {
        ERROR("Invalid para: %d", tmout);
        return FOTA_ECODE_PARAERROR;
    }

    if ((fota_st.fota_allow_sleep != SLEEP_CMD_FORBID) && (get_ota_mode()) 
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

FOTA_ECODE_E fota_tbox_inv_cipher_file(FOTA_INV_CIPHER_FILE_T *inv_cipher)                 // 升级包解密
{
    if(inv_cipher == NULL)
    {
        ERROR("Invalid inv cipher pointer");
        return FOTA_ECODE_PARAERROR;
    }
    INFOR("file decrypt:\r\ncipher_flie:%s\r\nplain_flie:%s\r\nkey:%s",inv_cipher->cipher_flie,inv_cipher->plain_flie,inv_cipher->key);

    if(1 != InvCipherFile(inv_cipher->cipher_flie, inv_cipher->key, inv_cipher->plain_flie))//解密接口
    {
        ERROR("file decrypt fail");
        return FOTA_ECODE_FAILED;
    }
    else
    {
        ERROR("file decrypt succeed");
        return FOTA_ECODE_OK;
    }
    
}

FOTA_ECODE_E fota_tbox_pkg_pki_verify(FOTA_PKG_PKI_VERIFY_T *pki_verify)                   // 升级包验签
{
    if(pki_verify == NULL)
    {
        ERROR("Invalid pki verify pointer");
        return FOTA_ECODE_PARAERROR;
    }
    INFOR("fota pkg pki verify info,path:%s,fpkg:%s",pki_verify->path,pki_verify->fpkg);

    char fpkg[256] = {0};
    if (!fota_pkg_pki_verify(pki_verify->path, fpkg))//验签接口
    {
        strcpy(pki_verify->fpkg,fpkg);
        ERROR("fota pkg pki verify succeed,fpkg:%s",fpkg);
        return FOTA_ECODE_OK;
    }
    else
    {
        ERROR("fota pkg pki verify failed");
        return FOTA_ECODE_FAILED;
    }
}

FOTA_ECODE_E fota_tbox_aes_128_cmac(FOTA_AES_128_CMAC_T *cmac) // AES128算法
{
    if(cmac == NULL)
    {
        ERROR("Invalid cmac pointer");
        return FOTA_ECODE_PARAERROR;
    }
    uint8_t par[16] = {0},seed[64] = {0},key[16] = {0};
    memcpy(par,cmac->key_par,sizeof(cmac->key_par));
    memcpy(seed,cmac->seed,cmac->seed_size);

    AES128_CMAC(par, seed, cmac->seed_size, key);
    // INFOR("par  :%02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X", par[0], par[1], par[2], par[3], par[4], par[5], par[6], par[7], par[8], par[9], par[10], par[11], par[12], par[13], par[14], par[15]);
    IDUMP("fota cmac key_par",par,sizeof(par));
    IDUMP("fota cmac seed",seed,cmac->seed_size);
    memcpy(cmac->key,key,sizeof(cmac->key));
    IDUMP("fota cmac key",cmac->key,sizeof(cmac->key));
    // INFOR("key  :%02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X", key[0], key[1], key[2], key[3], key[4], key[5], key[6], key[7], key[8], key[9], key[10], key[11], key[12], key[13], key[14], key[15]);
    return FOTA_ECODE_OK;
}

FOTA_ECODE_E fota_tbox_get_hmi_type(FOTA_HMI_TYPE_E *hmi_type) // 获取HMI标定类型
{
    if (hmi_type == NULL)
    {
        ERROR("para error");
        return FOTA_ECODE_PARAERROR;
    }

    char cfg_char[256] = {0};//配置字-char类型
    char plat[FT_PTF_CONFIG_WORD_LENGTH];//配置字-hex
    unsigned int len = FT_PTF_CONFIG_WORD_LENGTH;
    param_get_by_id_string(PARA_CFG_ID_PLATFORM_CAHR, cfg_char, FT_PTF_CONFIG_WORD_LENGTH);
    str2hex(cfg_char,len*2,(unsigned char*)plat,FT_PTF_CONFIG_WORD_LENGTH);
    INFOR("F1A1_DAT [0]=%X [43]=%X [79]=%X",plat[0],plat[43],plat[79]);

    unsigned char byte43 = (unsigned char)plat[43];
    unsigned char screen_type = (byte43 >> 5) & 0x07; // 取第7~5bit
    INFOR("configuration byte43: 0x%02X, screen_type: 0x%X", byte43, screen_type);

    if(screen_type == 0x1) {
        *hmi_type = FOTA_HMI_TYPE_MP5_10;
    } else if (screen_type == 0x2) {
        *hmi_type = FOTA_HMI_TYPE_MP5_12;
    } else {
        *hmi_type = screen_type;
    }
    INFOR("call fota_tbox_get_hmi_type(), hmi_type:%d\n", *hmi_type);
    return FOTA_ECODE_OK;
}

int tbox_sync_upg_progress(void) //TBOX 升级进度推送
{
    update_info state;
    int ret = 0;
    Upgrade_struct upg_req={0},upg_rsp={0};
    memset((uint8_t *)&upg_req,0,sizeof(upg_req));
    memset((uint8_t *)&upg_rsp,0,sizeof(upg_rsp));
    upg_req.m_header.m_type = UPG_REQ_MSG_TYPE_GET_PROC;
    
    int retry_num = 0;
    do {
        ret = moduleUpgrade_UpgradeGet_call((uint8_t *)&upg_req,sizeof(upg_req),(uint8_t *)&upg_rsp);
        if (ret == 0) {//success
            break; 
        }
        ERROR("moduleUpgrade_UpgradeGet_call fail,ret:%d,retry:%d",ret,retry_num);
        retry_num++;
        usleep(100*1000);//100ms
        if (retry_num == 3)
        {
            return -1;
        }
    } while (retry_num < 3);

    memcpy(&state,&upg_rsp.m_msgBody,sizeof(update_info));
    switch (state.cur_state)
    {   
        case UPDATE_REBOOT:
        case UPDATE_ING: {
            fota_prog_info.type = 1;
            // fota_prog_info.progress = ((tm_get_time() - fota_st.ota_starttime)/OTA_UPG_TIME);
            fota_prog_info.progress = state.progress;
            INFOR("upgrade ing(%d)",state.cur_state);
        }break;
        case UPDATE_FAIL: {
            INFOR("upgrade faild,reason:%s",state.mesg);
            fota_prog_info.type = 2;
            fota_prog_info.result = state.ecode;
            fota_update_flag = 0;
            fota_st.ota_starttime = 0;
            param_set_by_id_u64(PARA_CFG_OTA_START_TIME,fota_st.ota_starttime,1);

        }break;
        case UPDATE_SUCC: {
            INFOR("upgrade success");
            fota_prog_info.type = 2;
            fota_prog_info.result = 0;
            fota_prog_info.progress = 100;
            fota_update_flag = 0;
            fota_st.ota_starttime = 0;
            param_set_by_id_u64(PARA_CFG_OTA_START_TIME,fota_st.ota_starttime,1);
        }break;
        default:
            ERROR("upgrade unknown st(%d)",state.cur_state);
            if (++fota_st.reqfail_porg_num > 10)
            {
                fota_update_flag = 0;
                fota_prog_info.type = 2;
                fota_prog_info.result = 0xff;
                fota_st.ota_starttime = 0;
                param_set_by_id_u64(PARA_CFG_OTA_START_TIME,fota_st.ota_starttime,1);
            }
            else
            {
                return -1;//跳过本次同步升级进度
            }
        break;
    }

    retry_num = 0;
    do {
        ret = fota_tbox_post_upg_progress(&fota_prog_info);
        if (ret == FOTA_ECODE_OK) {
            break; 
        }
        ERROR("fota_tbox_post_upg_progress fail,ret:%d,retry:%d",ret,retry_num);
        retry_num++;
        usleep(100*1000);//100ms
    } while (retry_num < 3);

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
    static uint32_t last_timeout = 0;
    int retry_num = 0, ret = 0;

    // if(fota_allow_sleep == SLEEP_CMD_FORBID){
    if(fota_st.timeout){
        if(ringout_waketime == 0 || fota_st.timeout != last_timeout){//首次设置或时间更新
            last_timeout = fota_st.timeout;
            ringout_waketime = tm_get_time()+ (fota_st.timeout * 1000);//计时TMOUT 时间到达时间戳
            do {
                ret = fota_set_wake(1,fota_st.timeout);
                if (ret == 0) {//success
                    break; 
                }
                ERROR("fota_set_wake fail,ret:%d,retry:%d",ret,retry_num);
                retry_num++;
                usleep(100*1000);//100ms
            } while (retry_num < 3);
            param_set_by_id_u64(PARA_CFG_OTA_WAKE_TIMEOUT,(uint32_t)fota_st.timeout,1);
            INFOR("fota set timeout cfg:%d",fota_st.timeout);
        }
        if(tm_get_time() >= (ringout_waketime + 1000))
        {
            /*
            1、将车辆设置接口 FOTA_CAR_SIG_SET_T 中的所有 CAN 信号设置为 0 (fota_tbox_set_car_state_by_singal)
            2、若 TBOX 无其他业务需要，应允许车辆进入休眠模式
            3、若 TBOX 无其他业务需要，应允许 TBOX 进入休眠模式
            4、将 fota_tbox_set_tbox_mode 接口设置的 TBOX 工作模式设置为 0
            */   
            FOTA_CAR_SIG_SET_T signal[CAR_SIGNAL_SET_MAX_NUM -1] = {0};
            for (int i = 1; i < CAR_SIGNAL_SET_MAX_NUM; i++)
            {
                signal[i-1].signal_type = i;
                signal[i-1].signal_value = 0;
            }
            fota_tbox_set_car_state_by_singal(signal,CAR_SIGNAL_SET_MAX_NUM -1);

            fota_st.fota_allow_sleep = SLEEP_CMD_ALLOW;
            ringout_waketime = 0;
            fota_st.timeout = 0;
            param_set_by_id_u64(PARA_CFG_OTA_WAKE_TIMEOUT,(uint32_t)fota_st.timeout,1); 
            do {
                ret = fota_set_wake(0,fota_st.timeout);
                if (ret == 0) {//success
                    break; 
                }
                ERROR("fota_set_wake fail,ret:%d,retry:%d",ret,retry_num);
                retry_num++;
                usleep(100*1000);//100ms
            } while (retry_num < 3);
            fota_st.otamode &= ~(MODE_OTA_BRUSH | MODE_OTA_ECU_VER);
            param_set_by_id_u64(PARAM_OTA_MODE,(uint8_t)fota_st.otamode,1);
            INFOR("fota timeout,set status is idle");
            last_timeout = 0;
        }
    }
    else{
        ringout_waketime = 0;
        if (last_timeout)
        {
            int retry_num = 0;
            fota_st.fota_allow_sleep = SLEEP_CMD_ALLOW;
            ringout_waketime = 0;
            fota_st.timeout = 0;
            param_set_by_id_u64(PARA_CFG_OTA_WAKE_TIMEOUT,(uint32_t)fota_st.timeout,1);
            do {
                ret = fota_set_wake(0,fota_st.timeout);
                if (ret == 0) {//success
                    break; 
                }
                ERROR("fota_set_wake fail,ret:%d,retry:%d",ret,retry_num);
                retry_num++;
                usleep(100*1000);//100ms
            } while (retry_num < 3);
            fota_st.otamode &= ~(MODE_OTA_BRUSH | MODE_OTA_ECU_VER);
            param_set_by_id_u64(PARAM_OTA_MODE,(uint8_t)fota_st.otamode,1);       
            INFOR("fota set timeout is 0,set status is idle");
            last_timeout = 0;
        }
    }
}

void manual_trigger(int type) //PM变化相关的事件触发传递到FOTA
{
    INFOR("fota trigger type:%d\n", type);
    FOTA_TRIGGER_T trigger =
        {
            .type = type,
            .arg = {0},
            .arg_len = 0,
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

    do {
        ret = fota_tbox_trigger(&trigger);
        if (ret == FOTA_ECODE_OK) {//success
            break; 
        }
        ERROR("fota_tbox_trigger fail,ret:%d,retry:%d",ret,try_nums);
        try_nums++;
        usleep(100*1000);//100ms
    } while (try_nums < 3);

    INFOR("call fota_tbox_trigger() success, len:%d", len);
    return 0;
}

uint8_t recv_poweroff = 0;//因foton新增逻辑(pm_keep_alive)导致一次断主电多次收到REQPOWEROFF事件,新增补偿逻辑屏蔽多余REQPOWEROFF事件
void set_fota_poweroff_st(uint8_t poweroff_st)
{
    recv_poweroff = poweroff_st;
    if (recv_poweroff == 1 && PM_M_REQPOWEROFF == pmst)//内部收到且事件为REQPOWEROFF
    {
        manual_trigger(FOTA_TRIGGER_HMI);
    }
}

static void check_pmst_trigger(int pmst) //检查PM变化类型,通知OTA状态改变
{
    if (PM_M_SLEEPIND == pmst)
    {
        manual_trigger(FOTA_TRIGGER_GOTO_SLEEP);
    }
    // else if (PM_M_REQPOWEROFF == pmst && recv_poweroff)
    // {
    //     manual_trigger(FOTA_TRIGGER_HMI);
    // } 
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

// static uint32_t FOTA_msgid[] = {0x3A5, 0x3A2, 0x5A5, 0x18FF3197, 0x3A7, 0x18FFDF97, 0x5A7, 0x18FF0917, 0x18FFDE4A, 0x18FFDF17};
static uint32_t FOTA_msgid[] = {0x98FF1BEE,0x98FFDE4A,0x98FFDF97};//原扩展ID第31位置1即为代码中ID

int fota_can_fitter(uint32_t id)
{
    int i;
    for ( i= 0;  i < (sizeof(FOTA_msgid) / sizeof(uint32_t));  i++)
    {
        // if ((id & 0x1FFFFFFF) == FOTA_msgid[i])
        if (id == FOTA_msgid[i])//不做位计算,直接比对原值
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
            can_msg[0].id = pdu->msid & (0x1FFFFFFF);
            can_msg[0].port = (pdu->port + 1);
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
                        can_msg[j].id = pdu->msid & (0x1FFFFFFF);
                        can_msg[j].port = (pdu->port + 1);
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

static int
paramcb_FOTA_GETPARM(unsigned int paramid, paramer_struct *arg1, unsigned int arg2)
{
    if(!arg1)
    {
        ERROR("cfg paramer callback arg1 is null !");
        return -1;
    }

    // paramer_struct *cfg_param = arg1;
    // INFOR("paramcb_fota!paramid: %u,value:%llu",paramid,cfg_param->val_u);
    switch(paramid)
    {
        case PARA_CFG_ID_VIN:
        {
            manual_trigger(FOTA_TRIGGER_HMI);//通知
            break;
        }
        default:
        break;
    }
    return 0;
}
DECLARE_PARAMCB(FOTA_GETPARM);

void RDS_Thread_Create(void *(*func)(void *))
{
    WARNN("RDS_Thread_Create");
    pthread_t thread;
    pthread_create(&thread,NULL,func,NULL);
    pthread_detach(thread);
}

enum RDS_STATE_T rds_tbox_get_car_vin(char* vin)//获取VIN,char*在接口外部创建空间,固定size为17
{
    if (vin == NULL)
    {
        ERROR("para error");
        return RDS_FAIL;
    }

    if(param_get_by_id_string(PARA_CFG_ID_VIN, vin, 17))
    {
        ERROR("Fail to get PARA_CFG_ID_VIN from configfile");
        return RDS_FAIL;
    }

    INFOR("call rds_tbox_get_car_vin(), vin:%s", vin);
    return RDS_OK;
}

enum RDS_STATE_T rds_tbox_get_ignstatus(enum RDS_IGN_STATUS* ign)//获取IGN状态
{
    if (ign == NULL)
    {
        ERROR("para error");
        return RDS_FAIL;
    }

    if(dev_get_KL15_signal() == 0)//IGN OFF
    {
        *ign = RDS_IGN_OFF;
    } 
    else
    {
        *ign = RDS_IGN_ON;
    }
    INFOR("call rds_tbox_get_ignstatus(), state:%d\n", *ign);

	return RDS_OK;
}


enum RDS_STATE_T rds_tbox_set_tbox_mode(enum RDS_MODE_CMD cmd)//设置TBOX模式
{
    if (cmd != RDS_DIAG_MODE_ENTER_CMD && cmd != RDS_IDLE_MODE_ENTER_CMD)
    {
        ERROR("Invalid TBOX mode: %d", cmd);
        return RDS_FAIL;
    }

    FOTA_DAT_LOCK();
    if (fota_st.otamode & MODE_RMD_CTRL)//判断远控执行
    {
        INFOR("remote ctrl exe in progress");
    }
    else if (get_ota_mode())//判断OTA执行
    {
        ERROR("ota in progress");
        FOTA_DAT_UNLOCK();
        return RDS_FAIL;
    }

    if (cmd == RDS_DIAG_MODE_ENTER_CMD) {
        fota_st.otamode |= MODE_RMD_DIAG;
    } else if (cmd == RDS_IDLE_MODE_ENTER_CMD) {
        fota_st.otamode &= ~(MODE_RMD_DIAG);
    }

    INFOR("set tbox ota mode: %d %02x", cmd, fota_st.otamode);
    FOTA_DAT_UNLOCK();
	return RDS_OK;
}

enum RDS_STATE_T rds_tbox_get_tbox_mode(enum RDS_MODE_CMD* cmd)//获取TBOX模式
{
    if (cmd == NULL)
    {
        ERROR("para error");
        return RDS_FAIL;
    }

    if (get_ota_mode()) {
        *cmd = RDS_OTA_MODE_ENTER_CMD;
    } else if (fota_st.otamode & MODE_RMD_DIAG) {
        *cmd = RDS_DIAG_MODE_ENTER_CMD;
    } else if (fota_st.otamode == MODE_IDLE) {
        *cmd = RDS_IDLE_MODE_ENTER_CMD;
    } else {
        *cmd = RDS_UNKNOWN_MODE_CMD;
    }

    INFOR("get tbox ota mode: %d %02x", *cmd, fota_st.otamode);
    return RDS_OK;
}

enum RDS_STATE_T rds_tbox_get_vehicle_status(RDS_VSTATUS_T* vstatus)//获取车辆信号
{
    if (vstatus == NULL)
    {
        ERROR("para error");
        return RDS_FAIL;
    }

    INFOR("Get sig type:%d",vstatus->type);
	if (vstatus->type ==  RDS_VSTATUS_TYPE_VSPEED)
    {
        vstatus->u.vspeed = get_OTA_VehicleSpeed();
        INFOR("Get signal[%d]: signal value=%d", vstatus->type, vstatus->u.vspeed);
    }
	else if (vstatus->type ==  RDS_VSTATUS_TYPE_GEAR)
    {
        uint8_t tmp = get_RDS_sdk_Gears();
        if (tmp == 0x0) {
            vstatus->u.gear = 'N';
        } else if (tmp == 0x1) {
            vstatus->u.gear = 'D';
        } else if (tmp == 0x2) {
            vstatus->u.gear = 'R';
        } else {
            vstatus->u.gear = 0xff;
        }

        INFOR("Get signal[%d]: signal value=%d(u:0x%x %c)", vstatus->type, tmp, vstatus->u.gear, vstatus->u.gear);
    }  
	else if (vstatus->type ==  RDS_VSTATUS_TYPE_ENGINE_STATUS)
    {
		uint8_t tmp = get_OTA_HVConnect_st();
        if (tmp == 0x0) {
            vstatus->u.engine_status = 'N';
        } else {
            vstatus->u.engine_status = 'Y';
        }
        INFOR("Get signal[%d]: signal value=%d(u:0x%x %c)", vstatus->type, tmp, vstatus->u.engine_status, vstatus->u.engine_status);
    }
	else if (vstatus->type ==  RDS_VSTATUS_TYPE_EPBLOCK)
    {
        uint8_t tmp = get_OTA_ParkingBrake();
        if (tmp == 0x1) {
            vstatus->u.epblock = true;
        } else {
            vstatus->u.epblock = false;
        }
        INFOR("Get signal[%d]: signal value=%d(u:0x%x)", vstatus->type, tmp, vstatus->u.epblock);
    }
	else if (vstatus->type ==  RDS_VSTATUS_TYPE_SOC)
    {
        vstatus->u.soc = get_RDS_sdk_VBUS_SOC();
        INFOR("Get signal[%d]: signal value=%d", vstatus->type, vstatus->u.soc);
    }
	else if (vstatus->type ==  RDS_VSTATUS_TYPE_SOC_VOLTAGE)
    {
        vstatus->u.soc_voltage = get_RDS_sdk_DCVolt();
        INFOR("Get signal[%d]: signal value=%d", vstatus->type, vstatus->u.soc_voltage);
    }
	else if (vstatus->type ==  RDS_VSTATUS_TYPE_CHARGE_STATE)
    {
        uint8_t tmp = get_vehi_charge();
        if (tmp == 0x0) {
            vstatus->u.charge_state = false;//非充电
        } else {
            vstatus->u.charge_state = true;
        }
        INFOR("Get signal[%d]: signal value=%d(u:0x%x)", vstatus->type, tmp, vstatus->u.charge_state);
    }
		
	return RDS_OK;
}

int rds_tbox_get_RemoteDiagAuthnResult()//获取远程诊断授权信号
{
    return get_RDS_sdk_RemoteDiagAuthnResult();
}

enum RDS_STATE_T rds_tbox_send_rds_result(enum RDS_DSTATUS_T dstatus)
{
    if (dstatus > RDS_DSTATUS_TYPE_FAIL || dstatus < RDS_DSTATUS_TYPE_IDLE)
    {
        ERROR("Invalid value: %d", dstatus);
        return RDS_FAIL;
    }

    int retv;
    unsigned code = 0;
    uint8_t data = 0;

    code = MPU_REMOTE_DIAG_RESULT;
    data = dstatus;
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,sizeof(data),(void*)&data,sizeof(data));
    INFOR("rds_tbox_send_rds_result, data[0]:%02x,retv:%d",data,retv);
    if(errno || retv)
    {
        ERROR("xpc_call ota_wake = %d : error :%d,retv = %d\n",code, errno, retv);
        return RDS_FAIL;
    }

    INFOR("rds_tbox_send_rds_result: %d", dstatus);
    return RDS_OK;
}

enum RDS_STATE_T rds_tbox_send_rds_information(enum RDS_INFO rdsinfo)
{
    if (rdsinfo > RDS_INFO_3 || rdsinfo < RDS_INFO_0)
    {
        ERROR("Invalid value: %d", rdsinfo);
        return RDS_FAIL;
    }

    int retv;
    unsigned code = 0;
    uint8_t data = 0;

    code = MPU_REMOTE_DIAG_DISPINFO;
    data = rdsinfo;
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,sizeof(data),(void*)&data,sizeof(data));
    INFOR("rds_tbox_send_rds_information, data[0]:%02x,retv:%d",data,retv);
    if(errno || retv)
    {
        ERROR("xpc_call ota_wake = %d : error :%d,retv = %d\n",code, errno, retv);
        return RDS_FAIL;
    }

    INFOR("rds_tbox_send_rds_information: %d", rdsinfo);
    return RDS_OK;
}

enum RDS_STATE_T rds_tbox_send_rds_auth_req()
{
    int retv;
    unsigned code = 0;
    uint8_t data = 0;

    // INFOR("rds_tbox_send_rds_auth_req: %d", data);

    code = MPU_REMOTE_DIAG_AUTH_REQ;
    data = 1;
    errno = xpc_call("MPU_CMD_MSG", &retv, "%u%*p%u", code,sizeof(data),(void*)&data,sizeof(data));
    INFOR("rds_tbox_send_rds_auth_req, data[0]:%02x,retv:%d",data,retv);
    if(errno || retv)
    {
        ERROR("xpc_call ota_wake = %d : error :%d,retv = %d\n",code, errno, retv);
        return RDS_FAIL;
    }

    INFOR("rds_tbox_send_rds_auth_req: %d", data);
    return RDS_OK;
}

static RDS_FUNC_T  rds_func;//远程诊断sdk
static void *RDS_func_cb_reg(void *arg)
{
    rds_func.esync_get_ignstatus = (enum RDS_STATE_T (*)(enum RDS_IGN_STATUS*))rds_tbox_get_ignstatus;
    rds_func.esync_get_tbox_mode = (enum RDS_STATE_T (*)(enum RDS_MODE_CMD*))rds_tbox_get_tbox_mode;
    rds_func.esync_get_vehicle_status = (enum RDS_STATE_T (*)(RDS_VSTATUS_T*))rds_tbox_get_vehicle_status;
    rds_func.esync_get_vin = (enum RDS_STATE_T (*)(char*))rds_tbox_get_car_vin;
    rds_func.esync_set_tbox_mode = (enum RDS_STATE_T (*)(enum RDS_MODE_CMD))rds_tbox_set_tbox_mode;
    rds_func.esync_recv_rds_auth_result = (int(*)())rds_tbox_get_RemoteDiagAuthnResult;
    rds_func.esync_send_rds_auth_req = (enum RDS_STATE_T (*)())rds_tbox_send_rds_auth_req;
    rds_func.esync_send_rds_result = (enum RDS_STATE_T (*)(enum RDS_DSTATUS_T))rds_tbox_send_rds_result;
    rds_func.esync_send_rds_information = (enum RDS_STATE_T (*)(enum RDS_INFO))rds_tbox_send_rds_information;

    // 注册TBOX功能回调函数
    INFOR("Registering RDS function callbacks...");
    // INFOR("  esync_send_rds_auth_req: %p", rds_func.esync_send_rds_auth_req);
    // INFOR("  esync_send_rds_result: %p", rds_func.esync_send_rds_result);
    // INFOR("  esync_send_rds_information: %p", rds_func.esync_send_rds_information);
    // INFOR("  esync_recv_rds_auth_result: %p", rds_func.esync_recv_rds_auth_result);
    while (1)
    {
        int retval = rds_tbox_func_cb_register(&rds_func);//阻塞执行
        INFOR("Init func retval=%d", retval);
        sleep(10);
    }

    return NULL;
}

static FOTA_FUNC_T fota_func;//fota
static void task_FOTA(void)
{
    static uint64_t sync_time = 0;
    int last_pmst = PM_INVALID;
    uint8_t kl15_st;
	int retval = -1;
    uint64_t sys_start_time = tm_get_time();
    
    INFOR("SDK therad running ");
    {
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
        fota_func.fota_tbox_get_car_state_by_signal = fota_tbox_get_car_state_by_singal;
        fota_func.fota_tbox_set_car_state_by_signal = fota_tbox_set_car_state_by_singal;
        fota_func.fota_tbox_send_can_message = fota_tbox_send_can_message;
        fota_func.fota_tbox_set_timer = fota_tbox_set_timer;
        fota_func.fota_tbox_set_wake_car = fota_tbox_set_wake_car;
        fota_func.fota_tbox_set_sleep = fota_tbox_set_sleep;
        fota_func.fota_tbox_set_tbox_mode = fota_tbox_set_tbox_mode;
        fota_func.fota_tbox_get_tbox_mode = fota_tbox_get_tbox_mode;
        fota_func.fota_tbox_set_ota_tmout = fota_tbox_set_ota_tmout;
        fota_func.fota_tbox_get_net_intf_name = fota_tbox_get_net_intf_name;
        fota_func.fota_tbox_inv_cipher_file = fota_tbox_inv_cipher_file;
        fota_func.fota_tbox_pkg_pki_verify = fota_tbox_pkg_pki_verify;
        fota_func.fota_tbox_aes_128_cmac = fota_tbox_aes_128_cmac;
        fota_func.fota_tbox_get_hmi_type = fota_tbox_get_hmi_type;

        // 注册TBOX功能回调函数
        INFOR("Registering FOTA function callbacks...");
        retval = fota_tbox_func_cb_register(&fota_func);
        INFOR("Init func retval=%d", retval);
    }

    RDS_Thread_Create(RDS_func_cb_reg);

    sleep(5);
    
    //tbox获取文件版本号
    FOTA_VER_T lib_ver,ota_ver;
    memset(&lib_ver, 0, sizeof(lib_ver));
    memset(&ota_ver, 0, sizeof(ota_ver));
    FOTA_ECODE_E ret1,ret2;
    ret1 = fota_tbox_get_lib_ver(&lib_ver);
    ret2 = fota_tbox_get_ota_ver(&ota_ver);
    INFOR("=====RDS VERSION: %s=====", get_rds_version());
    INFOR("LIBRARY VERSION: %s(%d), ret:%d", lib_ver.ver, lib_ver.ver_len, ret1);
    INFOR("    OTA VERSION: %s(%d), ret:%d", ota_ver.ver, ota_ver.ver_len, ret2);

    int ret3 = param_get_by_id_u32(PARA_CFG_OTA_WAKE_TIMEOUT,&fota_st.timeout);
    INFOR("OTA wake timeout time: %d, ret:%d", fota_st.timeout, ret3);
    int ret4 = param_get_by_id_u64(PARA_CFG_OTA_START_TIME,&fota_st.ota_starttime);
    INFOR("OTA start time: %d, ret:%d", fota_st.ota_starttime, ret4);
    int ret5 = param_get_by_id_u8(PARAM_OTA_MODE,&fota_st.otamode);
    INFOR("OTA mode: %d, ret:%d", fota_st.otamode, ret5);
    int ret6 = param_get_by_id_u64(PARA_CFG_OTA_Scheduled_Wake_TIME,&fota_st.ota_wake_unix_time);
    INFOR("OTA scheduled wake time: %d, ret:%d", fota_st.ota_wake_unix_time, ret6);
    fota_st.otamode &= ~(MODE_RMD_DIAG | MODE_RMD_CTRL);//清除标志
    param_set_by_id_u64(PARAM_OTA_MODE,fota_st.otamode,1);
    if (fota_st.ota_starttime)
    {
        fota_update_flag = 1;
    }
    if (fota_st.ota_wake_unix_time)//mcu未保存闹钟则设置
    {
        uint64_t cur_time = 0;
        tm_get_second(&cur_time);
        if (fota_st.ota_wake_unix_time > cur_time)
        {
            ota_arrive_time = (fota_st.ota_wake_unix_time - cur_time);
            tbox_set_scheduled_wake_timer(ota_arrive_time);
        } else {
            ERROR("OTA scheduled wake time %lld, exceeds the current time %lld", fota_st.ota_wake_unix_time, cur_time);
        }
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

        if ((tm_get_time() - sys_start_time > START_SYNCPROG_TIMES) && (tm_get_time() - sync_time > SYNC_PROG_TIMES))
        {
            sync_time = tm_get_time();//
            sync_update_st();
        }

        if (fota_st.ota_wake_unix_time)//有预约
        {
            uint64_t cur_time = 0;
            tm_get_second(&cur_time);
            if (cur_time > fota_st.ota_wake_unix_time)
            {
                manual_trigger(FOTA_TRIGGER_RTC);
                fota_st.ota_wake_unix_time = 0;
                param_set_by_id_u64(PARA_CFG_OTA_Scheduled_Wake_TIME,fota_st.ota_wake_unix_time,1);
            }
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
                if (FOTA_ECODE_OK == fota_tbox_self_upg(&file_path))
                {
                    shellprintf("set ota mode 1\r\n");
                    fota_st.otamode |= MODE_OTA_BRUSH;
                    param_set_by_id_u64(PARAM_OTA_MODE,(uint8_t)fota_st.otamode,1);
                }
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
                 tbox_info.partno, tbox_info.supplier, tbox_info.vendor_hwver, tbox_info.vendor_swver, tbox_info.system_hwver, tbox_info.system_swver);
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
        else if (argv[0][0] == '7'){
            if (fota_func.fota_tbox_get_hmi_type == NULL){
                shellprintf(" error:func NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                FOTA_HMI_TYPE_E hmi_type;
                fota_func.fota_tbox_get_hmi_type(&hmi_type);
                shellprintf("\r\n get hmi type st: %d\r\n", hmi_type);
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
            can_msg.edl = 0;
            can_msg.port = 1;
            can_msg.dlc = 8;
            unsigned char m[8] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
            memcpy(can_msg.data,m,8);
            fota_func.fota_tbox_send_can_message(&can_msg,1);
        }
        else if (argv[0][0] == '1'){//3帧
            FOTA_CAN_MESSAGE_T can_msg[3] = {0};
            can_msg[0].id = 0x2F1;
            can_msg[0].edl = 1;
            can_msg[0].port = 1;
            can_msg[0].dlc = 8;
            can_msg[1].id = 0x2F2;
            can_msg[1].edl = 0;
            can_msg[1].port = 2;
            can_msg[1].dlc = 8;
            can_msg[2].id = 0x2F3;
            can_msg[2].edl = 0;
            can_msg[2].port = 2;
            can_msg[2].dlc = 8;
            fota_func.fota_tbox_send_can_message(can_msg,3);
        }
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
            fota_st.timeout = 0;
            param_set_by_id_u64(PARA_CFG_OTA_WAKE_TIMEOUT,(uint32_t)fota_st.timeout,1);
        }else if (argv[0][0] == '1'){
            fota_func.fota_tbox_set_tbox_mode(TBOX_MODE_OTA_BRUSH);
        }else if (argv[0][0] == '2'){
            fota_func.fota_tbox_set_tbox_mode(TBOX_MODE_OTA_ECU_VER);
        }else if (argv[0][0] == '3'){
            fota_func.fota_tbox_set_tbox_mode(TBOX_MODE_RMD_CTRL);
        }else if (argv[0][0] == '4'){
            fota_func.fota_tbox_set_tbox_mode(TBOX_MODE_RMD_DIAG);
        }else if (argv[0][0] == '5'){
            fota_st.otamode = 0;
            param_set_by_id_u64(PARAM_OTA_MODE,fota_st.otamode,1);
        }else if (argv[0][0] == 'g' || argv[0][0] == 'G'){
            FOTA_TBOX_MODE_E mode;
            fota_func.fota_tbox_get_tbox_mode(&mode);
            shellprintf("\r\n get tbox mode: %d\r\n", mode);
        }
        else if (argv[0][0] == '5')
        {
            PM_STRUCT info;
            strcpy((char *)info.pname,"FOTA_SHELL");
            info.sleep_mode = PM_M_REQRESET_MPU;
            modulePM_set_pm_state_call((uint8_t *)&info,sizeof(PM_STRUCT));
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
        char *note[CAR_SIGNAL_GET_MAX_NUM +1] = {
            "void","power st","speed","gear","handbrake","eng spe","high vol","charge st","bat vol","bat soc","amb temp","lock vehi st"
        };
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

static int shcmd_fotasetsigst(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotasetmode error!\r\n");
        shellprintf(" usage: fotasetmode <0/1/2/3/4>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        // char *note[CAR_SIGNAL_SET_MAX_NUM ] = {
        //     "void","ota remote",
        // };
        FOTA_CAR_SIG_SET_T signal[CAR_SIGNAL_SET_MAX_NUM -1] = {0};
        if (argv[0][0] == '0'){
            for (int i = 1; i < CAR_SIGNAL_SET_MAX_NUM; i++)
            {
                signal[i-1].signal_type = i;
                signal[i-1].signal_value = 0;
            }
        }else if (argv[0][0] == '1'){
            for (int i = 1; i < CAR_SIGNAL_SET_MAX_NUM; i++)
            {
                signal[i-1].signal_type = i;
                signal[i-1].signal_value = 1;
            }
        }
        fota_func.fota_tbox_set_car_state_by_signal(signal,CAR_SIGNAL_SET_MAX_NUM -1);
    }
    shellprintf("cmd execute completed\r\n");

    return 0;
}
DECLARE_SHCMD(fotasetsigst, "fotagetsigst", "Usage:fotagetsigst\n");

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

static int shcmd_fotacmac(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:fotacmac error!\r\n");
        shellprintf(" usage: fotacmac <1/2/3/4>\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (argv[0][0] == '1'){
            FOTA_AES_128_CMAC_T cmac_info = {
                .key_par = {0x2B,0x7E,0x15,0x16,0x28,0xAE,0xD2,0xA6,0xAB,0xF7,0x15,0x88,0x09,0xCF,0x4F,0x3C},
                .seed = {0x0},
                .seed_size = 0,
                .key = {0x0},
            };
            shellprintf("Example #1\r\n");
            fota_func.fota_tbox_aes_128_cmac(&cmac_info);
        }else if (argv[0][0] == '2'){
            FOTA_AES_128_CMAC_T cmac_info = {
                .key_par = {0x2B,0x7E,0x15,0x16,0x28,0xAE,0xD2,0xA6,0xAB,0xF7,0x15,0x88,0x09,0xCF,0x4F,0x3C},
                .seed    = {0x6B,0xC1,0xBE,0xE2,0x2E,0x40,0x9F,0x96,0xE9,0x3D,0x7E,0x11,0x73,0x93,0x17,0x2A},
                .seed_size = 16,
                .key = {0x0},
            };
            shellprintf("Example #2\r\n");
            fota_func.fota_tbox_aes_128_cmac(&cmac_info);
        }else if (argv[0][0] == '3'){
            FOTA_AES_128_CMAC_T cmac_info = {
                .key_par = {0x2B,0x7E,0x15,0x16,0x28,0xAE,0xD2,0xA6,0xAB,0xF7,0x15,0x88,0x09,0xCF,0x4F,0x3C},
                .seed    = {0x6B,0xC1,0xBE,0xE2,0x2E,0x40,0x9F,0x96,0xE9,0x3D,0x7E,0x11,0x73,0x93,0x17,0x2A,0xAE,0x2D,0x8A,0x57},
                .seed_size = 20,
                .key = {0x0},
            };
            shellprintf("Example #3\r\n");
            fota_func.fota_tbox_aes_128_cmac(&cmac_info);
        }else if (argv[0][0] == '4'){
            FOTA_AES_128_CMAC_T cmac_info = {
                .key_par = {0x2B,0x7E,0x15,0x16,0x28,0xAE,0xD2,0xA6,0xAB,0xF7,0x15,0x88,0x09,0xCF,0x4F,0x3C},
                .seed    = {0x6B,0xC1,0xBE,0xE2,0x2E,0x40,0x9F,0x96,0xE9,0x3D,0x7E,0x11,0x73,0x93,0x17,0x2A,0xAE,0x2D,0x8A,0x57,
                    0x1E,0x03,0xAC,0x9C,0x9E,0xB7,0x6F,0xAC,0x45,0xAF,0x8E,0x51,0x30,0xC8,0x1C,0x46,0xA3,0x5C,0xE4,0x11,0xE5,0xFB,
                    0xC1,0x19,0x1A,0x0A,0x52,0xEF,0xF6,0x9F,0x24,0x45,0xDF,0x4F,0x9B,0x17,0xAD,0x2B,0x41,0x7B,0xE6,0x6C,0x37,0x10},
                .seed_size = 64,
                .key = {0x0},
            };
            shellprintf("Example #4\r\n");
            fota_func.fota_tbox_aes_128_cmac(&cmac_info);
        }
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(fotacmac, "fotacmac", "Usage:fotacmac <1/2/3/4>\n");

static int shcmd_rdstest(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:rdstest error!\r\n");
        shellprintf(" usage: rdstest [0/1/2/3]\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (argv[0][0] == '0'){
            if (rds_func.esync_get_ignstatus == NULL){
                shellprintf(" error:func esync_get_ignstatus NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                enum RDS_IGN_STATUS ign = 0;
                rds_func.esync_get_ignstatus(&ign);
                shellprintf("\r\n get ignstatus info:%d\r\n",ign);
            }
        }
        else if (argv[0][0] == '1'){
            if (rds_func.esync_get_vin == NULL){
                shellprintf(" error:func esync_get_vin NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                char vin[17] = {0};
                rds_func.esync_get_vin(vin);
                shellprintf("\r\n get vin info:%s\r\n",vin);
            }
        }
        else if (argv[0][0] == 'g'){
            if (rds_func.esync_get_tbox_mode == NULL){
                shellprintf(" error:func esync_get_tbox_mode NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                enum RDS_MODE_CMD mode = 0;
                rds_func.esync_get_tbox_mode(&mode);
                shellprintf("\r\n get tbox mode info:%d\r\n",mode);
            }
        }
    }else if(2 == argc){
        if (argv[0][0] == '0'){
            if (argv[1][0] == '0')
            {
                if (rds_func.esync_set_tbox_mode == NULL){
                    shellprintf(" error:func esync_set_tbox_mode NULL!\r\n");
                    return SHELL_READ_MSG_FAILED;
                }else{
                    rds_func.esync_set_tbox_mode(RDS_DIAG_MODE_ENTER_CMD);
                }
            }
            else if (argv[1][0] == '1')
            {
                if (rds_func.esync_set_tbox_mode == NULL){
                    shellprintf(" error:func esync_set_tbox_mode NULL!\r\n");
                    return SHELL_READ_MSG_FAILED;
                }else{
                    rds_func.esync_set_tbox_mode(RDS_IDLE_MODE_ENTER_CMD);
                }
            }
        }
        else if (argv[0][0] == '1'){
            if (argv[1][0] == '1')
            {
                if (rds_func.esync_get_vehicle_status == NULL){
                    shellprintf(" error:func esync_get_vehicle_status NULL!\r\n");
                    return SHELL_READ_MSG_FAILED;
                }else{
                    RDS_VSTATUS_T signal = {1,{0}};
                    rds_func.esync_get_vehicle_status(&signal);
                    shellprintf("signal[%d],value:%d\r\n",signal.type,signal.u.vspeed);
                }
            }
            else if (argv[1][0] == '2')
            {
                if (rds_func.esync_get_vehicle_status == NULL){
                    shellprintf(" error:func esync_get_vehicle_status NULL!\r\n");
                    return SHELL_READ_MSG_FAILED;
                }else{
                    RDS_VSTATUS_T signal = {2,{0}};
                    rds_func.esync_get_vehicle_status(&signal);
                    shellprintf("signal[%d],value:%d\r\n",signal.type,signal.u.gear);
                }
            }
            else if (argv[1][0] == '3')
            {
                if (rds_func.esync_get_vehicle_status == NULL){
                    shellprintf(" error:func esync_get_vehicle_status NULL!\r\n");
                    return SHELL_READ_MSG_FAILED;
                }else{
                    RDS_VSTATUS_T signal = {3,{0}};
                    rds_func.esync_get_vehicle_status(&signal);
                    shellprintf("signal[%d],value:%d\r\n",signal.type,signal.u.engine_status);
                }
            }
            else if (argv[1][0] == '4')
            {
                if (rds_func.esync_get_vehicle_status == NULL){
                    shellprintf(" error:func esync_get_vehicle_status NULL!\r\n");
                    return SHELL_READ_MSG_FAILED;
                }else{
                    RDS_VSTATUS_T signal = {4,{0}};
                    rds_func.esync_get_vehicle_status(&signal);
                    shellprintf("signal[%d],value:%d\r\n",signal.type,signal.u.epblock);
                }
            }
            else if (argv[1][0] == '5')
            {
                if (rds_func.esync_get_vehicle_status == NULL){
                    shellprintf(" error:func esync_get_vehicle_status NULL!\r\n");
                    return SHELL_READ_MSG_FAILED;
                }else{
                    RDS_VSTATUS_T signal = {5,{0}};
                    rds_func.esync_get_vehicle_status(&signal);
                    shellprintf("signal[%d],value:%d\r\n",signal.type,signal.u.soc);
                }
            }
            else if (argv[1][0] == '6')
            {
                if (rds_func.esync_get_vehicle_status == NULL){
                    shellprintf(" error:func esync_get_vehicle_status NULL!\r\n");
                    return SHELL_READ_MSG_FAILED;
                }else{
                    RDS_VSTATUS_T signal = {6,{0}};
                    rds_func.esync_get_vehicle_status(&signal);
                    shellprintf("signal[%d],value:%d\r\n",signal.type,signal.u.soc_voltage);
                }
            }
            else if (argv[1][0] == '7')
            {
                if (rds_func.esync_get_vehicle_status == NULL){
                    shellprintf(" error:func esync_get_vehicle_status NULL!\r\n");
                    return SHELL_READ_MSG_FAILED;
                }else{
                    RDS_VSTATUS_T signal = {7,{0}};
                    rds_func.esync_get_vehicle_status(&signal);
                    shellprintf("signal[%d],value:%d\r\n",signal.type,signal.u.charge_state);
                }
            }
        }
    }

    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(rdstest, "rdstest", "Usage:rdstest <num>\n");


static int shcmd_rdsauthtest(unsigned argc, const char** argv)
{
    if (0 == argc)
    {
        shellprintf(" error:rdsauthtest error!\r\n");
        shellprintf(" usage: rdsauthtest [0/1/2/3]\r\n");
        return SHELL_INVALID_PARAMETER;
    }else if(1 == argc){
        if (rds_func.esync_recv_rds_auth_result == NULL){
            shellprintf(" error:func esync_recv_rds_auth_result NULL!\r\n");
            return SHELL_READ_MSG_FAILED;
        }else{
            int result = rds_func.esync_recv_rds_auth_result();
            shellprintf("signal[%s],value:%d\r\n","ivi auth result",result);
        }
    }else if(2 == argc){
        if (argv[0][0] == '0'){
            if (rds_func.esync_send_rds_auth_req == NULL){
                shellprintf(" error:func esync_send_rds_auth_req NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                int result = rds_func.esync_send_rds_auth_req();
                shellprintf("esync_send_rds_auth_req,result:%s\r\n",(result == RDS_OK) ?"OK":"FAIL" );
            }
        }else if (argv[0][0] == '1'){
            if (rds_func.esync_send_rds_result == NULL){
                shellprintf(" error:func esync_send_rds_result NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                unsigned int temp = 0;
                if (sscanf(argv[1], "%u", &temp) != 1 || temp > 255) {
                    shellprintf(" error: \"%s\" is a invalid value (0-7)\r\n", argv[1]);
                    return -1;
                }
                uint8_t value = (uint8_t)temp;
                int result = rds_func.esync_send_rds_result(value);
                shellprintf("esync_send_rds_result,value:%u,result:%s\r\n",value,(result == RDS_OK) ?"OK":"FAIL" );
            }
        }else if (argv[0][0] == '2'){
            if (rds_func.esync_send_rds_information == NULL){
                shellprintf(" error:func esync_send_rds_information NULL!\r\n");
                return SHELL_READ_MSG_FAILED;
            }else{
                unsigned int temp = 0;
                if (sscanf(argv[1], "%u", &temp) != 1 || temp > 255) {
                    shellprintf(" error: \"%s\" is a invalid value (0-0xF)\r\n", argv[1]);
                    return -1;
                }
                uint8_t value = (uint8_t)temp;
                int result = rds_func.esync_send_rds_information(value);
                shellprintf("esync_send_rds_information,value:%u,result:%s\r\n",value,(result == RDS_OK) ?"OK":"FAIL" );
            }
        } else {
            shellprintf("unknown cmd\r\n");
        }
    }
    shellprintf("cmd execute completed\r\n");
    return 0;
}
DECLARE_SHCMD(rdsauthtest, "rdsauthtest", "Usage:rdsauthtest <num>\n");