#ifndef __TASK_H__
#define __TASK_H__

#include "shell.h"
#include "init.h"

#define TASK_TYPE_SINGLE      0
#define TASK_TYPE_EXTERN      1

typedef struct task{
    const char *name;
    unsigned type; 
    unsigned level;
    void (*proc)(void);
    const char *file;
    void *warg;
}task_t;

#define MAKE_TASK(_name, _type)  {\
    .name = # _name,\
    .type = _type, \
    .file = __FILE__,\
    .proc = task_ ## _name,\
}

#define DECLARE_TASK(_name, _type) \
task_t task_ ## _name ## tbl[] ={ MAKE_TASK(_name, _type),}

#define EX_DECLARE_TASK(_name) \
extern task_t task_ ## _name ## tbl[];

#define TASK_NODE(_name)   task_ ## _name ## tbl

extern const shcmd_t shcmd_tasktbl[];
extern const init_t  init_tasktbl[];

extern void* task_self(void);
extern void task_singlerun(void);
extern const char* task_name(void);
extern void task_sleep(unsigned time);
extern unsigned task_level(void);
extern int tasklog_set_lv(char* taskname,unsigned lv);

extern int task_push(task_t  *task_cbl, unsigned cbn);
extern int init_task(void);


#endif

