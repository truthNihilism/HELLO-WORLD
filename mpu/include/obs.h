
#ifndef __OBS_H__
#define __OBS_H__
int makeheaders(char * ak,char* sk,char* bucket,char* object,char* range,char* out_header);
int obs_make_auth(char *ak, char *sk, char *bucket, char *object, char *auth, char *outdate);

#endif
