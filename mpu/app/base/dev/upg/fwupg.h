#ifndef _FWUPG_H

int fwupg_get_upst(void);
int fwupg_start_upgrade();
int fwupg_cmd_exec(const char *cmd, char *res_buf, int res_buf_len);
int fwupg_set_pac_path(const char *path);
int fwupg_get_active_bootimg(void);
int fwupg_canel_failed_stat(void);

#endif//_FWUPG_H
