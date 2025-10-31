#ifndef __SHELL_H__
#define __SHELL_H__

#include "init.h"

typedef int (*hander_shell_fun)(unsigned int, const char **);

typedef struct
{
    const char *name;
    const char *file;
    const char *info;
    const char *help;
    int (*proc)(unsigned, const char**);
} shcmd_t;

#define MAKE_SHCMD(_name, _info, _help) {\
    .name = # _name,\
    .file = __FILE__,\
    .info = _info,\
    .help = _help,\
    .proc = shcmd_ ## _name,\
}

#define DECLARE_SHCMD(_name, _info, _help) \
const shcmd_t shcmd_ ## _name ## tbl[] ={ MAKE_SHCMD(_name, _info, _help),}

#define EX_DECLARE_SHCMD(_name) \
extern const shcmd_t shcmd_ ## _name ## tbl[];

#define SHCMD_NODE(_name)   shcmd_ ## _name ## tbl

#define __RSEQ_N()              1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0
#define __VA_NARG1_(_1,_2,_3,_4,_5,_6,_7,_8,_9,_10,_11,_12,_13,_14,_15,_16, N,...) N 
#define __VA_NARG2_(...)        __VA_NARG1_(__VA_ARGS__)
#define __VA_NARG__(...)        __VA_NARG2_(_0, ##__VA_ARGS__, __RSEQ_N()) 
#define __PRINT_0(_r)           sh_print("ERROR(0x%x)!\n", _r)
#define __PRINT_1(_r, ...) do\
{\
    sh_print("ERROR(0x%x): ", _r);\
    sh_print(__VA_ARGS__);\
} while (0)
#define __PRINT_(_t, _r, ...)   __PRINT_ ## _t(_r, ##__VA_ARGS__)
#define __PRINT(_t, _r, ...)    __PRINT_(_t, _r, ##__VA_ARGS__)

#define sh_leave(_r, ...) do\
{\
    int __r = _r;\
    if (__r) __PRINT(__VA_NARG__(__VA_ARGS__), __r, ##__VA_ARGS__);\
    else sh_print("OK!\n");\
    return __r;\
} while(0)    
#define PRTF(_fmt, _pva)            __attribute__((format(printf,_fmt,_pva)))
extern int  sh_execl(const char *line, char *obuf, unsigned size);
extern void sh_print(const char *fmt, ...) PRTF(1, 2);
extern int  init_shell(shcmd_t *list, int list_num);

extern int  sh_regcmd(shcmd_t *cmdl, unsigned cmdn);

extern const init_t init_shcmdtbl[];


#define G6_INSPECTION_CERT 1

#endif

