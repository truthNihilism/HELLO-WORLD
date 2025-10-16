#include "task.h"

EX_DECLARE_TASK(GL20);
EX_DECLARE_TASK(VEH_STATUS_MGR);
EX_DECLARE_TASK(CANCB);
// EX_DECLARE_TASK(REMOTE_DAIG);
EX_DECLARE_TASK(REM_DIAG_ODX);
EX_DECLARE_TASK(APPMEMM);
EX_DECLARE_TASK(PWDG);
EX_DECLARE_TASK(idps_server);
EX_DECLARE_TASK(ft_main);
EX_DECLARE_TASK(WDGFEED);
EX_DECLARE_TASK(FOTA);
#ifdef FOTON_GB32960_INSPECTION
EX_DECLARE_TASK(GB);
#endif

static int init_tasktable(void)
{
    task_push((task_t *)TASK_NODE(CANCB),1);
    //task_push((task_t *)TASK_NODE(ft_main),1);
    //task_push((task_t *)TASK_NODE(GL20),1);
    //task_push((task_t *)TASK_NODE(VEH_STATUS_MGR),1);
    // task_push((task_t *)TASK_NODE(REMOTE_DAIG),1);
    //task_push((task_t *)TASK_NODE(REM_DIAG_ODX),1);
    task_push((task_t *)TASK_NODE(APPMEMM),1);
    task_push((task_t *)TASK_NODE(PWDG),1);
    task_push((task_t *)TASK_NODE(WDGFEED),1);
    //task_push((task_t *)TASK_NODE(idps_server),1);
    task_push((task_t *)TASK_NODE(FOTA),1);
#ifdef FOTON_GB32960_INSPECTION
    task_push((task_t *)TASK_NODE(GB),1);
#endif
    return 0;
}

DECLARE_INIT(tasktable);