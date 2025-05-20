
/* ATGM332U */
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

#include "log.h"
#include "gps_atgm.h"
#include "gpio.h"
#include "ql_uart.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include "timer.h"
#include "file.h"

#define ATGM        0

#define XSTR(x) #x
#define STR(x) XSTR(x)

#define GPS_ATGM_HWIF_MAX     20
//#define GPS_ATGM_HWIF_FMT    "HW=%" STR(GPS_ATGM_HWIF_LNG) "[^,],%" STR(GPS_ATGM_HWIF_LNG) "s"

#define GPS_GPTXT_SZ(array)                         (sizeof(array) / sizeof(array[0]))
#define GPS_GPTXTFUNC_ENTRY(preifx)                 { #preifx , gps_atgm_decode_cus_ ## preifx }
#define GPS_CASTXT_CHECK_SNP_LEN(buf,len)           do{ if( (len) < 0 || (len)>= sizeof(buf)) { return -1; } }while(0)


int gps_atgm_decode_cus_MA( unsigned char* buf );
int gps_atgm_decode_cus_HW( unsigned char* buf );
int gps_atgm_decode_cus_IC( unsigned char* buf );
int gps_atgm_decode_cus_SW( unsigned char* buf );
int gps_atgm_decode_cus_MO( unsigned char* buf );
int gps_atgm_decode_cus_SM( unsigned char* buf );
int gps_atgm_decode_cus_AN( unsigned char* buf );


GPS_ATGM_CUS_ST gps_atgm_cus_msg_table[]={
    GPS_GPTXTFUNC_ENTRY(MA),
    GPS_GPTXTFUNC_ENTRY(HW),
    GPS_GPTXTFUNC_ENTRY(IC),
    GPS_GPTXTFUNC_ENTRY(SW),
    GPS_GPTXTFUNC_ENTRY(MO),
    GPS_GPTXTFUNC_ENTRY(SM),
    GPS_GPTXTFUNC_ENTRY(AN),
};

unsigned int crc_table2[256]={
    0x00000000, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419,
    0x706af48f, 0xe963a535, 0x9e6495a3, 0x0edb8832, 0x79dcb8a4,
    0xe0d5e91e, 0x97d2d988, 0x09b64c2b, 0x7eb17cbd, 0xe7b82d07,
    0x90bf1d91, 0x1db71064, 0x6ab020f2, 0xf3b97148, 0x84be41de,
    0x1adad47d, 0x6ddde4eb, 0xf4d4b551, 0x83d385c7, 0x136c9856,
    0x646ba8c0, 0xfd62f97a, 0x8a65c9ec, 0x14015c4f, 0x63066cd9,
    0xfa0f3d63, 0x8d080df5, 0x3b6e20c8, 0x4c69105e, 0xd56041e4,
    0xa2677172, 0x3c03e4d1, 0x4b04d447, 0xd20d85fd, 0xa50ab56b,
    0x35b5a8fa, 0x42b2986c, 0xdbbbc9d6, 0xacbcf940, 0x32d86ce3,
    0x45df5c75, 0xdcd60dcf, 0xabd13d59, 0x26d930ac, 0x51de003a,
    0xc8d75180, 0xbfd06116, 0x21b4f4b5, 0x56b3c423, 0xcfba9599,
    0xb8bda50f, 0x2802b89e, 0x5f058808, 0xc60cd9b2, 0xb10be924,
    0x2f6f7c87, 0x58684c11, 0xc1611dab, 0xb6662d3d, 0x76dc4190,
    0x01db7106, 0x98d220bc, 0xefd5102a, 0x71b18589, 0x06b6b51f,
    0x9fbfe4a5, 0xe8b8d433, 0x7807c9a2, 0x0f00f934, 0x9609a88e,
    0xe10e9818, 0x7f6a0dbb, 0x086d3d2d, 0x91646c97, 0xe6635c01,
    0x6b6b51f4, 0x1c6c6162, 0x856530d8, 0xf262004e, 0x6c0695ed,
    0x1b01a57b, 0x8208f4c1, 0xf50fc457, 0x65b0d9c6, 0x12b7e950,
    0x8bbeb8ea, 0xfcb9887c, 0x62dd1ddf, 0x15da2d49, 0x8cd37cf3,
    0xfbd44c65, 0x4db26158, 0x3ab551ce, 0xa3bc0074, 0xd4bb30e2,
    0x4adfa541, 0x3dd895d7, 0xa4d1c46d, 0xd3d6f4fb, 0x4369e96a,
    0x346ed9fc, 0xad678846, 0xda60b8d0, 0x44042d73, 0x33031de5,
    0xaa0a4c5f, 0xdd0d7cc9, 0x5005713c, 0x270241aa, 0xbe0b1010,
    0xc90c2086, 0x5768b525, 0x206f85b3, 0xb966d409, 0xce61e49f,
    0x5edef90e, 0x29d9c998, 0xb0d09822, 0xc7d7a8b4, 0x59b33d17,
    0x2eb40d81, 0xb7bd5c3b, 0xc0ba6cad, 0xedb88320, 0x9abfb3b6,
    0x03b6e20c, 0x74b1d29a, 0xead54739, 0x9dd277af, 0x04db2615,
    0x73dc1683, 0xe3630b12, 0x94643b84, 0x0d6d6a3e, 0x7a6a5aa8,
    0xe40ecf0b, 0x9309ff9d, 0x0a00ae27, 0x7d079eb1, 0xf00f9344,
    0x8708a3d2, 0x1e01f268, 0x6906c2fe, 0xf762575d, 0x806567cb,
    0x196c3671, 0x6e6b06e7, 0xfed41b76, 0x89d32be0, 0x10da7a5a,
    0x67dd4acc, 0xf9b9df6f, 0x8ebeeff9, 0x17b7be43, 0x60b08ed5,
    0xd6d6a3e8, 0xa1d1937e, 0x38d8c2c4, 0x4fdff252, 0xd1bb67f1,
    0xa6bc5767, 0x3fb506dd, 0x48b2364b, 0xd80d2bda, 0xaf0a1b4c,
    0x36034af6, 0x41047a60, 0xdf60efc3, 0xa867df55, 0x316e8eef,
    0x4669be79, 0xcb61b38c, 0xbc66831a, 0x256fd2a0, 0x5268e236,
    0xcc0c7795, 0xbb0b4703, 0x220216b9, 0x5505262f, 0xc5ba3bbe,
    0xb2bd0b28, 0x2bb45a92, 0x5cb36a04, 0xc2d7ffa7, 0xb5d0cf31,
    0x2cd99e8b, 0x5bdeae1d, 0x9b64c2b0, 0xec63f226, 0x756aa39c,
    0x026d930a, 0x9c0906a9, 0xeb0e363f, 0x72076785, 0x05005713,
    0x95bf4a82, 0xe2b87a14, 0x7bb12bae, 0x0cb61b38, 0x92d28e9b,
    0xe5d5be0d, 0x7cdcefb7, 0x0bdbdf21, 0x86d3d2d4, 0xf1d4e242,
    0x68ddb3f8, 0x1fda836e, 0x81be16cd, 0xf6b9265b, 0x6fb077e1,
    0x18b74777, 0x88085ae6, 0xff0f6a70, 0x66063bca, 0x11010b5c,
    0x8f659eff, 0xf862ae69, 0x616bffd3, 0x166ccf45, 0xa00ae278,
    0xd70dd2ee, 0x4e048354, 0x3903b3c2, 0xa7672661, 0xd06016f7,
    0x4969474d, 0x3e6e77db, 0xaed16a4a, 0xd9d65adc, 0x40df0b66,
    0x37d83bf0, 0xa9bcae53, 0xdebb9ec5, 0x47b2cf7f, 0x30b5ffe9,
    0xbdbdf21c, 0xcabac28a, 0x53b39330, 0x24b4a3a6, 0xbad03605,
    0xcdd70693, 0x54de5729, 0x23d967bf, 0xb3667a2e, 0xc4614ab8,
    0x5d681b02, 0x2a6f2b94, 0xb40bbe37, 0xc30c8ea1, 0x5a05df1b,
    0x2d02ef8d
};

GPS_ATGM_DEV_ST gps_atgm_dev;

static unsigned char checksum8(unsigned char *data, int len)
{
    unsigned char checksum=0;
    int i =0;
    for (i = 0; i < (len-3); i++)
    {
        checksum^=data[i+1];
    }
    return checksum;
}

static u_int32_t CRC32(u_int32_t crc, char *buff, int size)
{
    int i = 0;
    for (i = 0; i < size; i++)
        crc = (crc >> 8) ^ crc_table2[(crc & 0xff) ^ (unsigned char)buff[i]];
    return crc;
}

static size_t coverMsg(u_int8_t *msg, u_int8_t *buffer, u_int16_t bufferSize)
{
    int pos=0;              // 位置计数
    msg[pos++]=Head;    // 添加起始字符
    int i =0;
    for(i=0;i<bufferSize;i++)
    {
        switch(buffer[i])
        {
        case Head:  // 对0xdb de dc进行转义处理
        case END:
        case KeyConvert:
            msg[pos++]=0xDC;    // 添加转义符号
            msg[pos++]=buffer[i]&(~KeyMaskBit); // 转义处理
            break;
        default:
            msg[pos++]=buffer[i];   // 正常情况,不做处理
            break;
        }
    }
    msg[pos++]=END;  // 添加结束字符
    return pos; // 返回转义后长度
}

unsigned char gps_atgm_cs( unsigned char* data, int len)
{
    unsigned char cs = 0;
    while (len--)
    {
        cs ^= *data++;
    }
    return cs;
}

int gps_atgm_ant_set( int ant_st)
{
    if( gps_atgm_dev.ant != ant_st )
    {
        log_o( LOG_GPS , "Ant status change : %d" , ant_st );
        gps_atgm_dev.ant = ant_st;
    }
    return 0;
}

int gps_atgm_ant_get()
{
    return gps_atgm_dev.ant;
}

int gps_atgm_get_serial(char* buff,int buff_len)
{
    int info_len = strlen( gps_atgm_dev.serial );

    if( buff == NULL || info_len > buff_len )
    {
        return 0;
    }
    memcpy( buff , gps_atgm_dev.serial , info_len );
    return info_len;
}

int gps_atgm_get_hwinfo( char* buff ,int buff_len )
{
    int info_len = strlen( gps_atgm_dev.hwinfo );

    if( buff == NULL || info_len > buff_len )
    {
        return 0;
    }
    memcpy( buff , gps_atgm_dev.hwinfo , info_len );
    return info_len;
}

int gps_atgm_decode_cus_MA ( unsigned char* buf)
{
    char ma[10]={0};
    if( sscanf((char*)buf , "MA=%9s" , ma ) )
    {
        log_o( LOG_GPS , "MA info %s  %d" , ma,strlen(ma) );
    }
    return 0;
}

int gps_atgm_decode_cus_HW (unsigned char* buf)
{
    unsigned char hwinfo[ GPS_ATGM_HWIF_MAX ] = {0};
    unsigned char serial[ GPS_ATGM_HWIF_MAX ] = {0};
    
    if( sscanf((char const*)buf , "HW=%[^,],%[^$]" , hwinfo , serial ))
    {
        memcpy( gps_atgm_dev.hwinfo , hwinfo , GPS_ATGM_HWIF_MAX );
        memcpy( gps_atgm_dev.serial , serial , GPS_ATGM_HWIF_MAX );
        log_o( LOG_GPS , "hwinfo %s len %d",gps_atgm_dev.hwinfo , strlen(gps_atgm_dev.hwinfo));
        log_o( LOG_GPS , "serial %s len %d",gps_atgm_dev.serial , strlen(gps_atgm_dev.serial));
    }
    return 0;
}

int gps_atgm_decode_cus_IC ( unsigned char* buf)
{
    char ic_info_1[30]={0};
    char ic_info_2[30]={0};
    if( sscanf((char const*)buf , "IC=%29[^,],%29[^$]", ic_info_1 , ic_info_2 ) )
    {
        log_o( LOG_GPS , "ic_info_1 %s  %d",ic_info_1,strlen(ic_info_1));
        log_o( LOG_GPS , "ic_info_2 %s  %d",ic_info_2,strlen(ic_info_2));
    }
    return 0;

}
int gps_atgm_decode_cus_SW ( unsigned char* buf)
{
    char sw_info[20]={0};
    if( sscanf((char *)buf , "SW=%19s", sw_info ) )
    {
        log_o( LOG_GPS , "sw_info %s  %d",sw_info,strlen(sw_info));
    }
    return 0;
}
int gps_atgm_decode_cus_MO ( unsigned char* buf)
{
    char mo_info;
    if( sscanf((char*)buf , "MO=%c", &mo_info ) )
    {
        log_o( LOG_GPS , "mo_info %c  %d" , mo_info , sizeof(mo_info));
    }
    return 0;
}
int gps_atgm_decode_cus_SM ( unsigned char* buf)
{
    log_o( LOG_GPS , "sm recv --> %s",buf);
    return 0;
}

int gps_atgm_decode_cus_AN ( unsigned char* buf)
{
    unsigned char st_firx[5] = {0};
    if( sscanf((char*)buf , "ANTENNA %5s" , st_firx ))
    {
        //log_i( LOG_GPS , "na st_firx %s",st_firx);
        if( ( memcmp( st_firx , "OPEN" , strlen("OPEN")) ) == 0)
        {
            gps_atgm_ant_set( AGTM_GPS_ANT_OPEN );
        }
        else if( ( memcmp( st_firx , "OK" , strlen("OK") ) ) == 0 )
        {
            gps_atgm_ant_set( AGTM_GPS_ANT_OK );
        }
        else if( ( memcmp( st_firx , "SHORT" , strlen("SHORT") ) ) == 0 )
        {
            gps_atgm_ant_set( AGTM_GPS_ANT_SHORT );
        }
        else
        {
            ;//do nothing
        }
    }
    return 0;
}

int gps_atgm_decode_txt(unsigned char *buf)
{
    int i = 0;
    char msg[300] = {0};

    if( ( sscanf( (char*)buf , "$GPTXT,%*[^,],%*[^,],%*[^,],%[^*]" , msg ) ) )
    {
        ;//do nothing
    }
    else
    {
        return -1;
    }

    for( i =0 ; i < (sizeof(gps_atgm_cus_msg_table)/sizeof(GPS_ATGM_CUS_ST)) ; i++)
    {
        if( !memcmp( msg , gps_atgm_cus_msg_table[i].fun_name , 2) )
        {
            if( gps_atgm_cus_msg_table[i].func != NULL)
            {
                gps_atgm_cus_msg_table[i].func( (unsigned char*)msg );
            }
            break;
        }
    }
    return 0;
}

int gps_atgm_msg_castxt_00( void* para )//save config info to flash
{
    char cas[50] = {0};
    int caslen = 0;
    caslen = snprintf( cas , sizeof(cas) , "$PCAS00" );
    GPS_CASTXT_CHECK_SNP_LEN( cas , caslen);

    caslen = snprintf( cas ,  sizeof(cas) ,"%s*%02X\r\n" ,cas, gps_atgm_cs( (unsigned char*)(cas + 1) , caslen - 1  ) );
    GPS_CASTXT_CHECK_SNP_LEN( cas , caslen);

    return ( (gps_atgm_dev.fd > 0) && gps_atgm_dev.cas_send_func ) ? ( gps_atgm_dev.cas_send_func( (unsigned char*)cas , caslen ) ) : 0;
}

int gps_atgm_msg_castxt_01( void* para)// set the serial baud rate
{
    if( para == NULL)
    {
        return -1;
    }
    unsigned int baud = *(unsigned int*)para;
    char cas[50] = {0};
    int caslen = 0;

    caslen = snprintf( cas , sizeof(cas) , "$PCAS01,%u", baud);
    GPS_CASTXT_CHECK_SNP_LEN( cas , caslen);

    caslen = snprintf( cas , sizeof(cas) , "%s*%02X\r\n" , cas , gps_atgm_cs( (unsigned char*)(cas + 1) , caslen - 1  ));
    GPS_CASTXT_CHECK_SNP_LEN( cas , caslen);

    return ( (gps_atgm_dev.fd > 0) && gps_atgm_dev.cas_send_func ) ? (gps_atgm_dev.cas_send_func( (unsigned char*)cas , caslen ) ) : 0;
}

/*1HZ : 1000  2HZ : 500   5HZ : 200   10HZ:100*/
int gps_atgm_msg_castxt_02( unsigned int para )//Set the update time interval
{
    unsigned int reflash = para;
    char cas[20] = {0};
    char cas_temp[20] = {0};
    int caslen = 0;

    caslen = snprintf( cas , sizeof(cas) , "$PCAS02,%u", reflash);
    GPS_CASTXT_CHECK_SNP_LEN( cas , caslen);
    caslen = snprintf( cas_temp , sizeof(cas_temp) , "%s*%02X\r\n" , cas , gps_atgm_cs( (unsigned char*)(cas + 1) , caslen - 1  ));
    GPS_CASTXT_CHECK_SNP_LEN( cas_temp , caslen);

    return ( (gps_atgm_dev.fd > 0) && gps_atgm_dev.cas_send_func) ? (gps_atgm_dev.cas_send_func( (unsigned char*)cas_temp , caslen )) : 0;
}


#if 0
int gps_atgm_msg_castxt_03( void* para )//设置要求输出或停止输出的nmea语句
{
    char cas[100] = {0};
    int caslen = 0;
    return 0;
}
#endif

int gps_atgm_msg_castxt_04( int type )//配置工作系统
{
    char cas[20] = {0};
    char cas_temp[20] = {0};
    int caslen = 0;

    switch( type )
    {
        case ATGM_CAS_04_BD:
            caslen = snprintf( cas , sizeof(cas) ,"$PCAS04,12,52");//配置为BD2 BD3
            //caslen = snprintf( cas , sizeof(cas) ,"$PCAS04,12,52,10");
            GPS_CASTXT_CHECK_SNP_LEN( cas , caslen);
        break;
        default:
            log_o( LOG_GPS ,"04 default return");
        return 0;
    }

    caslen = snprintf( cas_temp , sizeof(cas_temp) , "%s*%02X\r\n" , cas , gps_atgm_cs( (unsigned char*)(cas + 1) , caslen - 1  ) );
    GPS_CASTXT_CHECK_SNP_LEN( cas , caslen);

    return ( (gps_atgm_dev.fd > 0) && gps_atgm_dev.cas_send_func) ? (gps_atgm_dev.cas_send_func( (unsigned char*)cas_temp , caslen )) : 0;;
}

#if 0
int gps_atgm_msg_castxt_05( void* para )//设置nmea协议类型
{
    char cas[100] = {0};
    int caslen = 0;
    return 0;
}
#endif

int gps_atgm_msg_castxt_06( unsigned int para)
{
    unsigned int info = para;
    char cas[20] = {0};
    char cas_temp[20] = {0};
    int caslen = 0;

    caslen = snprintf( cas , sizeof(cas) ,"$PCAS06,%d",info);
    GPS_CASTXT_CHECK_SNP_LEN( cas , caslen);

    caslen = snprintf( cas_temp , sizeof(cas_temp) , "%s*%02X\r\n" , cas , gps_atgm_cs( (unsigned char*)(cas + 1) , caslen - 1  ) );
    GPS_CASTXT_CHECK_SNP_LEN( cas_temp , caslen);

    return ( (gps_atgm_dev.fd > 0) && gps_atgm_dev.cas_send_func) ? (gps_atgm_dev.cas_send_func( (unsigned char*)cas_temp , caslen )) : 0;
}

#if 0
int gps_atgm_msg_castxt_10( void* para )//接收机重启
{
    char cas[100] = {0};
    int caslen = 0;
    return 0;
}

int gps_atgm_msg_castxt_12( void* para )//接收机待机模式控制
{
    char cas[100] = {0};
    int caslen = 0;
    return 0;
}

int gps_atgm_msg_castxt_15( void* para )//卫星系统控制指令，可以配置是否接收系统中任何一颗卫星。配置该语句后，建议重启接收机
{
    char cas[100] = {0};
    int caslen = 0;
    return 0;
}

int gps_atgm_msg_castxt_20( void* para )//在线升级指令
{
    char cas[100] = {0};
    int caslen = 0;
    return 0;
}
#endif
int gps_atgm_write( unsigned char* buf , int buf_len)
{
    return Ql_UART_Write( gps_atgm_dev.fd, (const char*)buf ,buf_len);
}

int gps_atgm_dev_init()
{
    memset( &gps_atgm_dev , 0 , sizeof(GPS_ATGM_DEV_ST) );
    gps_atgm_dev.fd = -1;
    gps_atgm_dev.ant = -1;
    gps_atgm_dev.cas_send_func = gps_atgm_write;
    //Set_GPS_RESET_level();
    return 0;
}

void gps_atgm_dev_set_fd( int fd )
{
    gps_atgm_dev.fd = fd;
}

#if ATGM
int gps_atgm_dev_get_fd() // 获取设备
{
    return gps_atgm_dev.fd;
}

int gps_atgm_dev_open() // 打开设备
{
    log_o(LOG_GPS, "open gps atgm device");
    if ( gps_atgm_dev.fd <= 0)
    {
        gps_atgm_dev.fd = Ql_UART_Open ( GPS_ATGM3320U_UART_PORT , 115200 , FC_NONE );
        if ( gps_atgm_dev.fd < 0)
        {
            log_e(LOG_GPS, "open gps atgm device error");
            return -1;
        }
        log_e ( LOG_GPS, "open success = %d" , gps_atgm_dev.fd );
    }
    else
    {
        log_e ( LOG_GPS , "gps_atgm_dev.fd is open" );
    }
    return gps_atgm_dev.fd;
}

int gps_atgm_read(    )
{
    char read_buff[1000] = {0};
    int read_slen = 0;

    read_slen = Ql_UART_Read( gps_atgm_dev.fd , read_buff , sizeof(read_buff) -1 );
    if( read_slen < 0)
    {
        log_e( LOG_GPS , "%d read return %s",gps_atgm_dev.fd,strerror(errno));
        //Set_GPS_RESET_level();
        return -1;
    }
    printf("%s\r\n",read_buff);
    return 0;
}

int gps_atgm_dev_close()
{
    log_o(LOG_GPS, "close gps atgm device");
    if(gps_atgm_dev.fd > 0)
    {
        close( gps_atgm_dev.fd );
        gps_atgm_dev.fd = -1;
    }
    return 0;
}

void gps_atgm_reset()
{
    log_e( LOG_GPS , "gps atgm reset");
}

#endif

#if 0
/*
    功能：GPS模块复位
    入参：level 1: 复位   0: 非复位
    出参：0: 成功    其它值: 失败
    说明：在GPS模块上拉复位引脚GPS_RESET_Pin，1表示复位，0表示非复位。
    注意：请先初始化GPS_RESET_Pin，并保证其引脚方向为输出。
*/
#define GPS_RESET_Pin PINNAME_WLAN_EN

int Set_GPS_RESET_level(int level)
{
    int iRet = -1;
    iRet = Ql_GPIO_Init(GPS_RESET_Pin, PINDIRECTION_OUT, PINLEVEL_LOW, PINPULLSEL_DISABLE);
    if(iRet!= 0)    
    {
        printf("GPS_RESET_Init failed\n");
        return iRet;
    }
    if (0 == level)
    {
        Ql_GPIO_SetLevel(GPS_RESET_Pin, PINLEVEL_LOW);
        printf("< Pull pin level to low >\n");
    }else if(level ==1){
        Ql_GPIO_SetLevel(GPS_RESET_Pin, PINLEVEL_HIGH);
        printf("< Pull pin level to high >\n");
    }
    else printf("< please input 1 or 0 >\n");
    return iRet;
}
#endif

/* atgm IC update */
int atgm_update(int ttyfd)
{
    int length=0;

    //int count=0;
    int flag=0;
    // set_serial(ttyfd,115200,8,'N',1);

    unsigned char buf[1024];
    unsigned char update_buf[200*1024];

    unsigned char *up;
    int update_buf_length=0;

    if( !file_exists( OPEN_FILE_NAME) )
    {
        log_e( LOG_GPS , "upgrade file no exist" );
        return -1;
    }

    int read_fd = open(OPEN_FILE_NAME,O_RDONLY);
    if( read_fd < 0)
    {
        log_e( LOG_GPS , "open fail!!!");
        return -1;
    }

    log_o( LOG_GPS , "Wait for file transferring agps data.");

    up = update_buf;
    update_buf_length = 0;
    int i = 0;
    for ( i = 0; i < 200; i++)
    {
        length = read(read_fd, buf, 1024);	
        if (length < 0) 
        {
            log_e( LOG_GPS , "ERROR, reading from file.");
            return -1;
        }
        else if (length == 0 ) 
        {
            log_o( LOG_GPS , "All update data are received. Total bytes: %d",update_buf_length);
            break;
        }
        else
        {
            //printf("Received %d bytes from update data.\n", length);
            memcpy(up, buf, length);
            up += length;
            update_buf_length += length;
        }
    }
    close(read_fd);

    UBF_Head ubfHead;                   // ubf头
    //u_int16_t   codeType;
    if(update_buf_length>sizeof(UBF_Head)&&update_buf[0]=='A'&&update_buf[1]=='T')  // 检查ubf文件合法性
    {
        memset(&ubfHead,0,sizeof(UBF_Head));
        memcpy(&ubfHead,update_buf,sizeof(UBF_Head)); // 获取ubf文件头结构体

        log_o( LOG_GPS ,"ubfHead.codeSize==%d  --------%d",ubfHead.codeSize,ubfHead.cs);

        if(ubfHead.cs+ubfHead.codeSize<update_buf_length)   // 检查ubf文件长度
        {
            //codeType=ubfHead.codeType;  // 获取代码类型
            ubfHead.chModuleName[15]=0; // 防止字符串溢出
            ubfHead.chCodeVersion[15]=0;// 防止字符串溢出
            // if(onlineDelay>0)       // 串口延迟,避开乱码
            //     qWait.wait(&m,onlineDelay);
            // sleep(1);
            flag=STAT_REQUEST_UPDATE;
            log_o( LOG_GPS , "ubfHead.codeSize==%d",ubfHead.codeSize);
        }
        else    // ubf文件长度有误,显示非法信息
        {
            log_e( LOG_GPS ,"Illegal UBF file!");
            flag=STAT_NORMAL_EXIT;
            return -1;
        }
    }
    else
    {   // ubf起始字符错误,这不是ubf文件
        log_e(LOG_GPS , "This is not a UBF file!");
        flag=STAT_NORMAL_EXIT;
        return -1;
    }

    char rxmsg[1024] = {0};
    length=write(ttyfd, online_update, strlen(online_update));
    sleep(1);

    log_o( LOG_GPS , "Wait for update response");

    for( i = 0; i < 5;i++)
    {
        memset(rxmsg , 0 , sizeof(1024));
        length = read ( ttyfd , rxmsg , 1024 );
        //printf("\nrx data:%s\n",rxmsg);
        if ( strstr(rxmsg,Ack_update) != NULL)
        {
            flag = STAT_SETUP_PARAM;
            break;
        }
        
    }
    if( i >= 5)
    {
        log_e( LOG_GPS , "No upgrade response was received" );
        return -1;
    }

    log_o( LOG_GPS , "Enter the upgrade phase" );

    memset(rxmsg,0,sizeof(rxmsg));

    ATBUP_SETPARAM0 Set_parameter={
        .keyBegin=Head,
        .length=13,
        .deviceId=0x01,
        .cmdType=0x02,
        .codeType=ubfHead.codeType,
        .codeLength=ubfHead.codeSize,
        .stAddr=ubfHead.stAddr,
        .keyEnd=END
    };
    if(ubfHead.codeType==UpdateCode)    // 如果是自举代码,修改基带参考频率
    {
        Code_INFO *pInfo=(Code_INFO*)(update_buf+ubfHead.cs+0x15A0);    // 获取自举代码结构
        pInfo->ifFrequency=ifClk;       // 设置基带中频频率
        u_int32_t crc32=0xFFFFFFFF;
        crc32=CRC32( crc32 ,(char*) update_buf+ubfHead.cs ,ubfHead.codeSize-4 );  // 重新计数CRC32校验和
        memcpy(update_buf+ubfHead.cs+ubfHead.codeSize-4,&crc32,4);    // 将新的CRC32校验和写入buffer
    }
    else
    {
        log_o( LOG_GPS , "Firmware_Type=%d",ubfHead.codeType);// 不为自举代码，打印升级类型
    }

    u_int8_t *data_p;              //数据发送指针
    data_p=&Set_parameter.keyBegin;
    Set_parameter.chksum=checksum8(data_p,Set_parameter.length+4);      //length段数据+4为数据帧全部数据

    #if 0
    for ( i = 0; i < Set_parameter.length+4; i++)
    {
        printf("%02X ",data_p[i]);
    }
    #endif

    log_o( LOG_GPS , "Send set up parameters");

    write(ttyfd,data_p,sizeof(Set_parameter));

    log_o( LOG_GPS , "Wait-for-response:");

    sleep(1);

    unsigned char Rx_data[100];
    length=read(ttyfd, Rx_data, sizeof(Rx_data));

    if ( Rx_data[0] == Head && checksum8(Rx_data,length)==Rx_data[length-2])
    {
        #if 0
        for ( i = 0; i < length; i++)
        {
            printf("%02X ",Rx_data[i]);    /* code */
        }
        #endif
    }
    else {
        log_e( LOG_GPS , "set Parameters ack ERROR!");
        return -1;
    }

    ATBUP_SETPARAM1 *get_parameters_ack=(ATBUP_SETPARAM1 *)Rx_data;

    switch (get_parameters_ack->ack)
    {
        case Support_upgrade:
            log_e( LOG_GPS , "Support_upgrade");
            break;
        case type_error:
            log_e( LOG_GPS , "type_error");
            return -1;
        case length_error:
            log_e( LOG_GPS , "length_error");
            return -1;
            // break;
        case cmd_error:
            log_e( LOG_GPS , "cmd_error");
            return -1;
        default:
            log_e( LOG_GPS , "error------------------");
            return -1;
    }
    
    Send_firmware_data firmware_data={
        .keyBegin=Head,
        .length=maxPackageSize+9,//((get_parameters_ack->maxPk)>>2)+9,
        .deviceId=0x01,
        .cmdType=0x05,
        .TotalPk=(ubfHead.codeSize+maxPackageSize-1)/maxPackageSize,//(ubfHead.codeSize+((get_parameters_ack->maxPk)>>2)-1)/((get_parameters_ack->maxPk)>>2),
        .PkNo=1,
        .PkSize=maxPackageSize,
        .keyEnd=END
    };
    // sleep(1);

    data_p=&firmware_data.keyBegin;

    size_t PkData_size = sizeof(firmware_data.PkData);

    log_o( LOG_GPS , " Wait send firmware data , send len:%d",firmware_data.length);

    u_int8_t Rx_ack[100];              //接收buf
    Recieve_Upgread_Ack *get_upgead_ack=(Recieve_Upgread_Ack *)Rx_ack;         //应答结构体接收数据
    float Upgrade_progress;           //升级进度
    u_int8_t *p_updata=update_buf+ubfHead.cs;           //指向发送地址即ubf代码段代码长度为ubfHead.codeSize

    u_int16_t Last_data_len=ubfHead.codeSize%PkData_size;       //最后一帧数据长度

    u_int8_t *Last_data=malloc(Last_data_len+11);   //最后一帧数据（不包含包头包尾）包头包尾在转义接口内添加

    int MsgPos=0;
    size_t cover_len;
    u_int8_t * msg=malloc(PkData_size+100);                         //由于转义会加大数据长度，需要分配一个较大数组，以免溢出

    if( msg == NULL )
    {
        log_e( LOG_GPS , "malloc fail");
        return -1;
    }
    
    for (firmware_data.PkNo = 1; firmware_data.PkNo <= firmware_data.TotalPk; firmware_data.PkNo++)
    {

        Upgrade_progress=((float)firmware_data.PkNo/(float)firmware_data.TotalPk)*100;      /*计算升级进度*/
        log_o(LOG_GPS,"update progress:%f %%",Upgrade_progress);

        firmware_data.chksum=0;

        if(firmware_data.PkNo==firmware_data.TotalPk){                              /*该判断下拼接最后一帧数据*/

            firmware_data.length=Last_data_len+9;
            //printf("Last data len====%d\n",Last_data_len);
            memcpy(Last_data,&firmware_data.length,2);
            MsgPos+=2;
            Last_data[MsgPos++]=firmware_data.deviceId;
            Last_data[MsgPos++]=firmware_data.cmdType;
            memcpy(Last_data+MsgPos,&firmware_data.TotalPk,2);
            MsgPos+=2;
            memcpy(Last_data+MsgPos,&firmware_data.PkNo,2);
            MsgPos+=2;
            firmware_data.PkSize=Last_data_len;
            memcpy(Last_data+MsgPos,&firmware_data.PkSize,2);
            MsgPos+=2;

            memcpy(Last_data+MsgPos,(p_updata+(firmware_data.PkNo-1)*PkData_size),Last_data_len);
            MsgPos+=Last_data_len;

            for( i=0;i<MsgPos;i++)    // 计算最后数据的校验和
            {
                firmware_data.chksum^=Last_data[i];
            }
            Last_data[MsgPos++]=firmware_data.chksum;

        }
        else{
            memcpy(firmware_data.PkData,(p_updata+(firmware_data.PkNo-1)*PkData_size),PkData_size);      //依次赋值给发送数据buff中
             firmware_data.chksum=checksum8(data_p,firmware_data.length+4);            //计算发送校验和
        } 
      
        if(firmware_data.PkNo==firmware_data.TotalPk)   
            cover_len= coverMsg(msg,Last_data,MsgPos);
        else 
            cover_len= coverMsg(msg,data_p+1,firmware_data.length+2);   //转义接口内会添加包头包尾，data_p+1跳过包头传入，长度=length位+2

        //printf("cover_len==%d\n",cover_len);
        length=write(ttyfd,msg,cover_len);
        //printf("Wait reieve upgread Ack:\n");
        flag=STAT_TRANSFER_DATA;
        uint32_t start_time = tm_get_time();
        //printf("systime= %d \n",start_time);
        do
        {
            if(time_get_diff(tm_get_time() , start_time)>=200)   return -1;
            length=read(ttyfd,Rx_ack,sizeof(Rx_ack));/* code */
            if(get_upgead_ack->keyBegin==Head && get_upgead_ack->keyEnd==END && get_upgead_ack->PkNo==firmware_data.PkNo) flag=STAT_TRANSFER_DATA_OK;
        } while (flag!=STAT_TRANSFER_DATA_OK);

        memset(msg,0,PkData_size+100);                                                                    /*清楚代码段内数据 */
        memset(firmware_data.PkData,0,sizeof(firmware_data.PkData));
        
        if(length<0)
        {
            log_e( LOG_GPS , "Send firmware data ERR !!!");
            free(Last_data);
            free(msg);
            return -1;
        }
    }

    free(Last_data);
    free(msg);

    sleep(1);

    u_int8_t Ack_reboot[8];
    ACK_Data_8 *Ack_8b=(ACK_Data_8 *)Ack_reboot;
    //printf("cccccccccc\n");
    uint32_t start_time =tm_get_time();

    do                      //延迟1s后死等，等待升级应答//应答
    {
        if(time_get_diff(tm_get_time() , start_time)>=2*1000)   return -1;
        length=read(ttyfd,Ack_reboot,8);

        log_o( LOG_GPS , "Wait for the upgrade to complete");

        usleep(200*1000);

    } while(Ack_8b->chksum!=checksum8(Ack_reboot,8)||Ack_8b->keyBegin!=Head);

    if(Ack_8b->cmdType==0x86){
        switch (Ack_8b->ack)
        {
        case 0:
            log_e( LOG_GPS , "Update successfully !!!");
            break;
        case 1:
            log_e( LOG_GPS , "Firmware data err !!!");
            break;
        case 2:
            log_e( LOG_GPS , "Code burn error !!!");
            break;
        case 3:
            log_e( LOG_GPS , "Code validation error !!!");
            break;
        default:
            log_e( LOG_GPS , "Code ID does not match !!!");
            break;
        }
    }
    else {
        log_e( LOG_GPS , "data send err, ACK:%02x %02x %02x %02x %02x %02x %02x %02x",\
            Ack_reboot[0],Ack_reboot[1],Ack_reboot[2],Ack_reboot[3],Ack_reboot[4],Ack_reboot[5],Ack_reboot[6],Ack_reboot[7]);
    }

    memset( Ack_8b , 0 , sizeof( ACK_Data_8 ) );
    //printf("\n");

    sleep(1);       //接收成功后需要等待一秒在进行发送重启命令

    u_int8_t reboot[8]={0xDB, 03, 00, 01, 06, 04, 0xDE};    //重新启动指令
    length=write(ttyfd,reboot,7);
    // sleep(1);
    start_time =tm_get_time();

    do{
        if(time_get_diff(tm_get_time() , start_time)>=1000)   return -1;
        length=read(ttyfd,Ack_reboot,8);
        
    }while (Ack_8b->chksum!=checksum8(Ack_reboot,8)&&Ack_8b->keyBegin!=Head);
    
    if(Ack_8b->cmdType==0x06){
        switch (Ack_8b->ack)
        {
        case 0:
            printf("Reboot successfully\n");
            break;
        default:
            printf("Reboot Err! ! ! !\n");
            return -2;
            break;
        }
    }
    // free(update_buf);
    return 0;
}

/* atgm AGPS*/
int Get_AGPS_info(int tty,AGPS_mode mode)
{
    int sockfd, n, counter;
    int portno = CAS_AGPS_PORT;
    struct sockaddr_in serv_addr;
    struct hostent *server;
    char message[128]={0};	
    int agps_buffer_length;
    char agps_buffer[8 * 1024];
    char buffer[1024];
    char *p;

    printf("Create a socket.\n");
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0){
        printf("ERROR, opening socket.\n");
        return -1;
    }

    printf("Get agps server by name.\n");
    server = gethostbyname(CAS_AGPS_SERVER);
    if (server == NULL){
        printf("ERROR, no such host.\n");
        return -1;
    }

    printf("Copy agps server information to socket address struct\n");
    memset((char *) &serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    memcpy((char *) &serv_addr.sin_addr.s_addr,
       (char *) server->h_addr_list[0],
       server->h_length);
    serv_addr.sin_port = htons(portno);

    printf("Connect to agps server.\n");
    if (connect(sockfd, (struct sockaddr *) &serv_addr, sizeof(serv_addr)) < 0) 
    {
        printf("ERROR, cannot connect to server.\n");
        return -1;
    }

    if(!mode)
    {
        printf("Build agps 'ephemeris' message.\n");
        sprintf(message, "user=%s;pwd=%s;gnss=%s;cmd=%s;", USER_NAME, PASS_WORD,"bd","eph");   
    }
    else
    {
        printf("Build agps 'full' message.\n");
        sprintf(message, "user=%s;pwd=%s;gnss=%s;cmd=%s;", USER_NAME, PASS_WORD,"bd","full"); 
    }

    // sprintf(message, "user=%s;pwd=%s;gnss=%s;cmd=%s;", USER_NAME, PASS_WORD,"gps+bd","eph");   
    printf("Message: %s\n", message);
    printf("Send message to agps server.\n");
    n = write(sockfd, message, strlen(message));
    if (n < 0) {
        printf("ERROR, writing to socket.\n");
        return -1;
    }	

    printf("Wait for server transferring agps data.\n");
    p = agps_buffer;
    agps_buffer_length = 0;
    for (counter = 0; counter < 100; counter++) 
    {
        n = read(sockfd, buffer, 1024);	
        if (n < 0) 
        {
            printf("ERROR, reading from socket.\n");
            return -1;
        }
        else if (n == 0 ) 
        {
            printf("All agps data are received.\nTotal bytes: %d\n", agps_buffer_length);
            break;
        }
        else 
        {
            //~ printf("\nLength: %d\n\n%s", n, buffer);
            printf("Received %d bytes from agps server.\n", n);	
            memcpy(p, buffer, n);
            p += n;
            agps_buffer_length += n;
        }
    }
    close(sockfd);

    // The code below is for DEBUG purpose
    if (0) 
    {
        printf("Demostrate agps_buffer, agps_buffer_length = %d.\n\n", agps_buffer_length);
        int row = 0;
        int col = 0;
        for (counter = 0; counter < agps_buffer_length; counter++) 
        {
            unsigned char c = agps_buffer[counter];
            if (row < 3) 
            {
                printf("%c", c);
            }
            else 
            {
                printf("%02X ", c);
                col += 1;
                if (col >= 20) 
                {
                    printf("\n");
                    col = 0;
                }
            }
            if (c == '\n')
            {
                row += 1;
            }
        }
    }	
    printf("\n\n");
    // printf("Now, you can send these data to gnss module through tty.\n");
    // printf("Using code like:\nwrite(tty_fd, agps_buffer, agps_buffer_length);\n");
    sleep(1);

    int len =write(tty, agps_buffer, agps_buffer_length);
    if(len <0)
    {
        printf("fail to send \n");
    }
    else printf("send length: %d\n",len);

    return len;
}

