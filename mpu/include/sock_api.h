#ifndef __SOCK_API_H__
#define __SOCK_API_H__

typedef enum
{
    SOCK_STAT_UNUSED,
    SOCK_STAT_CLOSED,
    SOCK_STAT_OPENED,
    SOCK_STAT_INPROG,
} sock_stat_t;

typedef enum
{
    SOCK_TYPE_INVAL,
    SOCK_TYPE_TCP,
    SOCK_TYPE_UDP,
    SOCK_TYPE_SYNCTCP,
    SOCK_TYPE_MAX,
} sock_type_t;

extern int socks_init(INIT_PHASE phase);
extern int socks_create(const char *name, int type);
extern int socks_delete(int sid);
extern int socks_open(int type, int sid, const char *url, uint16_t port);
extern int socks_listen_port(int sid, uint16_t port);
extern int socks_close(int sid);
extern int socks_send(int sid, uint8_t *buf, int len, void (*sync)(void));
extern int socks_recv(int sid, uint8_t *buf, int len);
extern  int socks_recv_check(void);
extern int socks_status(int sid);
extern int socks_error(int sid);
extern int socks_sync(int sid);
extern int socks_bufsz(int sid);
extern const char *socks_strstat(int stat);

extern int socks_reconnect_times(int sid);
extern int socks_reconnect_times_clear(int sid);
extern int can_sock_check(int sid);

#endif

