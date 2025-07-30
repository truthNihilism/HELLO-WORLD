#ifndef __MQTT_SOCK_H__
#define __MQTT_SOCK_H__
#ifdef __cplusplus
extern "C" {
#endif

#include "lock.h"
#include "list.h"
#include "sock.h"

// typedef struct _inst_tls_dat_t {
//     const char  *cpl;   // cipher list
//     const char  *rca;   // root CA
//     const char  *crt;   // client cert
//     unsigned char type; // link_type
//     union {
//         const char  *key; // private key            --soft
//         struct {
//             const char    chn; // ssl channel       --hard
//             unsigned char pub; // public key id     --hard
//             unsigned char pri; // private key id    --hard
//         };
//     };
// } inst_tlsd_t;

// typedef enum {
//     INST_SOCK_APNID_PRIVATE = 0, /* private network */
//     INST_SOCK_APNID_PUBLIC,      /* public network  */
//     INST_SOCK_APNID_OTHER,
//     INST_SOCK_NET_TYPE_NUM,
// }INST_SOCK_NET_TYPE;
  

// enum {
//     INST_SOCK_TYPE_UDP,
//     INST_SOCK_TYPE_TCP,
//     INST_SOCK_TYPE_SYNCTCP,
//     INST_SOCK_TYPE_TLS,
//     INST_SOCK_TYPE_TLS_ENG, // tls with openssl engine
// };

// enum {
//     INST_SOCK_STAT_CLOSED = 0,
//     INST_SOCK_STAT_OPENED,
//     INST_SOCK_STAT_INPROG,
// };

// typedef struct _inst_sock_t {
//     const char  *name;
//     const char  *file;
//     const char  type; // TCP/UDP type
//     //const char  bnb; // blocking or non-blocking
//     const char  aid; // APN id
//     inst_tlsd_t      *tdat; // TLS data
//     lock_t      lock[1];
// #define SOCK_MAX_URLLEN 256
//     char        url[SOCK_MAX_URLLEN];
//     int         port;
//     uint64_t    chcktime;
//     uint64_t    linktime;
//     pthread_t   tid;
//     int         stat;
//     int         sockfd;
//     void        *sync;
//     void        *tls;
// } inst_sock_t;

// typedef struct{
//     int (*socks_open)(inst_sock_t *sock, const char *, int );
//     int (*socks_close)(inst_sock_t *sock);
//     int (*socks_send)(inst_sock_t *sock, uint8_t *, int , void (*socks_sync_t)(void));
//     int (*socks_recv)(inst_sock_t *sock, uint8_t *, int );
//     int (*socks_status)(inst_sock_t *sock);
// }inst_mqttsock_funPtr_t;

// void mqttsock_funPter_register(inst_mqttsock_funPtr_t funPtr);
// inst_mqttsock_funPtr_t *inst_get_mqttsock(void);

#ifdef __cplusplus
}
#endif
#endif
