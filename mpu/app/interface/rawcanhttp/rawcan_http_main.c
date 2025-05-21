#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <linux/sockios.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <stdint.h>
#include "com_app_def.h"
#include "tcom_api.h"
#include "init.h"
#include "pm_api.h"
#include "dev_api.h"
#include "cfg_api.h"
#include "sock_api.h"
#include "nm_api.h"
#include "can_api.h"
#include "timer.h"
#include "../support/protocol_038.h"
#include "rawcan_http_api.h"
#include "log.h"

__attribute__((unused))static Response_With_Cfgtbl_Json_Structure Config_Table;                     /* config table structure */
__attribute__((unused))static Raw_Can_Package_Structure Send_Package;                               /* current send package */
static int rawcan_http_sleep;                                                /* rawcan http pthread sleep variable */
__attribute__((unused))static uint8_t Config_Table_Inited = 0;                                              /* config table init flag */
static uint8_t Raw_Can_Acquire_Start_Flag;                                   /* CAN message acquisition start flag */

__attribute__((unused))static uint32_t Send_Counter = 0;

extern int cfg_set_by_id(CFG_PARA_ITEM_ID id, void *data, unsigned int len, unsigned char silent);

/* Local test start */
// static timer_t rawcan_http_timer;
// static char *packbuf = NULL;
// static uint64_t test_seqno;

// static void shell_test_start_upload(char argc, char **argv)
// {
//     tm_start(rawcan_http_timer, 1000, TIMER_TIMEOUT_REL_PERIOD);
// }

// static void shell_test_stop_upload(char argc, char **argv)
// {
//     tm_stop(rawcan_http_timer);
// }
/* Local test end */

// typedef enum
// {
//     CAN_MSG_TIMEOUT = MPU_MID_RAWCAN_HTTP,
//     CAN_MSG_TAGEMU,
//     CAN_MSG_SETDBC,
//     CAN_MSG_SET_BAUD,
//     CAN_MSG_SET_DEFAULT_BAUD,
//     CAN_MSG_STAT,
//     CAN_MSG_SYNC_BAUD,
//     CAN_MSG_SYNC_DEFAULT_BAUD,
//     CAN_MSG_STOP,
//     CAN_MSG_RUN,
// } CAN_MSG_TYPE;


/******************************************************************************
 function:     Save_Seqnos
 description:  save related sequence numbers to config parameters
 input:        none
 output:       none
 return:       sleep_enable_status   1-agreed    0-denied
 ******************************************************************************/
static void Save_Seqnos(void)
{
    uint64_t seqno;

    seqno = Get_Emmc_Seq_Min();
    cfg_set_by_id(CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MIN_NO, (void *)(&seqno), 8, 0);
    seqno = Get_Emmc_Seq_Max();
    cfg_set_by_id(CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MAX_NO, (void *)(&seqno), 8, 0);
    seqno = Get_Cur_Send_Seq_No();
    cfg_set_by_id(CFG_ITEM_RAWCAN_HTTP_SENDSEQ_NO, (void *)(&seqno), 8, 0);
    seqno = Get_Cur_Pack_Seq_No();
    cfg_set_by_id(CFG_ITEM_RAWCAN_HTTP_PACKSEQ_NO, (void *)(&seqno), 8, 0);

}

/*---------------------Sample on/off related functions definition---------------------*/
/******************************************************************
 function:     startCanCap
 description:  start can sample
 input:        none
 output:       none
 return:       none
 *******************************************************************/
void startCanCap(void)
{
    log_o(LOG_RAWCANHTTP, "Start sample can data!");
    Raw_Can_Acquire_Start_Flag = 1;
}

/******************************************************************
 function:     startCanCap
 description:  stop can sample
 input:        none
 output:       none
 return:       none
 *******************************************************************/
void stopCanCap(void)
{
    log_o(LOG_RAWCANHTTP, "Stop sample can data!");
    Raw_Can_Acquire_Start_Flag = 0;
    Save_Seqnos();
}

/******************************************************************
 function:     Get_Can_Acquire_Start
 description:  set can acquire start/stop
 input:        start_flag     start status
 output:       none
 return:       nonnegative    acquire flag
               others         failed
 *******************************************************************/
uint8_t Get_Can_Acquire_Start(void)
{
    return Raw_Can_Acquire_Start_Flag;
}

/******************************************************************************
 function:     rawcan_http_shell_printseqinfo
 description:  print current sequence numbers
 input:        none
 output:       none
 return:       none
 ******************************************************************************/
__attribute__((unused))static void rawcan_http_shell_printseqinfo(int argc, char **argv)
{
    uint64_t seqno;

    seqno = Get_Cur_Pack_Seq_No();
    shell_cmd_print("Current pack sequence number        :%lld\n", seqno);
    seqno = Get_Cur_Send_Seq_No();
    shell_cmd_print("Current send sequence number        :%lld\n", seqno);
    seqno = Get_Emmc_Seq_Min();
    shell_cmd_print("Current emmc minimum sequence number:%lld\n", seqno);
    seqno = Get_Emmc_Seq_Max();
    shell_cmd_print("Current emmc maximum sequence number:%lld\n", seqno);

}

/******************************************************************************
 function:     rawcan_http_shell_printseqinfo
 description:  print current sequence numbers in rambuffer1 and rambuffer2
 input:        none
 output:       none
 return:       none
 ******************************************************************************/
__attribute__((unused))static void rawcan_http_shell_printpackinram(int argc, char **argv)
{
    uint64_t seqno;

    seqno = find_min_seqno_in_pack_ram();
    shell_cmd_print("Current pack sequence ram buffer minimum number:%lld\n", seqno);
    seqno = find_max_seqno_in_pack_ram();
    shell_cmd_print("Current pack sequence ram buffer maximum number:%lld\n", seqno);
    seqno = find_min_seqno_in_emmc_ram();
    shell_cmd_print("Current emmc sequence ram buffer minimum number:%lld\n", seqno);
    seqno = find_max_seqno_in_emmc_ram();
    shell_cmd_print("Current emmc sequence ram buffer maximum number:%lld\n", seqno);

}

/******************************************************************************
 function:     rawcan_http_shell_setseq0
 description:  set all sequence numbers to 0
 input:        none
 output:       none
 return:       none
 ******************************************************************************/
__attribute__((unused))static void rawcan_http_shell_setseq0(int argc, char **argv)
{
    Set_Emmc_Seq_Min(0);
    Set_Emmc_Seq_Max(0);
    Set_Cur_Send_Seq_No(0);
    Set_Cur_Pack_Seq_No(0);
    Delete_All_Http_File();
    Save_Seqnos();
}

/******************************************************************************
 function:     Rawcan_Http_Sleep_Handler
 description:  rawcan_http pthread sleep handler
 input:        none
 output:       none
 return:       sleep_enable_status   1-agreed    0-denied
 ******************************************************************************/
__attribute__((unused))static int Rawcan_Http_Sleep_Handler(PM_EVT_ID id)
{
    return rawcan_http_sleep;
}

/******************************************************************************
 function:     pushVerTable
 description:  interface for http client to get config table from http server
 input:        databuf        config table json file buffer
 output:       none
 return:       0              success
               others         failed
 ******************************************************************************/
int pushVerTable(const char *databuf, VER_TBL_VARIATION vary)
{
#if ENABLE_RAWCAN
    int ret;
    uint8_t acquire_stat;

    // log_o(LOG_RAWCANHTTP, "get config table:%s", databuf);

    if(vary == VARY_TBL_INVALID)
    {
        log_e(LOG_RAWCANHTTP, "config table is invalid!");
        return -1;
    }

    /* Parse config table */
    ret = parse_response_with_cfgtbl_json(databuf, &Config_Table);
    if(ret != 0)
    {
        log_e(LOG_RAWCANHTTP, "response json error!");
        return -1;
    }

    /* get current acquire state */
    acquire_stat = Get_Can_Acquire_Start();
    /* shutdown current acquire */
    stopCanCap();
    /* update canid group list */
    Update_Canid_Group_List(&(Config_Table.cfgtbl));
    /* update pack information */
    Pack_Info_Update(&(Config_Table.cfgtbl));

   if((vary == VARY_NEWLY_OBTAINED) || (vary == VARY_DIFF_SINCELAST))
   {
        /* delete all hisdata in ram and emmc */
        Pack_Packages_Ram_Deinit();
        Emmc_Packages_Ram_Deinit();
        Delete_All_Http_File();
        Set_Cur_Pack_Seq_No(0);
        Set_Cur_Send_Seq_No(0);
        Set_Emmc_Seq_Min(0);
        Set_Emmc_Seq_Max(0);
        Save_Seqnos();
   }

    /* Recover last acquire state */
    if(acquire_stat == 1)
        startCanCap();

    Config_Table_Inited = 1;
#endif

    return 0;
}

/******************************************************************************
 function:     delOneShot
 description:  interface for http client to give response
 input:        delSeqNo       package sequence number to be deleted
 output:       none
 return:       0              success
               others         failed
 ******************************************************************************/
int delOneShot(uint64_t delSeqNo)
{
    if(delSeqNo != Get_Cur_Send_Seq_No())
    {
        log_e(LOG_RAWCANHTTP, "delete sequence number is unmatched with current send number");
        return -1;
    }

    Set_Cur_Send_Seq_No(delSeqNo + 1);

    log_o(LOG_RAWCANHTTP, "current delete seq:%lld", delSeqNo);

    return 0;
}

/******************************************************************************
 function:     getOneShot
 description:  interface for http client to get package to be sent
 input:        none
 output:       packSeqNo      package sequence number to be sent
               databuffer     pointer to package buffer
 return:       0              success
               others         failed
 ******************************************************************************/
// int getOneShot(char **databuffer, uint64_t *packSeqNo)
// {
//     uint64_t  send_seq_no, pack_seq_no;

//     send_seq_no = Get_Cur_Send_Seq_No();
//     pack_seq_no = Get_Cur_Pack_Seq_No();

//     log_o(LOG_RAWCANHTTP, "current pack seq:%lld, current send seq:%lld", pack_seq_no, send_seq_no);

//     if(pack_seq_no - send_seq_no < 0)
//     {
//         Set_Cur_Send_Seq_No(pack_seq_no);
//         log_e(LOG_RAWCANHTTP, "Current status is wrong!");
//         return -1;
//     }
//     else if(pack_seq_no - send_seq_no == 0)
//         return -1;
//     else if(pack_seq_no - send_seq_no < 10)
//     {
//         *databuffer = Get_One_Package_From_Ram(send_seq_no, 0);
//         if(*databuffer == NULL)
//         {
//             log_e(LOG_RAWCANHTTP, "Can not find data in ram1!");

//             /* For scenes: (pack_seq_no - send_seq_no < 10) but system is just started, 
//                             all packages are in emmc and readed to rambuffer2 */
//             *databuffer = Get_One_Package_From_Ram(send_seq_no, 1);
//             if(*databuffer == NULL)
//             {
//                 log_e(LOG_RAWCANHTTP, "Can not find data in ram2!");
//                 return -1;
//             }
//         }
//     }
//     else
//     {
//         *databuffer = Get_One_Package_From_Ram(send_seq_no, 1);
//         if(*databuffer == NULL)
//         {
//             log_e(LOG_RAWCANHTTP, "Data in ram2 error!");
//             return 0;
//         }
//     }

//     *packSeqNo = send_seq_no;

//     Send_Counter++;

//     return 1;
// }
int getOneShot(char **databuffer, uint64_t *packSeqNo)
{
#if ENABLE_RAWCAN
    static uint64_t lastPackNo;
    uint64_t  send_seq_no, pack_seq_no;

    send_seq_no = Get_Cur_Send_Seq_No();
    pack_seq_no = Get_Cur_Pack_Seq_No();

    if(lastPackNo != pack_seq_no){
        log_o(LOG_RAWCANHTTP, "cur pack seq:%lld, cur send seq:%lld", pack_seq_no, send_seq_no);
        lastPackNo = pack_seq_no;
    }

    if(pack_seq_no - send_seq_no < 0)
    {
        Set_Cur_Send_Seq_No(pack_seq_no);
        log_e(LOG_RAWCANHTTP, "Current status is wrong!");
        return -1;
    }
    else if(pack_seq_no - send_seq_no == 0)
        return -1;
    else if(pack_seq_no - send_seq_no < 10)
    {
        if(Get_One_Package_From_Ram(send_seq_no, &Send_Package, 0) == -1)
        {
            log_e(LOG_RAWCANHTTP, "Can not find data in ram1!");

            /* For scenes: (pack_seq_no - send_seq_no < 10) but system is just started, 
                            all packages are in emmc and readed to rambuffer2 */
            if(Get_One_Package_From_Ram(send_seq_no, &Send_Package, 1) == -1)
            {
                log_e(LOG_RAWCANHTTP, "Can not find data in ram2!");
                return -1;
            }
        }
    }
    else
    {
        if(Get_One_Package_From_Ram(send_seq_no, &Send_Package, 1) == -1)
        {
            log_e(LOG_RAWCANHTTP, "Data in ram2 error!");
            rawcan_http_shell_setseq0(0, 0);
            return 0;
        }
    }

    *packSeqNo = send_seq_no;
    *databuffer = Send_Package.json_package;

    Send_Counter++;

    return 1;
#else
    return -1;
#endif
}

/******************************************************************************
 function:     getOneShot
 description:  interface for http client to get package to be sent
 input:        none
 output:       packSeqNo      package sequence number to be sent
               databuffer     pointer to package buffer
 return:       0              success
               others         failed
 ******************************************************************************/
__attribute__((unused))static int Config_Table_Init(void)
{
    return 0;
}
extern int shell_show_count1(int argc,const char **argv);
extern int shell_set_count1(int argc,const char **argv);
extern int shell_show_count2(int argc,const char **argv);
extern int shell_set_count2(int argc,const char **argv);

int raw_can_data_cb_wrapper(uint32_t event, uint32_t arg1, uint32_t arg2)
{
    if(!rawcan_http_sleep)
    {
        Raw_Can_Data_cb(event, arg1, arg2);
    }

    return 0;
}

int rawcan_http_init(INIT_PHASE phase)
{
    int  ret = 0;
#if ENABLE_RAWCAN
    uint64_t seqno, seqno1;
    uint32_t len;

    ret |= Config_Table_Init();

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            Pack_Packages_Ram_Deinit();
            Emmc_Packages_Ram_Deinit();
            Pack_Info_Deninit();
            Mutex_Init_All();
            break;

        case INIT_PHASE_RESTORE:
            break;

        case INIT_PHASE_OUTSIDE:
            len = sizeof(uint64_t);
            ret |= cfg_get_para(CFG_ITEM_RAWCAN_HTTP_PACKSEQ_NO, (void *)(&seqno), &len);
            Set_Cur_Pack_Seq_No(seqno);
            len = sizeof(uint64_t);
            ret |= cfg_get_para(CFG_ITEM_RAWCAN_HTTP_SENDSEQ_NO, (void *)(&seqno1), &len);
            len = sizeof(uint64_t);
            ret |= cfg_get_para(CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MIN_NO, (void *)(&seqno), &len);
            Set_Emmc_Seq_Min(seqno);
            if(seqno1 < seqno)
                Set_Cur_Send_Seq_No(seqno);
            else
                Set_Cur_Send_Seq_No(seqno1);

            len = sizeof(uint64_t);
            ret |= cfg_get_para(CFG_ITEM_RAWCAN_HTTP_EMMCSEQ_MAX_NO, (void *)(&seqno), &len);
            Set_Emmc_Seq_Max(seqno);

            ret |= pm_reg_handler(MPU_MID_RAWCAN_HTTP, Rawcan_Http_Sleep_Handler);
            ret |= shell_cmd_register_ex("printseq", NULL, rawcan_http_shell_printseqinfo, "print current sequence numbers");
            ret |= shell_cmd_register_ex("printseqinram", NULL, rawcan_http_shell_printpackinram, "get current ram buffer information");
            ret |= shell_cmd_register_ex("setseq0", NULL, rawcan_http_shell_setseq0, "get current send counter");
            ret |= shell_cmd_register_ex("printgroup", NULL, rawcan_http_shell_printGrouplist, "print current CANID group record");
            ret |= shell_cmd_register_ex("printpackinfo", NULL, rawcan_http_shell_printpackinfo, "print current pack information");
            // ret |= shell_cmd_register_ex("teststart", NULL, shell_test_start_upload, "print current CANID group record");
            // ret |= shell_cmd_register_ex("teststop", NULL, shell_test_stop_upload, "print current CANID group record");
            // ret |= shell_cmd_register_ex("cansetdfbaud", NULL, can_shell_set_default_baud,
            //                              "set default can baudrate");
            // ret |= shell_cmd_register_ex("canseth", "sethcan", can_shell_sethcan, "set baudrate for can 1");
            // ret |= shell_cmd_register_ex("cansetm", "setmcan", can_shell_setmcan, "set baudrate for can 2");
            // ret |= shell_cmd_register_ex("cansetl", "setlcan", can_shell_setlcan, "set baudrate for can 3");
            // ret |= shell_cmd_register_ex("cansta", "rawcan", can_shell_canstat, "show can status");
            // ret |= shell_cmd_register_ex("cansend", NULL, can_shell_cansend, "send can data");
            // ret |= shell_cmd_register_ex("canstop", NULL, can_shell_canstop, "disable can receiving");
            // ret |= shell_cmd_register_ex("canrun", NULL, can_shell_canrun, "enable can receiving");
            ret |= can_register_callback(raw_can_data_cb_wrapper);
            ret |= shell_cmd_register_ex("showcount1", NULL, shell_show_count1, "recv can count1");
            ret |= shell_cmd_register_ex("resetcount1", NULL, shell_set_count1, "reset can count1");
            ret |= shell_cmd_register_ex("showcount2", NULL, shell_show_count2, "recv can count2");
            ret |= shell_cmd_register_ex("resetcount2", NULL, shell_set_count2, "reset can count2");
            
            break;

        default:
            break;
    }
#endif

    return ret;
}

static void *rawcan_http_main(void)
{
    int res, ret;
    int tcom_fd;
    __attribute__((unused)) uint64_t pack_seq_no, send_seq_no, emmc_seq_max, emmc_seq_min;
    TCOM_MSG_HEADER msgheader;
    fd_set set;

    prctl(PR_SET_NAME, "RAWCANHTTP");

    if ((tcom_fd = tcom_get_read_fd(MPU_MID_RAWCAN_HTTP)) < 0)
    {
        log_e(LOG_CAN, "get module pipe fail, thread exit");
        return NULL;
    }

    /* Test */
    // if (tm_create(TIMER_REL, MPU_MID_RAWCAN_HTTP, MPU_MID_RAWCAN_HTTP, &rawcan_http_timer))
    // {
    //     log_e(LOG_CAN, "create timer fail, thread exit");
    //     return NULL;
    // }

    // state.canfd = -1;

    log_o(LOG_RAWCANHTTP, "rawcan_http thread running.");

    while (1)
    {
        FD_ZERO(&set);
        FD_SET(tcom_fd, &set);

        res = select(tcom_fd + 1, &set, NULL, NULL, NULL);

        if (res > 0)
        {
            if (FD_ISSET(tcom_fd, &set))
            {
                ret = tcom_recv_msg(MPU_MID_RAWCAN_HTTP, &msgheader, NULL);
                if(ret != 0)
                {
                    log_e(LOG_RAWCANHTTP, "tcom_recv_msg failed,ret:0x%08x", ret);
                    continue;
                }

                /* Test */
                // if(msgheader.msgid == MPU_MID_RAWCAN_HTTP)
                // {
                //     log_o(LOG_RAWCANHTTP, "Test http upload data.");
                //     if(getOneShot(&packbuf, &test_seqno) > 0)
                //     {
                //         if(packbuf != NULL)
                //         {
                //             log_o(LOG_RAWCANHTTP, "http upload package:%s\n sequence number:%lld", packbuf, test_seqno);

                //             delOneShot(test_seqno);
                //         }
                //         else
                //             log_e(LOG_RAWCANHTTP, "get shot error!");
                //     }
                //     else
                //         log_e(LOG_RAWCANHTTP, "get shot error!");
                // }
                        
                if(MPU_MID_PM == msgheader.sender)
                {
                    switch (msgheader.msgid)
                    {
                        case PM_MSG_SLEEP:
                        case PM_MSG_EMERGENCY:
                        case PM_MSG_OFF:
#if ENABLE_RAWCAN
                            log_o(LOG_RAWCANHTTP, "receive power down message!");
                            stopCanCap();
                            Flush_All_Package_To_Emmc();
                            Save_Seqnos();
                            rawcan_http_sleep = 1;
                            // Rawcan_Http_Sleep_Handler();
#endif
                            break;

                        case PM_MSG_RUNNING:
#if ENABLE_RAWCAN
                            log_o(LOG_RAWCANHTTP, "receive power up   message!");
                            rawcan_http_sleep = 0;
#endif
                            break;

                        default:
                            break;
                    }
                }
                else if (MPU_MID_MID_PWDG == msgheader.msgid)
                {
                    pwdg_feed(MPU_MID_RAWCAN_HTTP);
                }
            }
        }
        else if (res < 0 && EINTR != errno) /* timeout */
        {
            log_e(LOG_RAWCANHTTP, "thread exit unexpectedly, error:%s", strerror(errno));
            break;
        }

#if ENABLE_RAWCAN
        if(Config_Table_Inited == 0)
        {
            log_i(LOG_RAWCANHTTP, "Config table uninitialed!");
            continue;
        }
        
        /* Emmc file storage management */
        pack_seq_no = Get_Cur_Pack_Seq_No();
        emmc_seq_max = Get_Emmc_Seq_Max();
        send_seq_no = Get_Cur_Send_Seq_No();
        emmc_seq_min = Get_Emmc_Seq_Min();

        if(Get_Can_Acquire_Start() == 1)
        {
            /* write file to emmc */
            if(((pack_seq_no -  emmc_seq_max) > CAN_PACKGES_PER_FILE) && ((pack_seq_no -  send_seq_no) > CAN_PACKGES_PER_FILE))
            {
                if(send_seq_no > emmc_seq_max)
                {
                    Set_Emmc_Seq_Min(send_seq_no);
                    Set_Emmc_Seq_Max(send_seq_no - 1);
                }

                log_o(LOG_RAWCANHTTP, "Write packages to emmc start seqno:%lld!", send_seq_no);
                
                if(emmc_seq_max == 0)
                    Write_Packages_To_Emmc(send_seq_no, CAN_PACKGES_PER_FILE);
                else
                    Write_Packages_To_Emmc(emmc_seq_max + 1, CAN_PACKGES_PER_FILE);
            }
            
            /* read file from emmc */
            if(emmc_seq_max > emmc_seq_min)
            {
                log_o(LOG_RAWCANHTTP, "check emmc ram data!");
                /* 500M data space in emmc for http data */
                if(emmc_seq_max - emmc_seq_min > 5000)
                {
                    log_e(LOG_RAWCANHTTP, "EMMC is full clear all data!");
                    Set_Cur_Send_Seq_No(emmc_seq_max + 1);
                }

                /* Refresh Emmc ram buffer */
                if(Check_Emmc_Packages_Ram_Refresh() == 0)
                {
                    log_o(LOG_RAWCANHTTP, "read packages from emmc!");
                    Emmc_Packages_Ram_Deinit();
                    Get_Packages_From_Emmc();
                }
                else
                    log_o(LOG_RAWCANHTTP, "fail to read emmc data!");
            }
        }

        /* delete file in emmc */
        if((emmc_seq_max > emmc_seq_min) && (send_seq_no > emmc_seq_min))
            Delete_Packages_File_In_Emmc(send_seq_no);
#endif
    }

    return NULL;
}

int rawcan_http_run(void)
{
    int ret;
    pthread_t raw_http_tid;
    pthread_attr_t ta;

    pthread_attr_init(&ta);
    pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

    /* create thread and monitor the incoming data */
    ret = pthread_create(&raw_http_tid, &ta, (void *)rawcan_http_main, NULL);

    if (ret != 0)
    {
        return -1;
    }

    return 0;
}
