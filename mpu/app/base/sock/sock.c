/*
********************************************************************************
file:         socket.c
description:  the source file of socket management
date:         2017/11/10
author        liuzhenrong
********************************************************************************
*/
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <linux/sockios.h>
#include <arpa/inet.h>
#include <netdb.h>
#include "init_038.h"
#include "log_038.h"
#include "timer.h"
#include "list_038.h"
#include "shell_api.h"
#include "sock_api.h"
#include "nm_api.h"
#include "openssl/x509.h"
#include "openssl/ssl.h"
#include "openssl/err.h"
#include "../../interface/pki/pki.h"
#include "file.h"
#ifdef FUNC_CAR_38
#include "uds_diag_op.h"
#include "ql_nslookup.h"
#endif

/* maximum socket can be openned */
#define SOCK_MAX_SOCKET     10
/* maximum sync-list length for sync-tcp socket */
#define SOCK_MAX_SYNC       40
/* muximum url length */
#define SOCK_MAX_URLLEN     256
/* send timeout value, in millisecond */
#define SOCK_SEND_TIMEOUT   3000
/* connect timeout value, in second */
#define SOCK_CONN_TIMEOUT   10

#define SOCK_ACK_TIMEOUT    15000

#define sock_lock(sock)     pthread_mutex_lock(&(sock)->mtx)
#define sock_trylock(sock)  pthread_mutex_trylock(&(sock)->mtx)
#define sock_unlock(sock)   pthread_mutex_unlock(&(sock)->mtx)

/* sync-list entity for sync-tcp socket */
typedef struct
{
    int len;
    void (*sync)(void);
    list_t link;
    list_t *owner;
} sync_t;

#define TLS_MAX_STRLEN      64

typedef struct _tls_t
{
    /* can't be cleaned up */
    char rca[TLS_MAX_STRLEN];   // rootCA path
    char crt[TLS_MAX_STRLEN];   // client cert path
    char key[TLS_MAX_STRLEN];   // client prikey path
	char crt_enc[TLS_MAX_STRLEN];
	char key_enc[TLS_MAX_STRLEN];
    signed char chn;            // (GDSE) logic channel
    unsigned char pub_kid;      // (GDSE) SSL applet pubkey id
    unsigned char pri_kid;      // (GDSE) SSL applet prikey id

    SSL_CTX *ctx;
    SSL *ssl;
} tls_t;

/* socket management entity */
typedef struct _sock_t
{
    /* can't be cleaned up attributes */
    const char *name;
    int  type;
    int  stat;
    int  apn_type;
    pthread_mutex_t mtx;
    uint64_t chcktime;
    uint64_t linktime;
    uint64_t sendtime;
    int connect_failtimes;//Liu Binkui added for GEELY

    /* can be cleaned up attributes */
    int  sockfd;
    char url[SOCK_MAX_URLLEN];
    int  port;
    int  sendsz;
    sync_t sync_mem[SOCK_MAX_SYNC];
    list_t sync_free;
    list_t sync_back;
    list_t sync_used;
    pthread_t tid;
    struct _sock_t *server;
    int clients;
	/* 0: apn1 ,1:apn2 */
	// NET_TYPE nm_type;

    tls_t tls;
} sock_t;

static sock_t sock_tbl[SOCK_MAX_SOCKET];
extern void nm_dial_get_pri_dns(char *dns);
extern void nm_dial_add_pri_route(char *ip);

extern int ft_pki_flag;

int sock_status(int sid)
{
    sock_t *sock = sock_tbl + sid;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);

    return sock->stat;
}

/**
    Liu Binkui ���ӣ�������ȡsocket����ʧ�ܴ���
*/
int sock_reconnect_times(int sid)
{
    int tmpint = 0;
    sock_t *sock = sock_tbl + sid;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);

    tmpint = sock->connect_failtimes;

    return tmpint;
}

/**
    Liu Binkui ���ӣ��������socket����ʧ�ܴ���
*/
int sock_reconnect_times_clear(int sid)
{
    sock_t *sock = sock_tbl + sid;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);

    sock_lock(sock);
    sock->connect_failtimes = 0;
    sock_unlock(sock);

    return 0;
}

#ifdef FUNC_CAR_38
// add pki 230608
extern int get_pki_enable();
int set_diag_way_auth_fault(int status)
{
    if( get_pki_enable() & 0x01 )
    {
        set_diag_two_way_auth_fault(status);
    }
    else
    {
        set_diag_one_way_auth_fault(status);

    }

    return 0;
}
//add pki end
#endif

int sock_error(int sid)
{
    sock_t *sock = sock_tbl + sid;
    int error = 0;
    socklen_t len = sizeof(error);

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);

    if (sock->stat == SOCK_STAT_UNUSED)
    {
        return -1;
    }

    if (getsockopt(sock->sockfd, SOL_SOCKET, SO_ERROR, &error, &len) != 0)
    {
        return -1;
    }

    return error;
}

int sock_sync(int sid)
{
    int unacksz;
    sock_t *sock = sock_tbl + sid;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);

    if (sock->stat != SOCK_STAT_OPENED)
    {
        log_e(LOG_SOCK, "error sock stat");
        return -1;
    }

    if (sock->type != SOCK_TYPE_SYNCTCP && sock->type != SOCK_TYPE_GMSSL_PEER && sock->type != SOCK_TYPE_TLS)
    {
        log_e(LOG_SOCK, "error sock type");
        return 0;
    }

    if (ioctl(sock->sockfd, SIOCOUTQ, &unacksz) < 0)
    {
        log_e(LOG_SOCK, "error sock ioctl");
        return -1;
    }

    if (!list_empty(&sock->sync_used))
    {
        sync_t *sync = list_entry(sock->sync_used.next, sync_t, link);

        if (sync->len <= sock->sendsz - unacksz)
        {
            sock->sendsz -= sync->len;
            list_delete(&sync->link);
            list_insert_before(sync->owner, &sync->link);

            if (sync->sync)
            {
                sync->sync();
            }
        }
    }

    return 0;
}

int sock_bufsz(int sid)
{
    sock_t *sock = sock_tbl + sid;
    int buffsz = 0, unacksz = 0;
    socklen_t len = sizeof(buffsz);

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);

    if (sock->stat != SOCK_STAT_OPENED)
    {
        return -1;
    }

    if (getsockopt(sock->sockfd, SOL_SOCKET, SO_SNDBUF, &buffsz, &len) < 0)
    {
        return -1;
    }

    if (ioctl(sock->sockfd, SIOCOUTQ, &unacksz) < 0)
    {
        return -1;
    }

    return buffsz - unacksz;
}

static int tls_send(SSL *ssl, uint8_t *buf, int len)
{
    int res, ret, count = 0;

    while (1)
    {
        res = SSL_write(ssl, buf + count, len - count);
        ret = SSL_get_error(ssl, res);
        if(ret == SSL_ERROR_NONE)
        {
            if(res > 0)
            {
                count += res;
                if (count >= len)
                {
                    break;
                }

                continue;
            }
        }
        else if (ret == SSL_ERROR_WANT_READ)
        {
            continue;
        }
        else
        {
            break;
        }
    }

    return count;
}

int sock_send(int sid, uint8_t *buf, int len, void (*sync)(void))
{
    int res, wrl = 0;
    sock_t *sock = sock_tbl + sid;
    uint64_t timeout = tm_get_time() + SOCK_SEND_TIMEOUT;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);
    assert(buf != NULL);

    if (sock->stat != SOCK_STAT_OPENED)
    {
        return -1;
    }

    if ( (sock->type == SOCK_TYPE_SYNCTCP || sock->type == SOCK_TYPE_GMSSL_PEER || sock->type == SOCK_TYPE_TLS) &&
        list_empty(&sock->sync_free) && (sync || list_empty(&sock->sync_back)))
    {
        log_e(LOG_SOCK, "sock ack timeout\n");
        return (tm_get_time() - sock->sendtime > SOCK_ACK_TIMEOUT) ? -1 : 0;
    }

    if (sock->tls.ssl)
    {
        //log_o(LOG_SOCK, "tls_send>>>\r\n");
        wrl = tls_send(sock->tls.ssl, buf, len);
        if ((0 == wrl) || (wrl != len))
        {
            return -1;
        }

        goto done;
    }
    else
    {
        while (len - wrl > 0 && tm_get_time() < timeout)
        {
        res = send(sock->sockfd, buf + wrl, len - wrl, MSG_DONTWAIT | MSG_NOSIGNAL);

        if (res <= 0)
        {
            if (errno != EINTR && errno != EAGAIN)
            {
                return -1;
            }
        }
        else
        {
            wrl += res;
        }
    }

    if (wrl != len)
    {
        return -1;
    }
    }
done:
    if (sock->type == SOCK_TYPE_SYNCTCP || sock->type == SOCK_TYPE_GMSSL_PEER || sock->type == SOCK_TYPE_TLS )
    {
        list_t *node = sync ? NULL : list_get_first(&sock->sync_back);

        if (node == NULL)
        {
            node = list_get_first(&sock->sync_free);
        }

        sock->sendsz += len;
        list_entry(node, sync_t, link)->len  = len;
        list_entry(node, sync_t, link)->sync = sync;
        list_insert_before(&sock->sync_used, node);
    }

//done:
    sock->sendtime = tm_get_time();
    return len;
}

int tls_recv(SSL *ssl, uint8_t *buf, int len)
{
    int res = -1;

    res = SSL_read(ssl, buf, len);
    if (res <= 0)
    {
        switch (SSL_get_error(ssl, res))
        {
            case SSL_ERROR_NONE:
            case SSL_ERROR_WANT_READ:
            case SSL_ERROR_WANT_WRITE:
                res = 0;
                break;
            default:
                res = -1;
                break;
        }
    }
	
    return res;
}

int sock_recv(int sid, uint8_t *buf, int len)
{
    int res = 0;
    sock_t *sock = sock_tbl + sid;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);
    assert(buf != NULL);

    if (sock->stat != SOCK_STAT_OPENED)
    {
        return -1;
    }
    if (sock->tls.ssl)
    {
        //log_o(LOG_SOCK, "tls_recv<<<<\r\n");
        return tls_recv(sock->tls.ssl, buf, len);
    }

    res = recv(sock->sockfd, buf, len, MSG_DONTWAIT | MSG_NOSIGNAL);

    if (res == 0)
    {
        res = -1;
    }
    else if (res < 0 && (errno == EINTR || errno == EAGAIN))
    {
        res = 0;
    }

    return res;
}

int sock_recv_check(void)
{
    int i, unread;

    for (i = 0; i < SOCK_MAX_SOCKET; i++)
    {
        if (sock_trylock(sock_tbl + i) != 0)
        {
            continue;
        }

        if (sock_tbl[i].stat == SOCK_STAT_OPENED &&
            ioctl(sock_tbl[i].sockfd, SIOCINQ, &unread) == 0 && unread > 0)
        {
            sock_unlock(sock_tbl + i);
            return i;
        }

        sock_unlock(sock_tbl + i);
    }

    return -1;
}


static int sock_resolve(const char *url, uint32_t *addr)
{
    struct hostent *he = gethostbyname(url);

    if (he == NULL || he->h_addrtype != AF_INET || he->h_length < sizeof(*addr))
    {
        return -1;
    }

    memcpy(addr, he->h_addr, sizeof(*addr));

    return 0;
}

#ifdef FUNC_CAR_38
/* yangchao add for private dns resolve */
static int sock_resolve_pridns(const char *url, uint32_t *addr)
{
    hostaddr_info_u tsp_ip;
	char dns_server_ip[80];
	char destIP[32] = {0};
	int i = 0;
	struct in_addr ipaddr;

	nm_dial_get_pri_dns(dns_server_ip);
	memset(&tsp_ip,0,sizeof(tsp_ip));
	if (inet_aton(url, &ipaddr) == 0) {
	    log_o(LOG_SOCK, "this url is domain");
    	QL_nslookup((char*)url,dns_server_ip,QUERY_IPV4_E,&tsp_ip);
    	if(tsp_ip.addr_cnt == 0)  //??????
    	{
    		log_e(LOG_SOCK,"QL_nslookup %s error\n",url);
    		return -1;
    	}

		for(i=0;i<tsp_ip.addr_cnt;i++)
    	{
    		if (inet_ntop(AF_INET, &tsp_ip.addr[i].s_addr, destIP, sizeof(destIP))) 
    		{
        		log_o(LOG_SOCK,"destIP = %s",destIP);
        		break;
    		}
        }
        memcpy(addr, &tsp_ip.addr[i].s_addr, sizeof(*addr));		    
	}
	else {
        log_o(LOG_SOCK, "this url is ip address");
		if (!inet_ntop(AF_INET, &ipaddr.s_addr, destIP, sizeof(destIP))) 
		{
    		log_e(LOG_SOCK,"inet_ntop %s error\n",url);
    		return -1;
		}
		log_o(LOG_SOCK,"destIP = %s",destIP);
	    memcpy(addr, &ipaddr.s_addr, sizeof(*addr));
	}
	
    nm_dial_add_pri_route(destIP);
    return 0;
}
#endif

/* yangchao add for set network resolve dns*/
int dns_resolve(const char *url, uint32_t *addr, NET_TYPE type)
{
    if (NM_PUBLIC_NET == type) 
    {
        log_i(LOG_SOCK, "public resolve dns");
        return sock_resolve(url, addr);
    }
    else if (NM_PRIVATE_NET == type) 
    {
        log_i(LOG_SOCK, "private resolve dns");
        #ifdef FUNC_CAR_38
        return sock_resolve_pridns(url, addr);
        #else
        return 0;
        #endif
    }
    else
    {
        log_e(LOG_SOCK, "the network type is invalid");
        return -1;
    }     
}

static int pass_cb(char* buf,int size,int rwflag,void* u)
{
    size_t len = 0;

	if(!u || strlen((char*)u) <=0)
		return 0;

	const char* pwd = (char*)u;
	char *pass = NULL;
	int plen = 0;

	if (0 == ioTSecuSrv_certPass(pwd,strlen(pwd),&pass,&plen)) 
	{
		printf("passwd: %s\r\n",pass);
	}
	else
	{
	    printf("szitrus_certPass test fail\n");
	    return 0;
	}
	len = plen;
	 memcpy(buf, pass, len);
	 ioTSecuSrv_free(pass);

	 return len;
}

//Read private key file, pass_ Cb is a callback interface that calculates passwords
static int readSM2PrivateKey(EC_KEY** key,const char* path,const char* pwd)
{
	if(!path )
		return 1;

	FILE* fp = NULL;
	int ret = 0;

	fp=  fopen(path,"r");
	if(!fp){
		ret = 1;
		goto err;
	}

	if(!*key){
		*key = EC_KEY_new();
		if(!*key){
			ret = 1;
			goto err;
		}
	}
	*key = PEM_read_ECPrivateKey(fp,NULL,pass_cb,(void*)pwd);
	if(!*key){
		ret = 1;
	}
	fclose(fp);

	return ret;
err:
	if(fp){
		fclose(fp);
	}
	if(*key){
		EC_KEY_free(*key);
	}

	return ret;
}

int tls_ctx_init(tls_t *tls)
{
	SSL_CTX*        ctx;
	EVP_PKEY*       key;
	EC_KEY*         e_eckey;
	EVP_PKEY*       e_key;
	EC_KEY*         eckey;

	const SSL_METHOD    *meth;
	int ret;

	/*初始化*/
    #if 1
    OpenSSL_add_all_algorithms();
    ERR_load_ERR_strings();
    ERR_load_crypto_strings();
	/*为打印调试信息作准备*/
	//SSL_load_error_strings();   
    #else
      /*初�?��??/*/
    OpenSSL_add_ssl_algorithms(); 
    /*Prepare for printing debugging information*/
    SSL_load_error_strings();  
    #endif

	/*采用什么协议(SSLv2/SSLv3/TLSv1)在此指定*/
	meth = GMTLS_client_method();
    
	ctx = SSL_CTX_new (meth);                       
	if (ctx == NULL)
    {
        log_e(LOG_SOCK, "ssl ctx is null");
        return -1;
    }
	/*验证与否,�?否�?�验证�?��??/*/
	SSL_CTX_set_verify(ctx,SSL_VERIFY_PEER,NULL);   
	/*若验证对方,则放置CA证书*/
	SSL_CTX_load_verify_locations(ctx,tls->rca,NULL); 

	/*加载自己的证书*/  
	if (SSL_CTX_use_certificate_file(ctx, tls->crt, SSL_FILETYPE_PEM) <= 0) 
	{
		SSL_CTX_free(ctx);
		ERR_print_errors_fp(stderr);
		return(-2);
	}
    //私钥加密存储
	ret = readSM2PrivateKey(&eckey,tls->key,PRIVATE_PrePasswd);
	if(ret){
        printf("readSM2PrivateKey--fail\n");
		SSL_CTX_free(ctx);
		ERR_print_errors_fp(stderr);
		return(-4);
	}

	key = EVP_PKEY_new();
	if(!key){
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		//ERR_print_errors_fp(stderr);
        fprintf(stderr, "Error: EVP_PKEY_new : %s\n",strerror(errno));
		return(-5);
	}
	
	if (!EVP_PKEY_set1_EC_KEY(key, eckey)) {
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		EVP_PKEY_free(key);
		printf("EVP_PKEY_set1_EC_KEY Error, %s", ERR_error_string(ERR_get_error(), NULL));
		return(-6);
	}

	if (!SSL_CTX_use_PrivateKey(ctx, key)) {
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		EVP_PKEY_free(key);
		ERR_print_errors_fp(stderr);
		return(-7);
	}
	/*Load encryption certificate*/
    if (SSL_CTX_use_certificate_file(ctx, tls->crt_enc, SSL_FILETYPE_PEM) <= 0) 
    {
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		EVP_PKEY_free(key);
		ERR_print_errors_fp(stderr);
		return(-2);
    }
  
	ret = readSM2PrivateKey(&e_eckey,tls->key_enc,PRIVATE_PrePasswd);
	if(ret){
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		EVP_PKEY_free(key);
		ERR_print_errors_fp(stderr);
		return(-4);
	}
	e_key = EVP_PKEY_new();
	if(!e_key){
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		EC_KEY_free(e_eckey);
		EVP_PKEY_free(key);
		ERR_print_errors_fp(stderr);
		return(-5);
	}
	
	if (!EVP_PKEY_set1_EC_KEY(e_key, e_eckey)) {
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		EC_KEY_free(e_eckey);
		EVP_PKEY_free(e_key);
		EVP_PKEY_free(key);
		printf("EVP_PKEY_set1_EC_KEY Error, %s", ERR_error_string(ERR_get_error(), NULL));
		//goto err;
		return(-6);
	}

	if (!SSL_CTX_use_PrivateKey(ctx, e_key)) {
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		EC_KEY_free(e_eckey);
		EVP_PKEY_free(e_key);
		EVP_PKEY_free(key);
		ERR_print_errors_fp(stderr);
		return(-7);
	}

	/*After calling the above two functions, verify whether your certificate matches the private key*/
	if (!SSL_CTX_check_private_key(ctx)) 
	{
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		EC_KEY_free(e_eckey);
		EVP_PKEY_free(e_key);
		EVP_PKEY_free(key);
		printf("Private key does not match the certificate public key\n");
		return(-8);
	} 

	if(!SSL_CTX_set_cipher_list(ctx,"ALL:!ADH:RC4+RSA:+SSLv2:@STRENGTH")){
		SSL_CTX_free(ctx);
		EC_KEY_free(eckey);
		EC_KEY_free(e_eckey);
		EVP_PKEY_free(e_key);
		EVP_PKEY_free(key);
		printf("Private key does not match the certificate public key\n");
		return(-9);
	}

	EC_KEY_free(eckey);
	EC_KEY_free(e_eckey);
	EVP_PKEY_free(e_key);
	EVP_PKEY_free(key);

	tls->ctx = ctx;
  	return 0;
}

void tls_ctx_free(tls_t *tls)
{
    SSL_CTX_free(tls->ctx);
    SSL_free(tls->ssl);
    tls->ctx = NULL;
}

int sock_tls_open(sock_t *sock)
{
   tls_t *tls = &sock->tls;
   return tls_ctx_init(tls);
}


int tls_show_peer_info(SSL *ssl)
{
    int ret = 0;
    X509 *server_cert;
    char *str;

    log_o(LOG_SOCK, "Client Version: %s", SSL_get_version(ssl));
    //log_o(LOG_SOCK, "Using cipher: %s", SSL_get_cipher(ssl));
    
    /* Get server's certificate */
    server_cert = SSL_get_peer_certificate(ssl);

    if (!server_cert)
    {
        log_e(LOG_SOCK, "Get Server certificate faild.");
        return -1;
    }
    
    log_o(LOG_SOCK, "Server certificate:");

    str = X509_NAME_oneline(X509_get_subject_name(server_cert), 0, 0);
    if (!str)
    {
        log_e(LOG_SOCK, "Get Server certificate subject name faild.");
        ret = -1;
        goto done;
    }
    
    log_o(LOG_SOCK, "\t subject: %s", str);
    OPENSSL_free(str);

    str = X509_NAME_oneline(X509_get_issuer_name(server_cert), 0, 0);
    if (!str)
    {
        log_e(LOG_SOCK, "Get Server certificate issuer name faild.");
        ret = -1;
        goto done;
    }

    log_o(LOG_SOCK, "\t issuer: %s", str);
    OPENSSL_free(str);
	
    ret = 0;

done:
    X509_free(server_cert);

    return ret;
}

int sock_tls_conn(tls_t *tls, int fd)
{
    SSL *ssl;
    int res, ret, counter = 0;
    
    if ((ssl = SSL_new(tls->ctx)) == NULL)
    {
        return -1;
    }

    SSL_set_fd(ssl, fd);
    
#ifdef SOCK_BLOCKING
    if ((res = SSL_connect(ssl)) <= 0)
    {
        log_e(LOG_SOCK, "socket(%s) connect with SSL fail: %s | %s", ERR_reason_error_string(SSL_get_error(ssl, res)),strerror(errno));
        //log_e(LOG_FOTON,"%s",strerror(errno));
        SSL_free(ssl);
        return -1;
    }
#else
    SSL_set_connect_state(ssl); // client

    counter = 100; // 10S
    while (--counter > 0)
    {
        res = SSL_connect(ssl);
        if (res < 0)
        {
            ret = SSL_get_error(ssl, res);
            log_e(LOG_SOCK, "socket connect with SSL fail: %s,ret=%d", ERR_reason_error_string(ret),ret);
            log_e(LOG_FOTON,"%s",strerror(errno));
            if ((ret == SSL_ERROR_WANT_WRITE) || (ret == SSL_ERROR_WANT_READ))
            {
                usleep(100000);
                continue;
            }
            else
            {
                log_e(LOG_SOCK, "connect SSL failed. res 0x%x",res);
                log_e(LOG_FOTON,"%s",strerror(errno));
                SSL_free(ssl);
                return -1;
            }

        }
        else
        {
            log_e(LOG_SOCK, "connect SSL success.");
            break;
        }
    }
#endif   
    if (counter == 0)
    {
        log_e(LOG_SOCK, "connect SSL failed.");
        log_e(LOG_FOTON,"%s",strerror(errno));
        SSL_free(ssl);
        return -1;
    }

    tls->ssl = ssl;
    return 0;
}

static void *sock_finish(sock_t *sock, int fd, int stat, struct addrinfo *aip)
{
    sock_lock(sock);
    
    if (aip)
        freeaddrinfo(aip);

    
    if (stat == SOCK_STAT_OPENED)
    {
        if (sock->tls.ctx)
        {
            stat = SOCK_STAT_INPROG;

            if (sock_tls_conn(&sock->tls, fd) < 0)
            {
                stat = SOCK_STAT_CLOSED;
                close(fd);
                #ifdef FUNC_CAR_38
                set_diag_way_auth_fault(1);//add pki 230608
                #endif
                tls_ctx_free(&sock->tls);
            }
            else
            {
                tls_show_peer_info(sock->tls.ssl);
                #ifdef FUNC_CAR_38
                set_diag_way_auth_fault(0);//add pki 230608
                #endif
                stat = SOCK_STAT_OPENED;                
            }
        }
        sock->chcktime = tm_get_time();
        sock->sendtime = 0;
        sock->sockfd = fd;
        sock->connect_failtimes = 0;//Liu Binkui added for geely
    }
    else 
    {
        if (fd > 0)
        {
            close(fd);
            sock->sockfd = -1;
        }
        
        if (sock->tls.ctx)
        {
            tls_ctx_free(&sock->tls);
        }
    }

    if (stat == SOCK_STAT_CLOSED)
    {
        sock->connect_failtimes++;//Liu Binkui added for geely
    }

    sock->stat = stat;
    sock->tid = 0;
    sock_unlock(sock);
    return NULL;
}

int tbox_hu_create_tcp_socket(int sid,int max_hu_client,int port)
{
    sock_t* sock;
    struct sockaddr_in serv_addr;
    socklen_t serv_addr_len = 0;
    sock = sock_tbl + sid;

    memset(&serv_addr, 0, sizeof(serv_addr));

    sock->sockfd = socket(AF_INET, SOCK_STREAM, 0);

    if (sock->sockfd < 0)
    {
        log_e(LOG_SOCK, "Fail to socket,error:%s", strerror(errno));
        return -1;
    }

    bzero(&serv_addr, sizeof(serv_addr)); 
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    serv_addr.sin_addr.s_addr = INADDR_ANY;

    unsigned int value = 1;

    if (setsockopt(sock->sockfd, SOL_SOCKET, SO_REUSEADDR|SO_REUSEPORT,(void *)&value, sizeof(value)) < 0)
    {
        log_e(LOG_SOCK, "Fail to setsockop, terror:%s", strerror(errno));
        sock_finish(sock, sock->sockfd, SOCK_STAT_CLOSED,0);
		return -3;
    }

    serv_addr_len = sizeof(serv_addr);

    if (bind(sock->sockfd, (struct sockaddr *)&serv_addr, serv_addr_len) < 0)
    {
        log_e(LOG_SOCK, "Fail to bind,error:%s", strerror(errno));
        sock_finish(sock, sock->sockfd, SOCK_STAT_CLOSED,0);
		return -4;
    }

    if (listen(sock->sockfd, max_hu_client) < 0)
    {
        log_e(LOG_SOCK, "Fail to listen,error:%s", strerror(errno));
        sock_finish(sock, sock->sockfd, SOCK_STAT_CLOSED,0);
		return -5;
    }

    int flags = fcntl(sock->sockfd, F_GETFL, 0);  
    fcntl(sock->sockfd, F_SETFL, flags | O_NONBLOCK);

    log_o(LOG_SOCK, "hu module create server socket success");

    return sock->sockfd;
}

int tbox_hu_finish_socket(int sid,int socket)
{
	sock_t* sock;
	sock = sock_tbl + sid;
	sock->sockfd = socket;
	sock->chcktime = tm_get_time();
    sock->sendtime = 0;
	sock->connect_failtimes = 0;
	sock->server = NULL;
	sock->stat = SOCK_STAT_OPENED;
	return 0;
}

#if 1
int sock_tls_set_path(sock_t *sock, const char *ca_file, 
            const char *cert_file, const char *key_file, 
            const char *cert_file_enc, const char *key_file_enc,
            int ssl_chn, unsigned char pub_kid, unsigned char pri_kid)
{
    if (!file_exists(ca_file) || !file_exists(cert_file) 
        || !file_exists(key_file))
    {
        log_e(LOG_SOCK, "tls cert file missing ");
        return -1;
    }

    switch(sock->type)
    {
        case SOCK_TYPE_GMSSL_PEER:
            if (!file_exists(CLIENT_CER_ENC_PATH)||!file_exists(CLIENT_CERKEY_ENC_PATH)){
                log_e(LOG_SOCK, "gmssl cert file missing");
                return -1;
            }
            strncpy(sock->tls.rca, ca_file, TLS_MAX_STRLEN - 1);
            sock->tls.rca[TLS_MAX_STRLEN - 1] = 0;
            strncpy(sock->tls.crt, cert_file, TLS_MAX_STRLEN - 1);
            sock->tls.crt[TLS_MAX_STRLEN - 1] = 0;
            strncpy(sock->tls.key, key_file, TLS_MAX_STRLEN - 1);
            sock->tls.key[TLS_MAX_STRLEN - 1] = 0;
            strncpy(sock->tls.crt_enc, cert_file_enc, TLS_MAX_STRLEN - 1);
            sock->tls.crt_enc[TLS_MAX_STRLEN - 1] = 0; 
            strncpy(sock->tls.key_enc, key_file_enc, TLS_MAX_STRLEN - 1);
            sock->tls.key_enc[TLS_MAX_STRLEN - 1] = 0; 
            break;

        case SOCK_TYPE_TLS:
            strncpy(sock->tls.rca, ca_file, TLS_MAX_STRLEN - 1);
            sock->tls.rca[TLS_MAX_STRLEN - 1] = 0;
            strncpy(sock->tls.crt, cert_file, TLS_MAX_STRLEN - 1);
            sock->tls.crt[TLS_MAX_STRLEN - 1] = 0;
            strncpy(sock->tls.key, key_file, TLS_MAX_STRLEN - 1);
            sock->tls.key[TLS_MAX_STRLEN - 1] = 0;
            break;
        default:
            log_e(LOG_SOCK, "socket(%s) type is not supported", sock->name);
            return -1;
    }

    sock->tls.chn = ssl_chn;
    sock->tls.pub_kid = pub_kid;
    sock->tls.pri_kid = pri_kid;

    return 0;
}

static void *sock_open_proc(sock_t *sock)
{
    int res, sockfd = -1;
    struct in_addr addr;
    struct addrinfo hints;
    struct addrinfo *aires = NULL, *airp = NULL;
    char portname[6];

    log_o(LOG_SOCK, "socket(%s) is starting to resolve url: \"%s\"", sock->name, sock->url);

    memset(&hints, 0, sizeof(struct addrinfo));
    hints.ai_family = AF_INET;
    hints.ai_socktype = sock->type == SOCK_TYPE_UDP ? SOCK_DGRAM : SOCK_STREAM;
    hints.ai_flags = 0;
    hints.ai_protocol = sock->type == SOCK_TYPE_UDP ? IPPROTO_UDP : IPPROTO_TCP;

    sprintf(portname, "%d", (uint16_t)(sock->port));
    res = getaddrinfo(sock->url, portname, &hints, &aires);
    if (res != 0)
    {
        log_e(LOG_SOCK, "socket(%s) resolve url fail", sock->name);
        return sock_finish(sock, -1, SOCK_STAT_CLOSED,aires);
    }

    airp = aires;
    addr.s_addr = ((struct sockaddr_in *)(airp->ai_addr))->sin_addr.s_addr;
    log_o(LOG_SOCK, "socket(%s) url resolved: %s", sock->name, inet_ntoa(addr));
    log_o(LOG_SOCK, "socket(%s) is starting to connect with: \"%s\":%u", sock->name, sock->url,sock->port);


    if ((sockfd = socket(airp->ai_family, airp->ai_socktype, airp->ai_protocol)) < 0)
    {
        log_e(LOG_SOCK, "socket(%s) create socket fail: %s", sock->name, strerror(errno));
        return sock_finish(sock, -1, SOCK_STAT_CLOSED,aires);
    }
    // if(ft_pki_flag){
    //     res = nm_set_net(sockfd, sock->apn_type);
    //     if( res != 0 )
    //     {
    //         log_e(LOG_SOCK, "res = %d,nm_set_net failed!!!", res);
    //         return sock_finish(sock, sockfd, SOCK_STAT_CLOSED,aires);
    //     }
    // }

#ifndef SOCK_BLOCKING
    fcntl(sockfd, F_SETFL, fcntl(sockfd, F_GETFL, 0) | O_NONBLOCK);
#endif

    res = connect(sockfd, airp->ai_addr, airp->ai_addrlen);
    if (res == 0)
    {
        log_o(LOG_SOCK, "socket(%s) %s : %d is connected", sock->name, sock->url,sock->port);
        return sock_finish(sock, sockfd, SOCK_STAT_OPENED,aires);
    }    

    if (errno == EINPROGRESS)
    {
        fd_set set;
        struct timeval tv;
        int error = 0;
        socklen_t errlen = sizeof(error);

        log_o(LOG_SOCK, "socket(%s) is waitting for connection", sock->name);

        FD_ZERO(&set);
        FD_SET(sockfd, &set);

        tv.tv_sec  = 10;
        tv.tv_usec = 0;

        switch (select(sockfd + 1, NULL, &set, NULL, &tv))
        {
        case -1:
            log_e(LOG_SOCK, "socket(%s) select fail: %s", sock->name, strerror(errno));
            break;

        case 0:
            log_e(LOG_SOCK, "socket(%s) select fail: time out", sock->name);
            break;

        default:
            if (!FD_ISSET(sockfd, &set))
            {
                log_e(LOG_SOCK, "socket(%s) select fail: socket not be set", sock->name);
            }
            else if (getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &error, &errlen) < 0)
            {
                log_e(LOG_SOCK, "socket(%s) getsockopt fail: %s", sock->name, strerror(errno));
            }
            else if (error)
            {
                log_e(LOG_SOCK, "socket(%s) connect fail: %s", sock->name, strerror(error));
            }
            else
            {
                log_i(LOG_SOCK, "socket(%s) is connected", sock->name);
                return sock_finish(sock, sockfd, SOCK_STAT_OPENED,aires);
            }

            break;
        }
    }
    else
    {
        log_e(LOG_SOCK, "socket(%s) connect fail: %s", sock->name, strerror(errno));
    }

    return sock_finish(sock, sockfd, SOCK_STAT_CLOSED,aires);
}

#else

static void *sock_open_proc(sock_t *sock)
{
    int res, sockfd;
    struct sockaddr_in addr;
    uint32_t s_addr;
    uint8_t *ip = (uint8_t *)&s_addr;

    log_i(LOG_SOCK, "socket(%s) is starting to resolve url: \"%s\"", sock->name, sock->url);

    if (sock_resolve(sock->url, &s_addr))
    {
        log_e(LOG_SOCK, "socket(%s) resolve url fail", sock->name);
        return sock_finish(sock, -1, SOCK_STAT_CLOSED);
    }

    log_i(LOG_SOCK, "socket(%s) url resolved: %u.%u.%u.%u", sock->name, ip[0], ip[1], ip[2], ip[3]);
    log_i(LOG_SOCK, "socket(%s) is starting to connect with: \"%s\":%u", sock->name, sock->url,sock->port);

    if ((sockfd = socket(AF_INET, sock->type == SOCK_TYPE_UDP ? SOCK_DGRAM : SOCK_STREAM, 0)) < 0)
    {
        log_e(LOG_SOCK, "socket(%s) create socket fail: %s", sock->name, strerror(errno));
        return sock_finish(sock, sockfd, SOCK_STAT_CLOSED);
    }

	res = nm_set_net(sockfd, sock->nm_type);

	if( res != 0 )
	{
		log_e(LOG_SOCK,"res = %d,nm_set_net failed!!!",res);
		return sock_finish(sock, sockfd, SOCK_STAT_CLOSED);
	}

    fcntl(sockfd, F_SETFL, fcntl(sockfd, F_GETFL, 0) | O_NONBLOCK);
    addr.sin_family = AF_INET;
    addr.sin_port   = htons((uint16_t)(sock->port));
    addr.sin_addr.s_addr = s_addr;

    res = connect(sockfd, (struct sockaddr *)&addr, sizeof(struct sockaddr));

    if (res == 0)
    {
        log_i(LOG_SOCK, "socket(%s) is connected", sock->name);
        return sock_finish(sock, sockfd, SOCK_STAT_OPENED);
    }

    if (errno == EINPROGRESS)
    {
        fd_set set;
        struct timeval tv;
        int error = 0;
        socklen_t errlen = sizeof(error);

        log_i(LOG_SOCK, "socket(%s) is waitting for connection", sock->name);

        FD_ZERO(&set);
        FD_SET(sockfd, &set);

        tv.tv_sec  = 10;
        tv.tv_usec = 0;

        switch (select(sockfd + 1, NULL, &set, NULL, &tv))
        {
            case -1:
                log_e(LOG_SOCK, "socket(%s) select fail: %s", sock->name, strerror(errno));
                break;

            case 0:
                log_e(LOG_SOCK, "socket(%s) select fail: time out", sock->name);
                break;

            default:
                if (!FD_ISSET(sockfd, &set))
                {
                    log_e(LOG_SOCK, "socket(%s) select fail: socket not be set", sock->name);
                }
                else if (getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &error, &errlen) < 0)
                {
                    log_e(LOG_SOCK, "socket(%s) getsockopt fail: %s", sock->name, strerror(errno));
                }
                else if (error)
                {
                    log_e(LOG_SOCK, "socket(%s) connect fail: %s", sock->name, strerror(error));
                }
                else
                {
                    log_i(LOG_SOCK, "socket(%s) is connected", sock->name);
                    return sock_finish(sock, sockfd, SOCK_STAT_OPENED);
                }

                break;
        }
    }
    else
    {
        log_e(LOG_SOCK, "socket(%s) connect fail: %s", sock->name, strerror(errno));
    }

    return sock_finish(sock, sockfd, SOCK_STAT_CLOSED);
}
#endif

static void sock_cleanup(sock_t *sock, const char *url, uint16_t port)
{
    strncpy(sock->url, url, SOCK_MAX_URLLEN - 1);
    sock->url[SOCK_MAX_URLLEN - 1] = 0;
    sock->port    = port;
    sock->tid     = 0;
    sock->server  = NULL;
    sock->clients = 0;
    sock->sockfd  = -1;

    tls_ctx_free(&sock->tls);


    if (sock->type == SOCK_TYPE_SYNCTCP || sock->type == SOCK_TYPE_GMSSL_PEER || sock->type == SOCK_TYPE_TLS )
    {
        int i, back;

        sock->sendsz = 0;
        list_init(&sock->sync_free);
        list_init(&sock->sync_back);
        list_init(&sock->sync_used);

        back = SOCK_MAX_SYNC / 10;

        for (i = 0; i < back; i++)
        {
            sock->sync_mem[i].owner = &sock->sync_back;
            list_insert_before(&sock->sync_back, &sock->sync_mem[i].link);
        }

        for (; i < SOCK_MAX_SYNC; i++)
        {
            sock->sync_mem[i].owner = &sock->sync_free;
            list_insert_before(&sock->sync_free, &sock->sync_mem[i].link);
        }
    }
}


static sock_t *sock_getsvr(uint16_t port, int type)
{
    int i;

    for (i = 0; i < SOCK_MAX_SOCKET; i++)
    {
        sock_lock(sock_tbl + i);

        if (sock_tbl[i].stat != SOCK_STAT_UNUSED &&
            sock_tbl[i].server == sock_tbl + i &&
            sock_tbl[i].port == port &&
            sock_tbl[i].type == type)
        {
            sock_tbl[i].clients++;
            sock_unlock(sock_tbl + i);
            log_i(LOG_SOCK, "server socket(@%hu) is found", port);
            return sock_tbl + i;
        }

        sock_unlock(sock_tbl + i);
    }

    for (i = 0; i < SOCK_MAX_SOCKET; i++)
    {
        sock_lock(sock_tbl + i);

        if (sock_tbl[i].stat == SOCK_STAT_UNUSED)
        {
            struct sockaddr_in addr;
            int opt = 1;
            int sockfd = socket(AF_INET, type == SOCK_TYPE_UDP ? SOCK_DGRAM : SOCK_STREAM, 0);

            if (sockfd < 0)
            {
                sock_unlock(sock_tbl + i);
                log_e(LOG_SOCK, "server socket(@%hu) create fail: %s", port, strerror(errno));
                return NULL;
            }

            addr.sin_family = AF_INET;
            addr.sin_port   = htons(port);
            addr.sin_addr.s_addr = htonl(INADDR_ANY);


            setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, (void *)&opt, sizeof(opt));

            if (bind(sockfd, (struct sockaddr *)&addr, sizeof(struct sockaddr)) < 0)
            {
                sock_unlock(sock_tbl + i);
                close(sockfd);
                log_e(LOG_SOCK, "server socket(@%hu) bind fail: %s", port, strerror(errno));
                return NULL;
            }

            sock_tbl[i].name = type == SOCK_TYPE_UDP ? "udp server" : "tcp server";
            sock_tbl[i].type = type;
            sock_tbl[i].stat = SOCK_STAT_OPENED;
            sock_tbl[i].linktime = 0;
            sock_tbl[i].chcktime = tm_get_time();
            sock_cleanup(sock_tbl + i, inet_ntoa(addr.sin_addr), port);

            sock_tbl[i].sockfd  = sockfd;
            sock_tbl[i].server  = sock_tbl + i;
            sock_tbl[i].clients = 1;
            sock_unlock(sock_tbl + i);
            log_i(LOG_SOCK, "server socket(@%hu) is created", port);
            return sock_tbl + i;
        }

        sock_unlock(sock_tbl + i);
    }

    return NULL;
}

static void sock_putsvr(sock_t *sock)
{
    sock_lock(sock);

    if (sock->stat != SOCK_STAT_UNUSED &&
        sock->server == sock && --sock->clients <= 0)
    {
        log_i(LOG_SOCK, "server socket(@%hu) is deleted", sock->port);

        if (sock->sockfd > 0)
        {
            close(sock->sockfd);
        }

        sock->stat = SOCK_STAT_UNUSED;
    }

    sock_unlock(sock);
}


int sock_create(const char *name, int type)
{
    int i;

    assert(type > 0 && type < SOCK_TYPE_MAX);

    for (i = 0; i < SOCK_MAX_SOCKET; i++)
    {
        if (sock_trylock(sock_tbl + i) != 0)
        {
            continue;
        }

        if (sock_tbl[i].stat == SOCK_STAT_UNUSED)
        {
            sock_tbl[i].tid    = 0;
            sock_tbl[i].name   = name ? name : "unnamed";
            sock_tbl[i].type   = type;
            sock_tbl[i].stat   = SOCK_STAT_CLOSED;
            sock_tbl[i].linktime = 0;

            log_i(LOG_SOCK, "socket(%s) is created", sock_tbl[i].name);
            sock_unlock(sock_tbl + i);
            return i;
        }

        sock_unlock(sock_tbl + i);
    }

    return -1;
}

int sock_delete(int sid)
{
    sock_t *sock = sock_tbl + sid;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);

    sock_lock(sock);

    if (sock->stat != SOCK_STAT_UNUSED && sock->server != sock)
    {
        if (sock->tid != 0)// && EBUSY == pthread_tryjoin_np(sock->tid, NULL))
        {
            pthread_cancel(sock->tid);
            sock->tid = 0;
            sleep(1);
        }

        if (sock->tls.ssl)
        {
            signal(SIGPIPE, SIG_IGN); // chenyin
            if (SSL_shutdown(sock->tls.ssl) >= 0)
            {
                SSL_shutdown(sock->tls.ssl);
            }
            signal(SIGPIPE, SIG_DFL);

            SSL_free(sock->tls.ssl);
            sock->tls.ssl = NULL;
        }

        if (sock->sockfd > 0)
        {
            close(sock->sockfd);
        }

        if (sock->server)
        {
            sock_putsvr(sock->server);
        }

        if (sock->tls.ctx)
        {
            tls_ctx_free(&sock->tls);
        }

        log_i(LOG_SOCK, "socket(%s) is deleted", sock->name);
        sock_tbl[sid].stat = SOCK_STAT_UNUSED;
    }

    sock_unlock(sock_tbl + sid);

    return 0;
}

static int sock_listen_on(sock_t *sock)
{
    int ret = -1;

    sock_lock(sock);

    if (sock->stat != SOCK_STAT_OPENED)
    {
        log_e(LOG_SOCK, "server socket(@%hu) is busy", sock->port);
    }
    else
    {
        sock->stat = SOCK_STAT_INPROG;
        sock_unlock(sock);

        if ((ret = listen(sock->sockfd, 1)) < 0)
        {
            log_e(LOG_SOCK, "server socket(@%hu) listen fail: %s", sock->port, strerror(errno));
        }

        sock_lock(sock);
        sock->stat = SOCK_STAT_OPENED;
    }

    sock_unlock(sock);
    return ret;
}

int sock_listen_port(int sid, uint16_t port)
{
    sock_t *sock = sock_tbl + sid, *server;
    int sockfd, type;
    struct sockaddr_in addr;
    socklen_t addrlen = sizeof(struct sockaddr_in);
    const char *name;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);

    sock_lock(sock);

    if (sock->stat == SOCK_STAT_UNUSED)
    {
        log_e(LOG_SOCK, "socket %d is not used", sid);
        sock_unlock(sock);
        return -1;
    }

    if (sock->stat != SOCK_STAT_CLOSED || sock->server == sock)
    {
        log_e(LOG_SOCK, "socket(%s) is busy", sock->name);
        sock_unlock(sock);
        return -1;
    }

    name = sock->name;
    type = sock->type;
    sock_unlock(sock);

    if ((server = sock_getsvr(port, type)) == NULL)
    {
        log_e(LOG_SOCK, "socket(%s) no server socket(@%hu)", name, port);
        return -1;
    }

    if (sock_listen_on(server) < 0)
    {
        log_e(LOG_SOCK, "socket(%s) listen server socket(@%hu) fail", name, port);
        sock_putsvr(server);
        return -1;
    }

    if ((sockfd = accept(server->sockfd, (struct sockaddr *)&addr, &addrlen)) < 0)
    {
        log_e(LOG_SOCK, "socket(%s) accept server socket(@%hu) fail: %s",
              name, port, strerror(errno));
        sock_putsvr(server);
        return -1;
    }

    sock_lock(sock);

    if (sock->stat != SOCK_STAT_CLOSED)
    {
        log_e(LOG_SOCK, "socket(%s) modified unexpectedly", name);
        close(sockfd);
        sock_putsvr(server);
        sock_unlock(sock);
        return -1;
    }

    sock_cleanup(sock, inet_ntoa(addr.sin_addr), ntohs(addr.sin_port));
    sock->sockfd = sockfd;
    sock->server = server;
    sock->chcktime = tm_get_time();
    sock->stat = SOCK_STAT_OPENED;
    log_i(LOG_SOCK, "socket(%s) is connected", sock->name);
    sock_unlock(sock);
    return 0;
}

int sock_open(int type, int sid, const char *url, uint16_t port)
{
    sock_t *sock = sock_tbl + sid;
    int ret = -1;
    int certStatus = 0;

    sock->apn_type = type;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);
    assert(url != NULL);

    sock_lock(sock);

    if (sock->stat == SOCK_STAT_UNUSED)
    {
        log_e(LOG_SOCK, "socket(id:%d) is not used", sid);
    }
    else if (sock->stat != SOCK_STAT_CLOSED)
    {
        log_e(LOG_SOCK, "socket(%s) has been connected or in progress", sock->name);
    }
    else
    {
        pthread_attr_t ta;

        sock_cleanup(sock, url, port);   
        switch(sock->type)
        {
            case SOCK_TYPE_SYNCTCP:
            {
                log_e(LOG_FOTON," non pki open");
                goto non_pki_open;
            }
            break;
            
            case SOCK_TYPE_TLS:
            case SOCK_TYPE_GMSSL_PEER:
                certStatus = ioTSecuSrv_certStatus();
            
                log_e(LOG_FOTON,"Start Of Certification, certStatus:%x type:%d pki=%d",certStatus,sock->type,ft_pki_flag);
                if(!ft_pki_flag){
                    break;
                }
                if (certStatus) //check cert file if ok
                {
                    log_e(LOG_SOCK, "cert file error %d",certStatus);
                    goto exit_sock_open;
                }
                if (0 == sock_tls_set_path(sock, CA_CERT_PATH, CLIENT_CERT_PATH, CLIENT_CER_KEY_PATH,CLIENT_CER_ENC_PATH,CLIENT_CERKEY_ENC_PATH, 0, 0, 0))
                {
                    log_o(LOG_SOCK, "set tsl path ok");
                    if (sock_tls_open(sock) < 0)
                    {
                        log_e(LOG_SOCK, "socket(%s) ssl open fail", sock->name);
                        #ifdef FUNC_CAR_38
                        set_diag_way_auth_fault(1);//add pki 230608
                        #endif
                        sock_finish(sock, -1, SOCK_STAT_CLOSED, 0);
                        goto exit_sock_open;
                    }
                    else
                    {
                        #ifdef FUNC_CAR_38
                        set_diag_way_auth_fault(0);//add pki 230608
                        #endif
                    }
                }
                else
                {
                    goto exit_sock_open;
                }
                    
                break;
            default:
                break;
        }

non_pki_open:
        pthread_attr_init(&ta);
        pthread_attr_setdetachstate(&ta, PTHREAD_CREATE_DETACHED);

        if (pthread_create(&sock_tbl[sid].tid, &ta, (void *)sock_open_proc, sock_tbl + sid) < 0)
        {
            sock->stat = SOCK_STAT_CLOSED;
            log_e(LOG_SOCK, "socket(%s) start handler fail: %s", sock->name, strerror(errno));
        }
        else
        {
            sock->stat = SOCK_STAT_INPROG;
            ret = 0;
        }
    }
exit_sock_open:
    sock_unlock(sock);
    return ret;
}

int sock_close(int sid)
{
    sock_t *sock = sock_tbl + sid;

    assert(sid >= 0 && sid < SOCK_MAX_SOCKET);

    sock_lock(sock);

    if (sock->stat == SOCK_STAT_OPENED && sock->server != sock)
    {
        if (sock->tid != 0)// && EBUSY == pthread_tryjoin_np(sock->tid, NULL))
        {
            pthread_cancel(sock->tid);
            sock->tid = 0;
            sleep(1);
        }

        if (sock->tls.ssl)
        {
            signal(SIGPIPE, SIG_IGN); // chenyin
            if (SSL_shutdown(sock->tls.ssl) >= 0)
            {
                SSL_shutdown(sock->tls.ssl);
            }
            signal(SIGPIPE, SIG_DFL);

            SSL_free(sock->tls.ssl);
            sock->tls.ssl = NULL;
        }

        close(sock->sockfd);

        if (sock->tls.ctx)
        {
            tls_ctx_free(&sock->tls);
        }

        sock->tid = 0;
        sock->linktime += tm_get_time() - sock->chcktime;
        sock->stat = SOCK_STAT_CLOSED;
        sock->sockfd = -1;

        if (sock->server)
        {
            sock_putsvr(sock->server);
            sock->server = NULL;
        }

        log_i(LOG_SOCK, "socket(%s) is closed", sock->name);
    }

    sock_unlock(sock);

    return 0;
}

const char *sock_strstat(int stat)
{
    static const char *strstat[] =
    {
        "unused",
        "closed",
        "openned",
        "in progress",
    };

    assert(stat >= 0 && stat <= 3);
    return strstat[stat];
}

static int sock_test(int argc, const char **argv)
{
    int i, port, cnt, level, type, sock, res;
	
	uint8_t test_buf[8192];
     

    if (argc != 4 || 1 != sscanf(argv[1], "%d", &port) ||
        1 != sscanf(argv[2], "%d", &type) || 1 != sscanf(argv[3], "%d", &cnt))
    {
        shellprintf(" usage: sock_test <url> <port> <type> <times>\r\n");
        return -1;
    }

    level = log_get_level(LOG_SOCK);
    log_set_level(LOG_SOCK, LOG_DEBUG);
    sock = sock_create("TEST", type ? SOCK_TYPE_TCP : SOCK_TYPE_UDP);

    for (i = 0; i < cnt; i++)
    {
        shellprintf("  socket test <%d/%d>: %s %s %d\r\n", i + 1, cnt, type ? "TCP" : "UDP",
                    argv[0], port);
        sock_open(NM_PUBLIC_NET, sock, argv[0], port);

        while (sock_status(sock) == SOCK_STAT_INPROG)
        {
            sleep(2);
        }

        if (sock_status(sock) == SOCK_STAT_OPENED)
        {
            shellprintf("  socket opened\r\n");

            while (1)
            {
                res = sock_recv(sock, test_buf, 1024);
                shellprintf("  >>>>>>recv l=%d, d=%.*s\n", res, res, test_buf);

                if (res > 0 && test_buf[0] == '9')
                {
                    shellprintf("  >>>>>>quit\n");
                    break;
                }

                sleep(3);
            }

            sock_close(sock);
        }
    }

    log_set_level(LOG_SOCK, level);
    sock_delete(sock);

    return 0;
}

static int sock_testtls(int argc, const char **argv)
{
    int i, port, cnt, level, type, sock, res;
	
	uint8_t test_buf[8192];
     

    if (argc != 4 || 1 != sscanf(argv[1], "%d", &port) ||
        1 != sscanf(argv[2], "%d", &type) || 1 != sscanf(argv[3], "%d", &cnt))
    {
        shellprintf(" usage: sock_test <url> <port> <type> <times>\r\n");
        return -1;
    }

    level = log_get_level(LOG_SOCK);
    log_set_level(LOG_SOCK, LOG_DEBUG);
    sock = sock_create("TEST", type ? SOCK_TYPE_GMSSL_PEER : SOCK_TYPE_TLS);

    for (i = 0; i < cnt; i++)
    {
        shellprintf("  socket test <%d/%d>: %s %s %d\r\n", i + 1, cnt, type ? "TCP" : "UDP",
                    argv[0], port);
        sock_open(NM_PUBLIC_NET, sock, argv[0], port);

        while (sock_status(sock) == SOCK_STAT_INPROG)
        {
            sleep(2);
        }

        if (sock_status(sock) == SOCK_STAT_OPENED)
        {
            shellprintf("  socket opened\r\n");
            const char* send_buf = "hello world!!!"; 
            res = sock_send(sock, (uint8_t*)send_buf, strlen(send_buf), NULL);
            shellprintf("  <<<>>>>>>>>>send l=%d, d=%.*s\n", res, res, send_buf);
            while (1)
            {
                res = sock_recv(sock, test_buf, 1024);
                shellprintf("  >>>>>>recv l=%d, d=%.*s\n", res, res, test_buf);

                if (res > 0 && test_buf[0] == '9')
                {
                    shellprintf("  >>>>>>quit\n");
                    break;
                }

                sleep(3);
            }

            sock_close(sock);
        }
    }

    log_set_level(LOG_SOCK, level);
    sock_delete(sock);

    return 0;
}


static int sock_list(int argc, const char **argv)
{
    int i;
    sock_t *sock;
    static const char *strtype[] =
    {
        "invalid",
        "tcp",
        "udp",
        "sync-tcp",
        "none"
    };


    shellprintf(" socket list\r\n");

    for (i = 0, sock = sock_tbl; i < SOCK_MAX_SOCKET; i++, sock++)
    {
        sock_lock(sock);
        shellprintf("  %02d, %s", i, sock_strstat(sock->stat));

        if (sock->stat != SOCK_STAT_UNUSED)
        {
            uint32_t percent;
            uint64_t time = tm_get_time();

            shellprintf(", %s, %s", sock->name, strtype[sock->type]);

            if (sock->stat != SOCK_STAT_CLOSED)
            {
                shellprintf(", %s : %u", sock->url, sock->port);
            }

            if (sock->server != sock)
            {
                if (sock->stat == SOCK_STAT_OPENED)
                {
                    sock->linktime += time - sock->chcktime;
                    sock->chcktime  = time;
                }

                percent = (sock->linktime * 10000 + time / 2) / time;
                shellprintf(", %llu/%llu, %u.%u%%", sock->linktime, time, percent / 100, percent % 100);
            }
        }

        sock_unlock(sock);
        shellprintf("\r\n");
    }

    return 0;
}

#ifdef FUNC_CAR_38
int sock_init(INIT_PHASE phase)
{
    int i, ret = 0;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
            for (i = 0; i < SOCK_MAX_SOCKET; i++)
            {
                sock_tbl[i].stat = SOCK_STAT_UNUSED;
                pthread_mutex_init(&sock_tbl[i].mtx, NULL);
            }

            break;

        case INIT_PHASE_OUTSIDE:

            ret |= shell_cmd_register_ex("sockls", "info", sock_list, "display socket list");
            ret |= shell_cmd_register_ex("socktst", NULL, sock_test, "test socket");
            ret |= shell_cmd_register_ex("socktsttls", NULL, sock_testtls, "test sockettls");
        default:
            break;
    }

    return ret;
}
#endif

int can_sock_check(int sid)
{
    sock_t *sock = sock_tbl + sid;
    int error = 0;
    socklen_t len = sizeof(error);

    if (getsockopt(sock->sockfd, SOL_SOCKET, SO_ERROR, &error, &len) != 0)
    {
        return -1;
    }

    return error;
}


static int shcmd_socklist(unsigned argc, const char **argv)
{
    int i;
    sock_t *sock;
    static const char *strtype[] =
    {
        "invalid",
        "tcp",
        "udp",
        "sync-tcp",
        "gmssl_peer",
        "gmssl_one",
        "tls"
        "none"
    };

    sh_print(" socket list\r\n");

    for (i = 0, sock = sock_tbl; i < SOCK_MAX_SOCKET; i++, sock++)
    {
        sock_lock(sock);
        sh_print("  %02d, %s", i, sock_strstat(sock->stat));

        if (sock->stat != SOCK_STAT_UNUSED)
        {
            uint32_t percent;
            uint64_t time = tm_get_time();

            sh_print(", %s, %s", sock->name, strtype[sock->type]);

            if (sock->stat != SOCK_STAT_CLOSED)
            {
                sh_print(", %s : %u", sock->url, sock->port);
            }

            if (sock->server != sock)
            {
                if (sock->stat == SOCK_STAT_OPENED)
                {
                    sock->linktime += time - sock->chcktime;
                    sock->chcktime  = time;
                }

                percent = (sock->linktime * 10000 + time / 2) / time;
                sh_print(", %llu/%llu, %u.%u%%", sock->linktime, time, percent / 100, percent % 100);
            }
        }

        sock_unlock(sock);
        sh_print("\r\n");
    }
	sh_leave(0);

    return 0; 
}
DECLARE_SHCMD(socklist, "get sock info", "Usage: socklist\n");