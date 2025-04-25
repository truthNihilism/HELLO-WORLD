#ifndef __GL20_PB_CODEC_H__
#define __GL20_PB_CODEC_H__

#include "gl20_prot.h"


int gl20_pb_set_mainparam_basic(uint8_t transmitData_type, char *sequenceId, MainParam *msg_MainParam);
int gl20_pb_set_mainparam_oem(MainParam *msg_MainParam );
int gl20_pb_encode( uint8_t *transm_data, uint8_t *main_buf, uint16_t* mainbuf_len,MainParam *msg_MainParam);
int gl20_pb_encode_vehicleparam( uint8_t *buf_veh, uint16_t buf_len,VehicleParam *msg_VehicleParam);
int gl20_pb_decode(gl20_msg_t *gl20_msg,const char* buf, uint16_t buf_len);
extern int gl20_pb_release(MainParam *msg_MainParam,VehicleParam *msg_VehicleParam);
int gl20_string_op_set(char **des, const char *buf, int len);
int gl20_VehicleParam_CommandParam_set(VehicleParam_CommandParam *des, uint8_t serviceid, uint8_t commandtype, uint8_t response);
int gl20_VehicleParam_CommandParam_fail_set(VehicleParam_CommandParam *des, uint8_t serviceid, uint8_t commandtype, uint8_t response,uint32_t errorCode,char *errorMsg);
int gl20_release_oem_ptr(MainParam *msg_MainParam );

#endif
