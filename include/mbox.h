#ifndef __MBOX_H__
#define __MBOX_H__

extern int mbox_open(void);
extern int mbox_post(int mbox, const void *data, unsigned size, int time);
extern int mbox_wait(int mbox, void *buff, unsigned size, int time);

#endif

