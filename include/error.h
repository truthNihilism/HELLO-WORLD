#ifndef __ERROR_H__
#define __ERROR_H__

#include <errno.h>
#include <string.h>

#define E_XPC               0x100
#define E_RPC               0x200
#define E_STR(_e)           (     \
{                           \
    extern const char *__errstr[];   \
    unsigned _en = _e;  \
    char _eb[64];   \
    _en < E_XPC ?   \
    (unsigned *)strerror_r(_e, _eb, sizeof(_eb)) : (\
    _en < E_RPC ? (unsigned *)__errstr[_en - E_XPC] :\
    (unsigned *)strerror_r(_en - E_RPC, strcpy(_eb, "<R>") + 3, sizeof(_eb) - 3) - 3);  \
})

#define ERRSTR              (char *)E_STR(errno)

#endif
