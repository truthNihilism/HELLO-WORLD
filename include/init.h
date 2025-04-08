#ifndef __INIT_H__
#define __INIT_H__

#include <stdlib.h>

typedef struct {
    const char *name;
    int (*call)(void);
} init_t;

#define MAKE_INIT(_name) \
{\
    .name = "init_" # _name,\
    .call = init_ ## _name,\
}

#define DECLARE_INIT(_name) \
const init_t init_ ## _name ## tbl[] ={ MAKE_INIT(_name),}

#define EX_DECLARE_INIT(_name) \
extern const init_t init_ ## _name ## tbl[];

#define INIT_NODE(_name)   init_ ## _name ## tbl

extern int initcb_resigster(init_t *initcbl, unsigned cbn);

#define RES_WARN    "[" LOG_PURPLE "WARN" LOG_BLACK "] " 
#define RES_FAIL    "[" LOG_RED "FAIL" LOG_BLACK "] "
#define RES_OKAY    "[" LOG_GREEN " OK " LOG_BLACK "] "

extern void init(void);

#endif