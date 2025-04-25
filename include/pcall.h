#ifndef __PCALL_H__
#define __PCALL_H__
#include <stdarg.h>

typedef struct {
    char type;
    short size;
} arg_t;

extern int calc_argv(const char *argl, arg_t *argv, unsigned maxn);
extern unsigned calc_buff(va_list varg, arg_t *argv, unsigned argc);
extern void pull_varg(va_list varg, unsigned *buff, arg_t *argv, unsigned argc);
extern void push_varg(va_list varg, unsigned *buff, arg_t *argv, unsigned argc);

extern int make_argv(const char *argl, arg_t *argv, unsigned maxn);
extern unsigned call_func(void *func, arg_t *argv, unsigned argc, unsigned *ibuf, unsigned *obuf);


#endif
