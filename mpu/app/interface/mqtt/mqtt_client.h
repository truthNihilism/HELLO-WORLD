#ifndef __MQTT_CLIENT_H__
#define __MQTT_CLIENT_H__

#include "MQTTPacket.h"

#define MQTT_MAX_SENDLST    32
#define MQTT_MAX_BUFFSZ     2048
#define MQTT_MAX_CIDLEN     64
#define MQTT_MAX_USERLEN    128
#define MQTT_MAX_PSWDLEN    64
#define MQTT_MAX_TIMEOUT    5
#define MQTT_MAX_URLLEN     256

typedef struct
{
    uint8_t buf[MQTT_MAX_BUFFSZ];
    uint16_t packid;
    char *topic;
    uint8_t *data;
    int qos;
} mqtt_msg_t;


typedef struct
{
    uint16_t packid;
    uint64_t sendtime;
    list_t link;
} mqtt_sync_t;

typedef struct
{
    int sock;
    int net_type;
    int stat;
    int logid;
    char cid[MQTT_MAX_CIDLEN];
    char user[MQTT_MAX_USERLEN];
    char pswd[MQTT_MAX_PSWDLEN];
    char url[MQTT_MAX_URLLEN];
    uint16_t port;
    uint16_t atime;
    int cse;
    MQTTTransport trp;
    uint8_t buf[MQTT_MAX_BUFFSZ];
    int plen;
    mqtt_msg_t msg;
    int (*notifier)(void *, int, void *, void *);
    void *usrdata;
    uint64_t pingtime;
    uint64_t conntime;
    list_t freelst;
    list_t sendlst;
    mqtt_sync_t syncs[MQTT_MAX_SENDLST];
} mqtt_client_t;

enum
{
    MQTT_STAT_CLOSED,
    MQTT_STAT_NEWCONN,
    MQTT_STAT_WAITSOCK,
    MQTT_STAT_WAITTING,
    MQTT_STAT_OPENNED,
    MQTT_STAT_ERROR,
};

enum
{
    MQTT_EVENT_PUBDONE = 1,
    MQTT_EVENT_SUBDONE,
    MQTT_EVENT_UNSUBDONE,
    MQTT_EVENT_MESSAGE,
};

extern mqtt_client_t *mqtt_client_create(
    const char *name,
    int type,
    int (*notifier)(void *usrd, int evt, void *par1, void *par2),
    void *usrdata,
    int logid,
    int net_type);

extern void mqtt_client_delete(mqtt_client_t *mqc);

extern int mqtt_client_connect(
    mqtt_client_t *mqc,
    const char *url,
    uint16_t port,
    const char *cid,
    const char *user,
    const char *pswd,
    int atime,
    int cse);

extern int mqtt_client_publish(
    mqtt_client_t *mqc,
    char *topic,
    int dup,
    int qos,
    uint16_t packid,
    uint8_t *data,
    int len);

extern int mqtt_client_subscribe(
    mqtt_client_t *mqc,
    int cnt,
    uint16_t packid,
    char **topic,
    int *qos);

extern void mqtt_client_disconnect(mqtt_client_t *mqc);
extern int mqtt_client_status(mqtt_client_t *mqc);
#endif