#ifndef __GL20_REMOTE_DIAG_H__
#define __GL20_REMOTE_DIAG_H__



typedef struct 
{

    uint8_t enable;
} gl20_rmt_diag_t;

extern int gl20_remote_diag_init(void);
extern int gl20_remote_diag_report(gl20_t *gl20);
extern void gl20_remote_diag_rec_handle(char *sequenceId);


#endif






