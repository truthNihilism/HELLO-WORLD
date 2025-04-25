#ifndef __MCU_H__
#define __MCU_H__

extern unsigned mcu_update(const char *path);
extern unsigned mcu_reset(void);
extern unsigned mcu_chkupd(void);
extern int mcu_sysver(void);
extern int mcu_appver(char *buff, unsigned size);

#endif

