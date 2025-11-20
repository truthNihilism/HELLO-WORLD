#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/times.h>
#include "com_app_def.h"
#include "init.h"
#include "log.h"
#include "list.h"
#include "timer.h"
#include "sock_api.h"
#include "../support/protocol_038.h"

#include "mqtt_client.h"
#include "MQTTConnect.h"
#include "MQTTPublish.h"
#include "MQTTSubscribe.h"
#include "MQTTUnsubscribe.h"


static int mqtt_client_getfn(void *sck, uint8_t *buf, int len)
{
    static uint8_t rbuf[1024], *rp = rbuf, *wp = rbuf;
    int getlen = 0;
    mqtt_client_t *mqc = sck;

    while (len > 0)
    {
        int rlen;

        if (wp == rp)
        {
            rlen = sock_recv_ext(mqc->sock, rbuf, 1024);

            if (rlen > 0)
            {
                rp = rbuf;
                wp = rbuf + rlen;
            }
            else
            {
                break;
            }
        }

        rlen = len > (wp - rp) ? (wp - rp) : len;
        memcpy(buf, rp, rlen);
        rp  += rlen;
        buf += rlen;
        len -= rlen;
        getlen += rlen;
    }

    return getlen;
}

static int mqtt_client_send(mqtt_client_t *mqc)
{
    protocol_dump(mqc->logid, "MQTT", mqc->buf, mqc->plen, 1);

    if (sock_send_ext(mqc->sock, mqc->buf, mqc->plen, NULL) > 0)
    {
        mqc->pingtime = tm_get_time();
        return 0;
    }
    else
    {
        log_e(mqc->logid, "socket send error");
        mqc->stat = MQTT_STAT_ERROR;
        return -1;
    }
}

static int mqtt_client_recv(mqtt_client_t *mqc)
{
    int type = MQTTPacket_readnb(mqc->buf, sizeof(mqc->buf), &mqc->trp);

    if (type < 0)
    {
        log_e(mqc->logid, "socket receive error");
        mqc->stat = MQTT_STAT_ERROR;
    }
    else if (type > 0)
    {
        mqc->plen = mqc->trp.len;
        protocol_dump(mqc->logid, "MQTT", mqc->buf, mqc->plen, 0);
    }

    return type;
}

mqtt_client_t *mqtt_client_create(
    const char *name,
    int type,
    int (*notifier)(void *usrdata, int evt, void *par1, void *par2),
    void *usrdata,
    int logid,
    int net_type)
{
    mqtt_client_t *mqc = (mqtt_client_t *)calloc(1, sizeof(mqtt_client_t));

    if (mqc)
    {
        int i;

        mqc->stat = MQTT_STAT_CLOSED;
        mqc->notifier = notifier;
        mqc->usrdata = usrdata;
        mqc->logid = logid;
        mqc->trp.getfn = mqtt_client_getfn;
        mqc->trp.sck = mqc;
        mqc->trp.state = 0;
        mqc->net_type = net_type;
        
        list_init(&mqc->freelst);
        list_init(&mqc->sendlst);

        for (i = 0; i < MQTT_MAX_SENDLST; i++)
        {
            list_add_tail(&mqc->freelst, &mqc->syncs[i].link);
        }

        /* NM_PUBLIC_NET:apn2,setting according to actual use */
        if ((mqc->sock = sock_create(name, type)) < 0)
        {
            log_e(logid, "create socket fail");
            free(mqc);
            mqc = NULL;
        }
    }

    return mqc;
}

void mqtt_client_delete(mqtt_client_t *mqc)
{
    sock_delete(mqc->sock);
    free(mqc);
}

int mqtt_client_connect(mqtt_client_t *mqc, const char *url, uint16_t port,
                        const char *cid, const char *user, const char *pswd, int atime, int cse)
{
    int res = mqc->stat == MQTT_STAT_CLOSED ? -1 : 0;

    if (mqc->stat == MQTT_STAT_CLOSED)
    {
        if (strlen(url) >= sizeof(mqc->url))
        {
            log_e(mqc->logid, "URL name is too long(max %d)", sizeof(mqc->url) - 1);
        }
        else if (strlen(cid) >= sizeof(mqc->cid))
        {
            log_e(mqc->logid, "client ID is too long(max %d)", sizeof(mqc->cid) - 1);
        }
        else if (strlen(user) >= sizeof(mqc->user))
        {
            log_e(mqc->logid, "user name is too long(max %d)", sizeof(mqc->user) - 1);
        }
        else if (strlen(pswd) >= sizeof(mqc->pswd))
        {
            log_e(mqc->logid, "password is too long(max %d)", sizeof(mqc->pswd) - 1);
        }
        else if (atime > 65535)
        {
            log_e(mqc->logid, "keep alive time is too large(max 65535)");
        }
        else if ((res = sock_open_ext(mqc->net_type, mqc->sock, url, port)) != 0)
        {
            log_e(mqc->logid, "open socket fail");
        }
        else
        {
            strcpy(mqc->cid, cid);
            strcpy(mqc->user, user);
            strcpy(mqc->pswd, pswd);
            strcpy(mqc->url, url);
            mqc->port = port;
            mqc->atime = atime;
            mqc->cse = (cse != 0);

            while (!list_empty(&mqc->sendlst))
            {
                list_t *node = list_get_first(&mqc->sendlst);
                list_add_tail(&mqc->freelst, node);
            }

            mqc->stat = MQTT_STAT_NEWCONN;
        }
    }

    return res;
}

int mqtt_client_publish(mqtt_client_t *mqc, char *topic, int dup, int qos,
                        uint16_t packid, uint8_t *data, int len)
{
    MQTTString str = {topic, {0, NULL}};
    int res;

    if (qos > 0 && list_empty(&mqc->freelst))
    {
        log_e(mqc->logid, "send list if full for QoS = %d", qos);
        return -1;
    }

    mqc->plen = MQTTSerialize_publish(mqc->buf, sizeof(mqc->buf), dup, qos, 0, packid, str, data, len);

    if (mqc->plen == MQTTPACKET_BUFFER_TOO_SHORT)
    {
        log_e(mqc->logid, "publish length is overflow");
        return -1;
    }

    if ((res = mqtt_client_send(mqc)) == 0 && qos > 0)
    {
        list_t *node = list_get_first(&mqc->freelst);
        mqtt_sync_t *sync = list_entry(node, mqtt_sync_t, link);

        sync->packid = packid;
        sync->sendtime = tm_get_time();
        list_add_tail(&mqc->sendlst, node);
    }

    return res;
}

int mqtt_client_subscribe(mqtt_client_t *mqc, int cnt, uint16_t packid,
                          char **topic, int *qos)
{
    MQTTString str[32];
    int i, res;

    if (cnt > 32)
    {
        log_e(mqc->logid, "subscribe count is too large(max 32)");
        return -1;
    }

    for (i = 0; i < cnt; i++)
    {
        str[i].lenstring.data = NULL;
        str[i].lenstring.len = 0;
        str[i].cstring = topic[i];
    }

    if (list_empty(&mqc->freelst))
    {
        log_e(mqc->logid, "send list if full for subscribe");
        return -1;
    }

    mqc->plen = MQTTSerialize_subscribe(mqc->buf, sizeof(mqc->buf), 0, packid, cnt, str, qos);

    if (mqc->plen == MQTTPACKET_BUFFER_TOO_SHORT)
    {
        log_e(mqc->logid, "subscribe length is overflow");
        return -1;
    }

    if ((res = mqtt_client_send(mqc)) == 0)
    {
        list_t *node = list_get_first(&mqc->freelst);
        mqtt_sync_t *sync = list_entry(node, mqtt_sync_t, link);

        sync->packid = packid;
        sync->sendtime = tm_get_time();
        list_add_tail(&mqc->sendlst, node);
    }

    return res;
}

void mqtt_client_disconnect(mqtt_client_t *mqc)
{
    int len = MQTTSerialize_disconnect(mqc->buf, sizeof(mqc->buf));
    sock_send_ext(mqc->sock, mqc->buf, len, NULL);
    sock_close_ext(mqc->sock);
    mqc->stat = MQTT_STAT_CLOSED;
}

static int mqtt_client_notify(mqtt_client_t *mqc, int evt, void *p1, void *p2)
{
    int res = 0;

    if (mqc->notifier && (res = mqc->notifier(mqc->usrdata , evt, p1, p2)) != 0)
    {
        mqc->stat = MQTT_STAT_ERROR;
    }

    return res;
}
static int mqtt_client_handle_acknowledge(mqtt_client_t *mqc, int type)
{
    uint16_t packid = mqc->buf[2] * 256 + mqc->buf[3];
    list_t *node = NULL;

    list_for_each(node, &mqc->sendlst, next)
    {
        mqtt_sync_t *sync = list_entry(node, mqtt_sync_t, link);

        if (sync->packid == packid)
        {
            node = node->prev;
            list_delete(&sync->link);
            list_add_tail(&mqc->freelst, &sync->link);

            switch (type)
            {
                case PUBACK:
                case PUBCOMP:
                    return mqtt_client_notify(mqc, MQTT_EVENT_PUBDONE, &packid, NULL);

                case SUBACK:
                    return mqtt_client_notify(mqc, MQTT_EVENT_SUBDONE, &packid, mqc->buf + 4);

                case UNSUBACK:
                    return mqtt_client_notify(mqc, MQTT_EVENT_UNSUBDONE, &packid, NULL);
            }
        }
    }

    return 0;
}


static void mqtt_client_savemsg(mqtt_msg_t *msg, uint8_t *buf, int len)
{
    int tlen;

    memcpy(msg->buf, buf, len);
    buf = msg->buf + 1;

    while (*buf & 0x80)
    {
        buf++;
    }

    buf++;

    tlen = *buf++;
    tlen = tlen * 256 + *buf++;
    msg->topic = (char *)buf;
    buf += tlen;

    if ((msg->qos = (msg->buf[0] >> 1) & 3) > 0)
    {
        msg->packid = buf[0] * 256 + buf[1];
        buf[0] = 0;
        msg->data = buf + 2;
    }
    else
    {
        int topic_len = (char *)buf - msg->topic;

        msg->packid = 0;
        msg->data = buf;
        memcpy(msg->topic - 1, msg->topic, topic_len);
        msg->topic--;
        msg->topic[topic_len] = 0;
    }
}

static int mqtt_client_handle_publish(mqtt_client_t *mqc)
{
    int res = 0;

    mqtt_client_savemsg(&mqc->msg, mqc->buf, mqc->trp.len);

    switch (mqc->msg.qos)
    {
        case 1:
            mqc->plen = MQTTSerialize_puback(mqc->buf, sizeof(mqc->buf), mqc->msg.packid);
            res = mqtt_client_send(mqc);

        case 0:
            res = mqtt_client_notify(mqc, MQTT_EVENT_MESSAGE, mqc->msg.topic, mqc->msg.data);
            mqc->msg.topic = NULL;
            break;

        case 2:
            mqc->plen = MQTTSerialize_pubrec(mqc->buf, sizeof(mqc->buf), 0, mqc->msg.packid);
            res = mqtt_client_send(mqc);
            break;

        default:
            res = -1;
            mqc->stat = MQTT_STAT_ERROR;
    }

    return res;
}

static int mqtt_client_handle_publish2(mqtt_client_t *mqc, int type)
{
    uint16_t packid = mqc->buf[2] * 256 + mqc->buf[3];
    int res = 0;

    if (type == PUBREC)
    {
        mqc->plen = MQTTSerialize_pubrel(mqc->buf, sizeof(mqc->buf), 0, packid);
        return mqtt_client_send(mqc);
    }
    else if (type == PUBREL && mqc->msg.topic && mqc->msg.packid == packid)
    {
        mqc->plen = MQTTSerialize_pubcomp(mqc->buf, sizeof(mqc->buf), packid);
        res = mqtt_client_send(mqc);

        if (res == 0)
        {
            res = mqtt_client_notify(mqc, MQTT_EVENT_MESSAGE, mqc->msg.topic, mqc->msg.data);
            mqc->msg.topic = NULL;
        }
    }

    return res;
}


static int mqtt_client_send_connect(mqtt_client_t *mqc)
{
    MQTTPacket_connectData data = MQTTPacket_connectData_initializer;

    data.clientID.cstring = mqc->cid;
    data.username.cstring = mqc->user;
    data.password.cstring = mqc->pswd;
    data.keepAliveInterval = mqc->atime;
    data.cleansession = mqc->cse;

    mqc->conntime = tm_get_time();
    mqc->plen = MQTTSerialize_connect(mqc->buf, sizeof(mqc->buf), &data);
    return mqtt_client_send(mqc);
}

static int mqtt_client_send_ping(mqtt_client_t *mqc)
{
    mqc->plen = MQTTSerialize_pingreq(mqc->buf, sizeof(mqc->buf));
    return mqtt_client_send(mqc);
}

static int mqtt_client_timeout(mqtt_client_t *mqc)
{
    list_t *node = NULL;
    uint64_t time = tm_get_time();

    list_for_each(node, &mqc->sendlst, next)
    {
        mqtt_sync_t *sync = list_entry(node, mqtt_sync_t, link);

        if (time > sync->sendtime + MQTT_MAX_TIMEOUT * 1000)
        {
            log_e(mqc->logid, "wiatting for acknowledge timeout, packet id = %hu", sync->packid);
            mqc->stat = MQTT_STAT_ERROR;
            return -1;
        }
    }

    if (mqc->stat == MQTT_STAT_OPENNED &&
        time > mqc->pingtime + mqc->atime * 1000)
    {
        return mqtt_client_send_ping(mqc);
    }

    return 0;
}

int mqtt_client_status(mqtt_client_t *mqc)
{
    int tmp;

    switch (mqc->stat)
    {
        case MQTT_STAT_NEWCONN:
            tmp = sock_status_ext(mqc->sock);

            if (tmp == SOCK_STAT_OPENED)
            {
                mqc->stat = mqtt_client_send_connect(mqc) == 0 ?
                            MQTT_STAT_WAITTING : MQTT_STAT_ERROR;
            }
            else if (tmp == SOCK_STAT_CLOSED)
            {
                mqc->stat = MQTT_STAT_CLOSED;
            }

            break;

        case MQTT_STAT_WAITTING:
            if (mqtt_client_recv(mqc) == CONNACK)
            {
                mqc->stat = MQTT_STAT_OPENNED;
                mqc->pingtime = tm_get_time();
            }
            else if (tm_get_time() > mqc->conntime + mqc->atime * 1000)
            {
                mqc->stat = MQTT_STAT_ERROR;
            }

            break;

        case MQTT_STAT_OPENNED:
            switch ((tmp = mqtt_client_recv(mqc)))
            {
                case PUBACK:
                case PUBCOMP:
                case UNSUBACK:
                case SUBACK:
                    mqtt_client_handle_acknowledge(mqc, tmp);
                    break;

                case PUBREC:
                case PUBREL:
                    mqtt_client_handle_publish2(mqc, tmp);
                    break;

                case PUBLISH:
                    mqtt_client_handle_publish(mqc);
                    break;

                case PINGRESP:
                default:
                    break;
            }

            break;

        default:
            break;
    }

    if (mqc->stat == MQTT_STAT_OPENNED)
    {
        mqtt_client_timeout(mqc);
    }

    return mqc->stat;
}

