//
// Created by 包伟良 on 2022/2/22.
//

#include "log.h"
#include "pb_encode.h"
#include "pb_decode.h"
#include "main.pb.h"
#include "Login.pb.h"
#include "HeartBeat.pb.h"
#include "DiagOdx.pb.h"
#include "gl20_prot.h"
#include "shell.h"
#include "uds.h"
#include "error.h"
#include "rtc.h"
#include "diag_comm.h"
#include <string.h>
#include "pthread.h"

#if 1
static pthread_mutex_t pb_rmt_diag_odx_mtx  = PTHREAD_MUTEX_INITIALIZER;
#define PB_RMT_DIAG_ODX_LOCK() pthread_mutex_lock(&pb_rmt_diag_odx_mtx)
#define PB_RMT_DIAG_ODX_UNLOCK() pthread_mutex_unlock(&pb_rmt_diag_odx_mtx)
#endif


static char sequenceId_remdiag[64];

/* main proto 基本变量赋值 */
int  main_set_basic(uint8_t TransmitData_type, MainPb* mainPb)
{
    unsigned time_s, time_ms;
    int64_t timestamp;
    gl20_prot_t *prot = gl20_get_prot_ptr();

    memset(mainPb, 0, sizeof(MainPb));
    mainPb->sequenceId = sequenceId_remdiag;
    mainPb->vin = prot->vin;
    mainPb->protocolVersion = Tsp20ProtocolVersion;

    rtc_gettime(&time_s, &time_ms);
    timestamp = rtc_time2sec(time_s) + UnixSec_20000101;
    mainPb->timestamp = 1000 * timestamp + (time_ms % 1000);
    mainPb->protocolVersion = Tsp20ProtocolVersion;

    mainPb->transmitData.type = TransmitData_type;
    return 0;
}

int main_encode(uint8_t *main_buf, uint16_t* mainbuf_len,MainPb *mainPb)
{
    /* Create a stream that will write to our buffer. */
    pb_ostream_t stream = pb_ostream_from_buffer(main_buf, *mainbuf_len);
    /* Now we are ready to encode the message! */
    bool status = pb_encode(&stream, MainPb_fields, mainPb);
    *mainbuf_len = stream.bytes_written;
    /* Then just check for any errors.. */
    if (!status)
    {
        DEBUG("Encoding failed: %s\n", PB_GET_ERROR(&stream));
        return -1;
    }
    return 0;
}

int diagOdx_pb_encode(uint8_t *buf, uint16_t* buf_len,DiagOdx *diagodx_Pb)
{
    /* Create a stream that will write to our buffer. */
    pb_ostream_t stream = pb_ostream_from_buffer(buf, *buf_len);
    /* Now we are ready to encode the message! */
    bool status = pb_encode(&stream, DiagOdx_fields, diagodx_Pb);
    *buf_len = stream.bytes_written;
    /* Then just check for any errors.. */
    if (!status)
    {
        DEBUG("Encoding failed: %s\n", PB_GET_ERROR(&stream));
        return -1;
    }
    return 0;
}

/*main pb 数据打包*/
int main_pb_encode(uint8_t* main_buf, uint16_t* main_buf_len, uint8_t TransmitData_type, uint8_t result, char * msg_error, pb_bytes_array_t* transmitData)
{
    gl20_t * gl20 = gl20_get_gl20();
    MainPb* mainPb = &gl20->remdiag_msg.msg_MainPb;

    main_set_basic(TransmitData_type, mainPb);
    if(result){
        mainPb->has_response = 1;
        mainPb->response.result = result;
        if(msg_error){
            mainPb->response.errorMsg = msg_error;
        }
    }

    if(transmitData){
        mainPb->transmitData.type = TransmitData_type;
        mainPb->transmitData.data = transmitData;
    }

    if(main_encode(main_buf, main_buf_len, mainPb)){
        ERROR("main encode error");
        return -1;
    }
    return 0;
}

/* 远程诊断数据打包 */
int remdiag_pb_encode(uint8_t* buf, uint16_t* buf_len)
{
    int ret = 0;
    gl20_t * gl20 = gl20_get_gl20();
    DiagOdx* diagOdxPb = gl20->remdiag_msg.msg_DiagOdx_proc;
    uint16_t buf_diagodx_len = sizeof(gl20->msg.buf_veh);
    pb_bytes_array_t *transmitData = NULL;
//    uint16 diag_data_count_old = diagOdxPb->diag_data_count;
//
//    diagOdxPb->diag_data_count = diag_data_count;
    if(!diagOdxPb){ return -1;}

    if(diagOdx_pb_encode(gl20->msg.buf_veh, &buf_diagodx_len, diagOdxPb)){
        ERROR("diagOdx encode error");
        ret = -1;
        goto exit;
    }
    /*transmitData长度赋值*/
    gl20->msg.buf_veh_len = buf_diagodx_len;
    /* transmitData赋值 */
    transmitData = (pb_bytes_array_t *)&gl20->msg.buf_veh_len;
    if(main_pb_encode(buf, buf_len, MainPb_TransDataType_DiagOdx, MainPb_Result_SUCCESS, NULL, transmitData)){
        ret = -1;
    }
    exit:
    return ret;
}

/* 发送rerult */
int MetDiag_Send_Result(uint8_t TransmitData_type, MainPb_Result result, char * msg_error)
{
    int ret;
    gl20_t * gl20 = gl20_get_gl20();
    uint16_t buf_main_len = sizeof(gl20->msg.buf_main);

    if(main_pb_encode(gl20->msg.buf_main, &buf_main_len, TransmitData_type, result, msg_error, NULL)){
        return -1;
    }

    if(TransmitData_type == MainPb_TransDataType_DiagOdx){
        ret = gl20_Mqtt_Publish(RemDiag_Tbox, gl20->msg.buf_main, buf_main_len,
                          0, gl20->state.seq);

        DDUMP("ODX_RES>>>>>>>>>>>>>up>>>>>>>>>>>>>>>", gl20->msg.buf_main, buf_main_len);
        DEBUG(">>>>>>>>>>>>>end>>>>>>>>>>>>>>>>");       

        if (ret) {
            DEBUG("mqtt send error: %d", ret);
            return -1;
        }
    }
    task_sleep(100);
    return 0;
}


/*****************************************************************
* Function: remdiag_pb_decode
*
* Description:远程诊断 proto 解码
*
* Parameters:
*   remdiag_msg     [in]    远程诊断msg结构体
*   buf             [in]    解码原msg
*   buf_len         [in]    解码原msg长度
*
* Return:
* 	0           成功
*	-1          MainPb 解析失败
*	-2          DiagOdx 解析失败
*	-3          诊断忙碌中
*
*****************************************************************/
int remdiag_pb_decode(remdiag_msg_t *remdiag_msg, const char* buf, uint16_t buf_len)
{
    uint8_t status;
    MainPb* mainPb = &remdiag_msg->msg_MainPb_rec;
    gl20_t * gl20 = gl20_get_gl20();

    /* Create a stream that reads from the buffer. */
    pb_istream_t stream = pb_istream_from_buffer((const pb_byte_t *)buf, buf_len);

    /* Now we are ready to decode the message. */
    DEBUG("pb_release MainPb_fields\n");
    pb_release(MainPb_fields, mainPb);
    status = pb_decode(&stream, MainPb_fields, mainPb);

    /* Then just check for any errors.. */
    if (!status){
        ERROR("remote diagnostic MainPb decode failed: %s\n", PB_GET_ERROR(&stream));
        return -1;
    }

    /* Create a stream that reads from the buffer. */
    stream = pb_istream_from_buffer((const pb_byte_t *)mainPb->transmitData.data->bytes, mainPb->transmitData.data->size);

    memset(sequenceId_remdiag, 0, sizeof(sequenceId_remdiag));
    memcpy(sequenceId_remdiag, mainPb->sequenceId, strlen(mainPb->sequenceId));

    /* Now we are ready to decode the message. */
    switch (mainPb->transmitData.type) {
        case MainPb_TransDataType_Login:
            break;
        case MainPb_TransDataType_HeartBeat:
            break;
        case MainPb_TransDataType_DiagOdx:
            /*回复ACK*/
            gl20->state.rmtdiag_send_ack_flag = 1;
//            MetDiag_Send_Result(MainPb_TransDataType_DiagOdx, MainPb_Result_ACK, NULL);
            PB_RMT_DIAG_ODX_LOCK();
            //诊断忙碌中
            if(remdiag_msg->msg_DiagOdx_rec){
                gl20->state.rmtdiag_send_busy_flag = 1;
//                MetDiag_Send_Result(MainPb_TransDataType_DiagOdx, MainPb_Result_BUSY, NULL);
                PB_RMT_DIAG_ODX_UNLOCK();
                return -3;
            }
            PB_RMT_DIAG_ODX_UNLOCK();

            DiagOdx* diagOdxPb = malloc(sizeof(DiagOdx));
            if(!diagOdxPb) {
                DEBUG("malloc DiagOdx fail \n");
                return -2;
            }

            DEBUG("pb_release DiagOdx_fields\n");
            status = pb_decode(&stream, DiagOdx_fields, diagOdxPb);

            /* Then just check for any errors.. */
            if (!status){
                ERROR("DiagOdx decode failed: %s\n", PB_GET_ERROR(&stream));
                return -2;
            }

            PB_RMT_DIAG_ODX_LOCK();
            remdiag_msg->msg_DiagOdx_rec = diagOdxPb;
            PB_RMT_DIAG_ODX_UNLOCK();

            break;
    }
    return 0;
}

#if 0
int remdiag_pb_release(MainPb *mainPb,DiagOdx *diagOdxPb)
{
    if(mainPb){
        pb_release(MainPb_fields, mainPb);
        mainPb = NULL;
    }

    if(diagOdxPb){
        pb_release(DiagOdx_fields, diagOdxPb);
        diagOdxPb = NULL;
    }
    return 1;
}
#endif

// DECLARE_SHCMD(udtest1, "", "");
// static int shcmd_udtest1(unsigned argc, const char **argv)
// {
//     int i;
//     char singleNumberString[3] = {'\0', '\0', '\0'};
//     unsigned int singleNumber = 0;
//     int errn, retv, netn, len;
//     const char * arg_data = argv[2];
//     unsigned char data[0xff] = {0x10, 0x01, 0x09};
//     udspdu_t updu = {.name = "VBE", .data = data, .size = 2};

//     if (!argc) sh_print("Missing <netn>\n");
//     netn = strtoul(argv[0], 0, 10);
//     len = strtoul(argv[1], 0, 10);
//     len = len <= 0xff? len:0xff;
//     for(i = 0; i <= len; i++){
//         singleNumberString[0] = arg_data[2*i];
//         singleNumberString[1] = arg_data[2*i + 1];
//         sscanf(singleNumberString, "%x", &singleNumber);
//         data[i] = singleNumber & 0xff;
//     }
//     updu.data = data;
//     updu.size = len;
//     DEBUG("DATA LEN:%d, argc:%d\n", updu.size, argc);

//     retv = uds_diag_request(netn, &updu);
//     //if (retv < 0) sh_print("Failed to send request: %d\n", retv);

//     sh_print("Get1 %d response\n", retv);
//     while (retv--) {
//         errn = uds_diag_readres(netn, &updu);
//         if (errn) break;
//         if (updu.data) {
//             sh_print("Read1 response from '%s', size=%u\n", updu.name, updu.size);
//             for (int i = 0; i < updu.size; i++) {
//                 sh_print("%02X%c", updu.data[i], (i & 31) == 31 ? '\n' : ' ');
//             }
//             sh_print("\n");
//         }
//         else sh_print("Read1 response from '%s', errn=%u\n", updu.name, updu.errn);
//     }

//     //if (errn != E_EOF) sh_leave(errn, "Failed to read response: %s\n", errstr(errn));
//     sh_leave(0);
// }

// DECLARE_SHCMD(udopen1, "", "");
// static int shcmd_udopen1(unsigned argc, const char **argv)
// {
//     int netn;

//     //if (!argc) sh_leave(E_INVAL, "Missing1 <name>\n");
//     if ((netn = uds_open_client(argv[0])) < 0){
//         sh_print("NetN=%d\n", netn);
//         //sh_leave(errnum, "Failed to open UDS client on '%s': %s\n", argv[0], ERRSTR);
//     }
//     sh_leave(0);
// }

// DECLARE_SHCMD(udshut1, "", "");
// static int shcmd_udshut1(unsigned argc, const char **argv)
// {
//     unsigned netn, errn;

//     //if (!argc) sh_leave(E_INVAL, "Missing <netn>\n");
//     netn = strtoul(argv[0], 0, 10);
//     errn = uds_shut_client(netn);
//     //sh_leave(errn, "Failed to shut UDS client '%s': %s", argv[0], ERRSTR);
// }

