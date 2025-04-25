#ifndef __APP_MEMM_H__
#define __APP_MEMM_H__


typedef enum _RESTART_REQ_TYPE_N
{
    RESTART_REQ_TYPE_L1 =  0x01,
    RESTART_REQ_TYPE_L2,
    RESTART_REQ_TYPE_L3,
} RESTART_REQ_TYPE_N;

typedef struct{
    unsigned int chk_intv;
    unsigned int app_grade1;
    unsigned int app_grade2;
    unsigned int sysfree_grade1;
    unsigned int sysfree_grade2;
}memcheck_param_t;

extern void memcheck_init(memcheck_param_t param);
extern int appmem_check(void);
extern int sysmem_check(void);
#endif
