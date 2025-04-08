#include "task.h"
#include "systime.h"
#include "init.h"

#define  TASK_TICK      (200)

extern void sys_init(void);

int main(void)
{
    sys_init();
    while(1){
        task_singlerun();
        task_sleep(TASK_TICK);
    }
    return 0;
}

