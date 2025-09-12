#ifndef __CAN_H__
#define __CAN_H__
#include <stdint.h>
#include "predef.h"

typedef struct
{
    const char *name;
    const char *file;
    void (*call)(unsigned, long, long);
} cancb_t;

#define MAKE_CANCB(_name) \
{\
    .name = "cancb_" # _name,\
    .file = __FILE__,\
    .call = cancb_ ## _name,\
}

#define DECLARE_CANCB(_name)   \
const cancb_t cancb_ ##_name ##tbl[] = {\
    MAKE_CANCB(_name),\
};
#define EX_DECLARE_CANCB(_name) \
extern const cancb_t cancb_ ## _name ## tbl[];

#define CANCB_NODE(_name)   cancb_ ## _name ## tbl
/*
CAN回调的事件类型。 */
enum {
    /*
    接收到CAN数据到达。
    arg1 = CAN报文地址，用CAN_ARGV_MSGBUFF转换得到；
    arg2 = CAN报文数量，直接使用。 */
    CANEV_DATA = 1,
    /*
    接收到CAN-TAG报文。
    arg1 = CAN-TAG的时间戳，用CAN_ARGV_TIMESTAMP转换得到。 */
    CANEV_TAG,
    /*
    CAN总线激活。
    arg1 = 激活发生的时间戳，用CAN_ARGV_TIMESTAMP转换得到。 */
    CANEV_ACTIVE,
    /*
    CAN总线失效（超过一定时间没有报文）。
    arg1 = 最后一次报文的时间戳，用CAN_ARGV_TIMESTAMP转换得到。 */
    CANEV_DEACTIVE
};

/*
从CAN事件的参数得到一个64位数的时间戳，单位是毫秒。 */
#define CAN_ARGV_TIM(_arg)      (*(uint64_t*)(_arg))
/*
从CAN事件的参数得到一个报文地址。 */
#define CAN_ARGV_PDU(_arg)      ((canpdu_t*)(_arg))

#define CAN_FD_FLAG     (0x40000000)
#define CAN_EXTEND_FLAG (0x80000000)
#define CAN_DEFINE_FLAG (0x1FFFFFFF)

typedef struct {
    uint32_t msid;
    struct {
        uint8_t port;
        uint8_t size;
        uint8_t invalid;
        uint8_t state;
    };
    uint64_t time;
    /* added for FOTON begin */
    uint32_t rts;                   /* us timestamp: lower four bytes of can reception time in us */
    union
    {
        uint32_t  desc;
        struct
        {
            uint8_t  fdf :  1;      /* can or canfd */
            uint8_t  ide :  1;      /* standard or extended */
            uint8_t  ft_brs :  1;   /* bit rate switch */
            uint8_t  ft_esi :  1;   /* error state indicator, 1 indiates sender is in error passive */
            uint8_t  dir :  1;      /* direction, 0: outgoing 1: incoming */
            uint8_t  bits : 3;      /* reserved for future use */
            uint8_t  byte1;         /* reserved for future use */
            uint8_t  byte2;         /* reserved for future use */
            uint8_t  byte3;         /* reserved for future use */
        };
    };
    /* added for FOTON end */
    union {
        uint8_t  da08[0];
        uint32_t da32[0];
        uint64_t da64[0];
    };
} canpdu_t;

typedef struct{
    canpdu_t hdr;
    union {
        uint8_t  payload[64];
        uint32_t da32[16];
        uint64_t da64[8];
    };
}canpdu_64_t;

ASSERT_EQ(sizeof(canpdu_t), 16 + 8);

#define CAN_NEXT_PDU(_cur) (\
{\
    canpdu_t *_pdu = (canpdu_t*)_cur;\
    (canpdu_t*)((uint64_t*)_pdu + ROUND_DIV((int)(_pdu->size), 8) + 3);\
})

extern void cancb_sleep_mode(void);
extern void cancb_normal_mode(void);
extern void cancb_task_crt_fitter(int (*mess)(uint32_t ));
extern void cancb_task_crt(void);
// extern void moduleCanTp_Can_msg_subscribe_callback(const uint8_t *data, uint32_t *data_len);
extern int cancb_resigster(cancb_t *cancbl, unsigned cbn);
extern unsigned can_time(uint64_t msec);


typedef enum
{
    MSG_SENDTYPE_CYCLE = 0,             //ÖÜÆÚÐÍ
    MSG_SENDTYPE_EVENT,             //ÊÂ¼þÐÍ   
    MSG_SENDTYPE_IFACTIVE,          //Ê¹ÄÜÐÍ 
    MSG_SENDTYPE_CE,                //ÖÜÆÚÊÂ¼þÐÍ
    MSG_SENDTYPE_CA,                //ÖÜÆÚÊ¹ÄÜÐÍ
    MSG_SENDTYPE_ONWRITE,        //on µµÊ±¿ªÊ¼·¢ËÍÊ¹ÄÜÖµ   
    MSG_SENDTYPE_ONWRITE_REP,    //on µµÊ±¿ªÊ¼¿ìËÙ·¢ËÍÊ¹ÄÜÖµ  
    MSG_SENDTYPE_ONCHG,          //on µµ³äµçÊ±¿ªÊ¼·¢ËÍÊ¹ÄÜÖµ 
    MSG_SENDTYPE_ONCHG_REP,      //on µµ³äµçÊ±¿ªÊ¼¿ìËÙ·¢ËÍÊ¹ÄÜÖµ 
    MSG_SENDTYPE_MAX,

}ENUM_BC_MSG_SENDTYPE_DEF; 


typedef enum
{
    BC_MSG_REG_MSG = 0,         //
    BC_MSG_UPDATA,           
    BC_MSG_UPDATA_TIME,
    BC_MSG_UPDATA_CE,  
    BC_MSG_UPDATA_CE_DATA,
    BC_MSG_REG_EVENT_MAX,           
}ENUM_BC_MSG_REG_EVENT_DEF; 


typedef struct {
    union
    {
        uint32_t  msid;
        struct
        {
            uint32_t  id  : 29;  
            uint32_t  esi : 1;//resever
            uint32_t  brs : 1;//CAN FD 使能标识
            uint32_t  edl : 1; //扩展帧标识
        };
    };
    struct {
        uint8_t port;
        uint8_t size;
        uint8_t resv[2];
    };
    uint64_t time;
    union {
        uint8_t  da08[64];
        uint32_t da32[16];
        uint64_t da64[8];
    };
} app_canpdu_t;


typedef struct
{
    app_canpdu_t pdu;
    unsigned char send_type;
    unsigned short  cycle;
    unsigned short  fast_cycle;
    unsigned char  fast_reption;
    unsigned char byte_order;
} mpu_can_bc_msg_t;

int can_bc_updata_msg(ENUM_BC_MSG_REG_EVENT_DEF event,const void *msg, unsigned size);

#endif



