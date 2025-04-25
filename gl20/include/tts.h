#ifndef __TTS_H__
#define __TTS_H__

#include "log.h"
#include "dbc.h"
#include "gl20_data.h"
#include "VehicleParam.pb.h"
#include "gl20_pb_codec.h"
#include "rtc.h"

enum TTS_STEP {
    TTS_Step_Idle,
    TTS_Step_RspAck,
    TTS_Step_WaitMMIRsp,
    TTS_Step_WaitRes,
    TTS_Step_Succ,
    TTS_Step_Err,
};

enum MMI_TTSResp {
    MMI_TTS_RESP_SUCC,
    MMI_TTS_RESP_FAIL,
    MMI_TTS_RESP_RECV,
    MMI_TTS_RESP_INVAILD,
};

typedef struct TTS_t{
    MainParam recvMain;
    VehicleParam recvVehi;
    unsigned long long timeout;
    int snd_trys;
    enum TTS_STEP step;
    enum MMI_TTSResp mmi_t2s_rsp;
    unsigned msgid;
    FunConfig_VehType_enum vehi_type;
} TTS_t;

TTS_t *get_tts_status();
void text2speech_mfree(void);
int text2speech_response_res(const MainParam *recvMain, int res);
int text2speech_ack_set_pack(MainParam *p_msg_MainParam, gl20_t *gl20);
int text2speech_response_ack(const MainParam *recvMain);
int text2speech_do(const VehicleParam *recvVeh);
void text2speech_prev(const MainParam *recvMain, VehicleParam *recvVehi);
void text2speech_process();
#endif