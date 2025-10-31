#include "init.h"
#include "task.h"
#include "shell.h"
#include "sock.h"
#include "param.h"
#include "stdio.h"
 
EX_DECLARE_PARAMCB(FOTA_GETPARM);
void paramcb_init(void)
{
    paramcb_resigster((paramcb_t*)PARAMCB_NODE(FOTA_GETPARM),1);
}


//EX_DECLARE_SOCK(GL20MQTT);
static void sockcb_init(void)
{
    //sockcb_resigster((inst_sock_t *)SOCK(GL20MQTT),1);
}

EX_DECLARE_INIT(candbccb);
EX_DECLARE_INIT(shcmd);
EX_DECLARE_INIT(GL20);
EX_DECLARE_INIT(cancb);
EX_DECLARE_INIT(ConfigCode);
EX_DECLARE_INIT(ICURL);
EX_DECLARE_INIT(REMOTE_DAIG);
EX_DECLARE_INIT(cantp);
EX_DECLARE_INIT(lifetime);
EX_DECLARE_INIT(PWDG);
EX_DECLARE_INIT(tasktable);
EX_DECLARE_INIT(ft_init);
#ifdef FOTON_GB32960_INSPECTION
EX_DECLARE_INIT(GB_DATA);
EX_DECLARE_INIT(GB);
#endif   

void sys_init(void)
{
    //sockcb_init();
    paramcb_init();

    printf(" [L5_STARTUP] sys_init in\n");
    initcb_resigster((init_t *)INIT_NODE(shcmd),1);
    initcb_resigster((init_t *)INIT_NODE(PWDG),1);
    initcb_resigster((init_t *)INIT_NODE(candbccb),1);
    initcb_resigster((init_t *)INIT_NODE(cancb),1);
    //initcb_resigster((init_t *)INIT_NODE(GL20),1);
    initcb_resigster((init_t *)INIT_NODE(ft_init),1);
    initcb_resigster((init_t *)INIT_NODE(ConfigCode),1);
    //initcb_resigster((init_t *)INIT_NODE(ICURL),1);
    //initcb_resigster((init_t *)INIT_NODE(REMOTE_DAIG),1);
    initcb_resigster((init_t *)INIT_NODE(cantp),1);
    //initcb_resigster((init_t *)INIT_NODE(lifetime),1);
#ifdef FOTON_GB32960_INSPECTION
    initcb_resigster((init_t *)INIT_NODE(GB_DATA),1);
    initcb_resigster((init_t *)INIT_NODE(GB),1);
#endif  
    /* 下面顺序不可改变 */
    initcb_resigster((init_t *)INIT_NODE(tasktable),1);
    initcb_resigster((init_t *)INIT_NODE(task),1);
    printf(" [L5_STARTUP] sys_init middle\n");
    init();
    printf(" [L5_STARTUP] sys_init out\n");
}



