#ifndef __SOCK_H__
#define __SOCK_H__
#ifdef __cplusplus
extern "C" {
#endif

#if 0
#include "lock.h"
#include "list.h"

typedef struct _tls_dat_t {
    const char  *cpl;   // cipher list
    const char  *rca;   // root CA
    const char  *crt;   // client cert
    unsigned char type; // link_type
    union {
        const char  *key; // private key            --soft
        struct {
            const char    chn; // ssl channel       --hard
            unsigned char pub; // public key id     --hard
            unsigned char pri; // private key id    --hard
        };
    };
} inst_tlsd_t;

typedef enum {
    SOCK_APNID_PRIVATE = 0, /* private network */
    SOCK_APNID_PUBLIC,      /* public network  */
    SOCK_APNID_OTHER,
    SOCK_NET_TYPE_NUM,
}SOCK_NET_TYPE;
    
enum {
    SOCK_TYPE_UDP,
    SOCK_TYPE_TCP,
    SOCK_TYPE_SYNCTCP,
    SOCK_TYPE_TLS,
    SOCK_TYPE_TLS_ENG, // tls with openssl engine
};

enum {
    SOCK_STAT_CLOSED = 0,
    SOCK_STAT_OPENED,
    SOCK_STAT_INPROG,
};

#define SOCK_MAX_IFRNLEN 32  
typedef struct _inst_sock_t {
    const char  *name;
    const char  *file;
    const char  type; // TCP/UDP type
    //const char  bnb; // blocking or non-blocking
    const char  aid; // APN id
    inst_tlsd_t  *tdat; // TLS data
    lock_t      lock[1];
#define SOCK_MAX_URLLEN 256
    char        url[SOCK_MAX_URLLEN];
    int         port;
    uint64_t    chcktime;
    uint64_t    linktime;
    pthread_t   tid;
    int         stat;
    int         sockfd;
    void        *sync;
    void        *tls;
    #define SOCK_MAX_IFRNLEN 32    
    char        ifrn_name[SOCK_MAX_IFRNLEN];
} inst_sock_t;

#define MAKE_SOCK(_name, _type, _tdat, _aid) \
{\
    .name = "sock_" # _name,\
    .file = __FILE__,\
    .type = _type,\
    .tdat = _tdat,\
    .aid  = _aid,\
    .lock = {LOCK_INITIALIZER}\
}

#define DECLARE_SOCK(_name, _type, _tdat, _aid) \
inst_sock_t sock_ ## _name ## tbl[] ={ MAKE_SOCK(_name, _type, _tdat, _aid),}

#define EX_DECLARE_SOCK(_name) \
extern inst_sock_t sock_ ## _name ## tbl[];

#define SOCK(_name)   sock_ ## _name ## tbl
extern int sockcb_resigster(inst_sock_t *sockcbl, unsigned cbn);


// extern int sock_open(inst_sock_t *sock, const char *url, int port);
// extern int sock_close(inst_sock_t *sock);
// extern int sock_send(inst_sock_t *sock, uint8_t *buf, int len, void (*sync)(void));
// extern int sock_recv(inst_sock_t *sock, uint8_t *buf, int len);
// extern int sock_status(inst_sock_t *sock);
// extern int sock_check(inst_sock_t *sock);
// extern int sock_fd(inst_sock_t *sock);
// extern int sock_recv_check(inst_sock_t *sock);

#endif //end of if 0

#ifdef __cplusplus
}
#endif
#endif
