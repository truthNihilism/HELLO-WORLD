//
// Created by 包伟良 on 2022/2/22.
//

#ifndef CODE_REMDIAG_PB_DECODE_H
#define CODE_REMDIAG_PB_DECODE_H

#include "gl20_prot.h"
#include "gl20_data.h"
#include "main.pb.h"
#include "DiagOdx.pb.h"

extern int remdiag_result_send(gl20_t* gl20);
extern int remdiag_pb_encode(uint8_t* buf, uint16_t* buf_len);
extern int MetDiag_Send_Result(uint8_t TransmitData_type, MainPb_Result result, char * msg_error);
extern int remdiag_pb_decode(remdiag_msg_t *remdiag_msg, const char* buf, uint16_t buf_len);
extern int remdiag_pb_release(MainPb *mainPb,DiagOdx *diagOdxPb);
#endif //CODE_REMDIAG_PB_DECODE_H
