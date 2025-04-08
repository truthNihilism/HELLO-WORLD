// #include <stdio.h>
// #include <stdlib.h>
// #include <string.h>
// #include <inttypes.h>
// #include "autoconf.h"
// #include "error.h"
// #include "log.h"
// #include "protocol.h"
// #include "shell.h"
// #include "param.h"
// #include "systime.h"
// #include "rtc.h"
// //#include "ql_api_nw.h"
// #include "gnss.h"
// #include "nmea.h"
// #include "list.h"
// #include "dbc.h"
// #include "can.h"
// #include "init.h"
// #include "gb32960.h"
// #include "MainParam.pb.h"

// #include "gl20_pb_codec.h"
// #include "gl20_prot.h"

// static uint8_t gbpb_enable = 0;

// static int gbpb_pack_head(int type, int dir, uint8_t *buf)
// {
//     int len = 0;

//     buf[len++] = '#';
//     buf[len++] = '#';
//     buf[len++] = type;
//     buf[len++] = dir;
//     /* vin number */
//     gl20_prot_t *prot = gl20_get_prot_ptr();
//     memcpy(buf + len, prot->vin, 17);
//     len += 17;
//     /* encryption mode : */
//     /* 0x01 : NONE */
//     /* 0x02 : RSA */
//     /* 0x03 : AES128 */
//     buf[len++] = 0x01;

//     return len;
// }

// static int gbpb_checksum(uint8_t *data, int len)
// {
//     uint8_t cs = 0;

//     while (len--)
//     {
//         cs ^= *data++;
//     }

//     return cs;
// }

// static int gbpb_pack_report(uint8_t *buf,uint16_t *buf_len, gb_pack_t *rpt)
// {
//     int len;

//     len = gbpb_pack_head(rpt->type, 0xfe, buf);
//     if(*buf_len < (len +3))
//     {
//         ERROR("gl20 gb32960 data len too long!len:%u",len);
//         return -1;
//     }
//     /* data length */
//     buf[len++] = rpt->len >> 8;
//     buf[len++] = rpt->len;
//     /* report data */
//     memcpy(buf + len, rpt->data, rpt->len);
//     len += rpt->len;
//     /* check sum */
//     buf[len] = gbpb_checksum(buf + 2, len - 2);
    
//     *buf_len = len + 1;
//     return 0;
// }



// int gbpb_data_set_pack(MainParam *msg_MainParam, uint8_t *buf_veh, int buf_vehlen,uint8_t *buf, uint16_t *bufsz)
// {
//     unsigned time, msec;
    
//     rtc_gettime(&time, &msec);
//     memset(msg_MainParam, 0, sizeof(MainParam));
    
//     sprintf(sequenceId,"%d000000\n",time);
    
//     gl20_pb_set_mainparam_basic(GB32960T, sequenceId, msg_MainParam);
//     gl20_pb_set_mainparam_oem(msg_MainParam);

//     /*Main打包*/
//     buf_veh[0] = buf_vehlen >> 8;
//     buf_veh[1] = buf_vehlen & 0xff;
//     INFOR("buf_vehlen:%u",buf_vehlen);

//     if(gl20_pb_encode(buf_veh, buf, bufsz,msg_MainParam)){
//         ERROR("main encode error");
//         return -1;
//     }

//     return 0;
// }


// int gl20_do_gb_report(gl20_t *gl20)
// {
//     gb_pack_t *rpt;
//     uint16_t plsz = 0;

//     if (gl20->state.wait)
//     {
//         return -1;
//     }
    
//     if ((rpt = gb_data_get_pack()) != NULL)
//     {
//         int res;
//         char pubtopic[200];
//         //unsigned time, msec;
//         uint16_t len;
//         //rtc_gettime(&time, &msec);
//         len = (sizeof(gl20->msg.buf_veh)) - 2;
        
//         if(gbpb_pack_report(&gl20->msg.buf_veh[2],&len, rpt))
//         {
//             ERROR("gl20 get gb32960 pack error");
//             return -1;
//         }

//         plsz = sizeof(gl20->msg.buf_main);
//         if (gbpb_data_set_pack(&gl20->msg.msg_MainParam, gl20->msg.buf_veh, len, gl20->msg.buf_main, &plsz))
//         {
//             ERROR("gl20 get gb32960 data error");
//             return -1;
//         }
// 	    DDUMP("GL20", gl20->msg.buf_main, plsz);
//         gl20->state.seq = gl20_get_packid();

//         /*mqtt发布*/
        
//         strcpy(pubtopic, "mqtt/server/topic/new_ev");
//         res = gl20_Mqtt_Publish( pubtopic,gl20->msg.buf_main, plsz, 1,gl20->state.seq);
        
//         if(res){
//             ERROR("Mqtt_Publish schedule_status error,res(%d)",res);
//             gb_data_put_back(rpt);
//             return -1;
//         }
//         else{
//             DEBUG("socket send sucess");
//             gb_data_put_send(rpt);
// 			gl20->state.wait = VehicleParam_ServiceId_GB;
//             gl20->state.waittime = time_ms64();
//         }
//     }

//     return 0;
    
// }
// int gl20_gb_init(void)
// {
//     int ret = 0;

//     if (param_get("%" SCNu8 "=gl:tsp20/gbpb_enable new=0", &gbpb_enable))
//     {
//         INIT_WARN("Fail to get gbpb_enable flag from configfile");
//         gbpb_enable = 0;
//         ret = 0;
//     }
    
//     return ret;
// }


// void gl20_gb_timeout_pack(void)
// {
//     gb_data_timeout_pack();
// }
// void gl20_gb_ack_pack(void)
// {
//     gb_data_ack_pack(NULL);
// }


