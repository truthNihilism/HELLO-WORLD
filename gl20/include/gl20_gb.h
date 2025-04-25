#ifndef __GL20_GB_H__
#define __GL20_GB_H__




extern int gl20_gb_init(void);
extern int gl20_do_gb_report(gl20_t *gl20);
extern void gl20_gb_timeout_pack(void);
extern void gl20_gb_ack_pack(void);
#endif

