#ifndef __XPC_H__
#define __XPC_H__

#include "pcall.h"
/*

typedef struct {    
    const char *name;
    const char *file;
    const char *argl;
    void* func;
    arg_t argv[CFG_XPC_MAX_ARGC];
    unsigned short argc;
    unsigned short nsiz;
} xpc_t;


#define DECLARE_XPC(_name, _argl) \
static void xpc_ ## _name();\
LNKTBL_DECLARE_NODE(xpc_t, _name) = {\
    .name = # _name,\
    .file = __FILE__,\
    .nsiz = sizeof(# _name),\
    .argl = _argl,\
    .func = xpc_ ## _name,\
}
*/

extern unsigned xpc_call(const char *name, int *retv, const char *argl, ...)
__attribute__((format(printf,3,4)));

extern void XPCCALL_Thread_Create(void *(*func)(void *));

#endif


