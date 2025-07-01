#include "foton_emergencyunlock.h"
#ifdef FUNC_CAR_38
#include "scom_msg_def.h"
#include "scom_tl.h"
#endif
#include "scom_api.h"
#include "math.h"

unsigned char lockcarstate = 0;
unsigned char bindstate = 0;
static uint8_t foton_eyunlockflag = 0;
static uint8_t foton_ey_timeout = 0;
static uint16_t passwd = 0;
static unsigned char foton_ON_status = 0;
static uint64_t foton_eyunlock_stamp = 0;
static uint16_t ey_running_time = 0;
static unsigned short ey_running_time_max = 12;
static uint8_t brake_value = 0;
static uint8_t acc_value = 0;

static uint8_t foton_eyunlock_cmd_flag = 0;
static uint8_t foton_emergency_unlock_stage = FOTON_EMERGENCY_UNLOCK_INIT;
static int passwd_stage = FOTON_INPUTPASSWD_INIT;

extern bool nm_diag_chk_ota_link(void);

extern int gb_get_accpad(double *data);

extern int gb_get_brkpad(double *data);

extern int gb_get_speed(double *data);

extern int gb_get_motor_speed(double *data);

extern unsigned long long get_on_changed_time(void);


/****Enter a random number to generate a password********/
static int foton_shell_creatpassword(int argc , const const char **argv)
{
    unsigned int random;
    if (argc != 1)
    {
        shellprintf(" usage:ftcreatpasswd <random>\r\n");
        return -1;
    }
sscanf(argv[0], "%u", &random);
foton_emergency_unlock_creatkey(random);
return 0;
}

static int foton_shell_setruntime(int argc , const const char **argv)
{
    unsigned int time;
    if (argc != 1)
    {
        shellprintf(" usage:ftcreatpasswd <random>\r\n");
        return -1;
    }
sscanf(argv[0], "%u", &time);
ey_running_time = (uint16_t)time;
if(cfg_set_para(CFG_ITEM_RUNNINGTIME, &ey_running_time, sizeof(ey_running_time)))
{
        log_e(LOG_FOTON,"Failed to write ey_running_time");
}
return 0;
}


/***************Issue emergency unlock*************************/
static int foton_shell_unlockcommand(int argc , const const char **argv)
{
    foton_eyunlock_cmd_flag = 1;
    foton_lc_spi_cmd cmd;
    cmd.msgid = 0x05;
    cmd._05_pfm_type = 1;  //下发请求解锁
    cmd._05_limit_max = 0xfffe;
    cmd._05_limit_type = 0;
    memset(cmd._05_flowid_time,0x00,6);
    cmd.usrlen = 11;   // 
    scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
    return 0;
}

/***************Issue emergency unlock*************************/
static int foton_shell_lockcommand(int argc , const const char **argv)
{
    foton_lc_spi_cmd cmd;
    cmd.msgid = 0x05;
    cmd._05_pfm_type = 0;  //下发请求锁车
    cmd._05_limit_max = 0;
    cmd._05_limit_type = 0;
    memset(cmd._05_flowid_time,0x00,6);
    cmd.usrlen = 11;   // 
    scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
    return 0;
}

/*******************Set lock state*********************/
static int foton_shell_setlockstate(int argc , const const char **argv)
{
    unsigned int state;
    uint8_t lockstate;
    if (argc != 1)
    {
        shellprintf(" usage:ftcreatpasswd <random>\r\n");
        return -1;
    }
    sscanf(argv[0], "%u", &state);
    lockstate = (uint8_t)state;
    if(cfg_set_para(CFG_ITEM_LOCKCARSTATU, &lockstate, sizeof(lockstate)))
    {
        log_e(LOG_FOTON,"Failed to write lockcarstate");
    }	
    return 0;
}

/*******************Set unlock flag*********************/
static int foton_shell_setunlockflag(int argc , const const char **argv)
{
    unsigned int state;
    if (argc != 1)
    {
        shellprintf(" usage:ftcreatpasswd <random>\r\n");
        return -1;
    }
    sscanf(argv[0], "%u", &state);
    foton_eyunlockflag = (uint8_t)state;
    if(cfg_set_para(CFG_ITEM_EYUNLOCKGLAG, &foton_eyunlockflag, sizeof(foton_eyunlockflag)))
    {
        log_e(LOG_FOTON,"Failed to write lockcarstate");
    }	
    return 0;
}

static int foton_shell_syncstatus(int argc , const const char **argv)
{
    foton_lc_sync_msg data;
    data.cmd.msgid = 0x01;
    data.cmd._F1_pfm_type = 2;
    data.cmd._F1_pfm_rst = 0;
    foton_emergency_unlock_datesync(&data);
    return 0;
}


static int foton_shell_setbrake(int argc , const const char **argv)
{
    unsigned int state;
    if (argc != 1)
    {
        shellprintf(" usage:ftcreatpasswd <random>\r\n");
        return -1;
    }
    sscanf(argv[0], "%u", &state);
    brake_value = (uint8_t)state;
    return 0;
}

static int foton_shell_setacc(int argc , const const char **argv)
{
    unsigned int state;
    if (argc != 1)
    {
        shellprintf(" usage:ftcreatpasswd <random>\r\n");
        return -1;
    }
    sscanf(argv[0], "%u", &state);
    acc_value = (uint8_t)state;


    return 0;
}

/**********Get IGN ON timestamp***************************/
unsigned long long foton_emergency_unlock_ontime(void)
{
#ifdef FUNC_CAR_38
    return get_on_changed_time();
#else
    return 0;
#endif
}

/******************Get IGN status***********************/
uint8_t foton_emergency_unlock_KL15signal(void)
{
    return  dev_get_KL15_signal();
}

/****************Get speed**************/
double foton_emergency_unlock_getspeed(void)
{
    double speed;
    if(gb_get_speed(&speed) != 0) //获取车速成功
    {
        speed = 0;
    }
    return  speed;
}

/************Get engine speed**************/
double foton_emergency_unlock_getRotate(void)
{
    double engin_speed ;
    if(gb_get_motor_speed(&engin_speed) != 0)
    {
        engin_speed = 0;
    }
    return  engin_speed;
}

/***************Get throttle opening*******************/
double foton_emergency_unlock_getaccelerator(void)
{
    double acc;
    if(gb_get_accpad(&acc) != 0)
    {
        acc = 0;
    }
    return  acc;
}

/****************Get brake signal*****************/
double foton_emergency_unlock_getbrake(void)
{
    double brake;
    if(gb_get_brkpad(&brake) != 0)
    {
        brake = 0;
    }
    return  brake;
}

int foton_emergency_unlock_brake(void)
{
    static uint8_t brake_last;
    uint8_t brake_current;
    brake_current = foton_emergency_unlock_getbrake();
    if((brake_last == 0) && (brake_current != 0))   //踩下 
    {
        brake_last = brake_current;   
        log_o(LOG_FOTON,"Brake pedal down");
    }
    else if((brake_current == 0) && (brake_last != 0)) //松开
    {
        brake_last = brake_current;
        log_o(LOG_FOTON,"Brake pedal up");
        return 1; 
    }
    return 0;
}

int foton_emergency_unlock_accelerator(void)
{
    static uint8_t acc_last;
    uint8_t acc_current;
    acc_current = foton_emergency_unlock_getaccelerator();
    if((acc_last == 0) && ((acc_current > 40) && (acc_current <= 100)))   //踩下 
    {
        acc_last = acc_current;
        log_o(LOG_FOTON,"Accelerator pedal down");
        
    }
    else if((acc_current == 0) && (acc_last > 40)) //松开
    {
        acc_last = acc_current;
        log_o(LOG_FOTON,"Accelerator pedal up");
        return 1;    
    }
    return 0;
}
uint16_t foton_get_flowid_id(void)
{
    static uint16_t cont = 0;
    if (cont++ > 0xffff)
    {
        cont = 0;
    }
    return cont;
}
/***********Check the scene***************/
int foton_emergency_unlock_checkscenes(ft_stat_t *state)
{
    int ret = 0;
    //上锁&&无网络&&不在紧急解锁状态下
    //log_o(LOG_FOTON,"lockcarstate = %d,state->network = %d,foton_eyunlockflag = %d",lockcarstate,state->network,foton_eyunlockflag);
    //if((lockcarstate == 1) && (state->network  == 0) && (foton_eyunlockflag == 0))  //判断是否满足紧急锁车的场景
    if((lockcarstate == 1) && (foton_eyunlockflag == 0))
    {
        ret = 1;
    }
    return ret;
}

static int brake_cnt = 0;
static int accel_cnt = 0;
static uint16_t password = 0;
static long long acc_time = 0;
static long long pirnt_time = 0;
static int acc_start_flag = 0;
static int acc_10_flag = 0; 

/**************input password***************/
int foton_emergency_unlock_inputpassword(uint16_t *data)
{
    int ret = 0; 
    
    switch(passwd_stage)
    {
        case FOTON_INPUTPASSWD_INIT:
        {
            if(foton_emergency_unlock_KL15signal() && foton_emergency_unlock_getspeed() == 0)
            {
                if(tm_get_time() - foton_emergency_unlock_ontime() < ONTIMEOUT)
                {
                    if(acc_start_flag == 0)  //在上电1分钟以内记录记录油门开度为40的时间戳
                    {
                        if(foton_emergency_unlock_getaccelerator() > 40)   //油门开度大于40
                        {
                            acc_time = tm_get_time();
                            acc_start_flag = 1;  //记录上电之后，油门开度达到40的时间戳，并置标志位
                            log_o(LOG_FOTON,"acc_start_flag == 1");
                        }
                        else
                        {
                            if(tm_get_time() - pirnt_time > 5000)
                            {
                                log_o(LOG_FOTON,"Throttle opening is less than 40");
                                pirnt_time = tm_get_time();
                            }
                        }
                    }
                    if(acc_start_flag == 1)   //开始检测油门开度达到40，并且持续10s
                    {
                        if(foton_emergency_unlock_getaccelerator() > 40)
                        {
                            if(tm_get_time() - acc_time > 10000)
                            {
                                acc_10_flag = 1; //油门开度已经持续10s，接下来检测是否松开
                                acc_start_flag = 0;
                                log_o(LOG_FOTON,"acc_10_flag == 1");
                            }
                        }
                        else   //如果油门开度40，没有持续10s，则不进入输入密状态
                        {
                            acc_start_flag = 0;
                            if(tm_get_time() - pirnt_time  > 5000)
                            {
                                log_o(LOG_FOTON,"Depressing the accelerator did not last for 10 seconds");
                                pirnt_time = tm_get_time();
                            }
                        }
                    }
                }
                else
                {	//上电一分钟之内没有检测到油门开度大于40，且持续10S
                    acc_start_flag = 0;
                    acc_10_flag = 0;
                    if(tm_get_time() - pirnt_time > 180000)   //每三分钟打印一次
                    {
                        log_o(LOG_FOTON,"Did not step on the accelerator within 1 minute, please re-power on and off to enter the password");
                        pirnt_time = tm_get_time();
                    }
                }
                if(acc_10_flag == 1)   
                {
                    if((foton_emergency_unlock_getaccelerator() == 0))
                    {	
                        brake_cnt = 0;
                        accel_cnt = 0;
                        password = 0;
                        acc_start_flag = 0;
                        acc_10_flag = 0;
                        log_o(LOG_FOTON,"Wait for user to enter password");
                        passwd_stage = FOTON_INPUTPASSWD_BRAKE;
                    }
                    else
                    {
                        if(tm_get_time() - pirnt_time > 5000)
                        {
                            log_o(LOG_FOTON,"Release the accelerator and brake");
                            pirnt_time = tm_get_time();
                        }
                    }
                }
            }
            else
            {
                //不满足ON档，速度为0，转速为0
                if(tm_get_time() - pirnt_time > 180000)
                {
                    log_o(LOG_FOTON,"foton_emergency_unlock_KL15signal() = %d",foton_emergency_unlock_KL15signal());
                    log_o(LOG_FOTON,"foton_emergency_unlock_getspeed() = %d",foton_emergency_unlock_getspeed());
                    log_o(LOG_FOTON,"foton_emergency_unlock_getRotate = %d",foton_emergency_unlock_getRotate());
                    pirnt_time = tm_get_time();
                }
            }
        }
        break;
        case FOTON_INPUTPASSWD_BRAKE:
        {
            if(foton_emergency_unlock_brake() == 1)  //记录刹车踩的次数
            {
                brake_cnt++;
                log_o(LOG_FOTON,"brake_cnt = %d ",brake_cnt);
            }
            if(foton_emergency_unlock_accelerator() == 1)
            {
                accel_cnt++;
                log_o(LOG_FOTON,"index = %d,value = %d",accel_cnt,brake_cnt);
                passwd_stage = FOTON_INPUTPASSWD_CONFIRM;
            }
            if(foton_emergency_unlock_getspeed() != 0)
            {

                log_o(LOG_FOTON,"Rotation speed or speed during password input");
                passwd_stage = FOTON_INPUTPASSWD_INIT;
            }
        }
        break;
        case FOTON_INPUTPASSWD_CONFIRM:
        {
            password += brake_cnt * (uint16_t)pow(10,(PASSWD_LENGTH - accel_cnt));
            brake_cnt = 0;
            passwd_stage = FOTON_INPUTPASSWD_BRAKE;
            if(accel_cnt == PASSWD_LENGTH)
            {
                *data = password ;
                log_o(LOG_FOTON,"Password entered by the driver %d",password);
                ret = FOTON_EMERGENCY_UNLOCK_FINISH;  //4位密码输入完成
                passwd_stage = FOTON_INPUTPASSWD_INIT;
                break;
            }
        }
        break;
        default:
        break;
    }
    return ret;
}


/**************Check password***************/
int foton_emergency_unlock_checkpassword(uint8_t *flag)
{
    int ret = 0;
    uint16_t temp_passwd = FOTON_EMERGENCY_UNLOCK_RUNNING;
    if(foton_emergency_unlock_inputpassword(&temp_passwd))
    {
        if(temp_passwd == passwd)   //用户输入密码正确
        {
            *flag = FOTON_EMERGENCY_UNLOCK_SUCCESS;
            ret = FOTON_EMERGENCY_UNLOCK_FINISH;
        }
        else  //用户输入密码错误
        {
            *flag = FOTON_EMERGENCY_UNLOCK_FAIL; 
            ret = FOTON_EMERGENCY_UNLOCK_FINISH;   
        }
    }
    return ret;
}

static uint8_t Rotat_speed_flag = 0;

void foton_emergency_unlock_runtime(void)
{
    
    if((foton_eyunlockflag == 1) && (foton_ey_timeout == 0))  //本地紧急已解锁并且运行时间没有到
    {
        if(foton_emergency_unlock_KL15signal() == 1)  //有转速
        {
            if(Rotat_speed_flag == 0)
            {  
                foton_eyunlock_stamp = tm_get_time(); //记录有转速时候的时间戳
                Rotat_speed_flag = 1; 
            }

            if(tm_get_time() - foton_eyunlock_stamp > 60000) 
            {	
                //时间每累计增加一分钟，保存一次
                ey_running_time +=(uint16_t) (tm_get_time() - foton_eyunlock_stamp)/60000; //单位分钟

                foton_eyunlock_stamp = tm_get_time();

                if(cfg_set_para(CFG_ITEM_RUNNINGTIME, &ey_running_time, sizeof(ey_running_time)))
                {
                    log_e(LOG_FOTON,"Failed to write ey_running_time");
                }
                log_e(LOG_FOTON,"ey_running_time -------------> %u",ey_running_time);
            }
            
            if(ey_running_time > ey_running_time_max * 60)  //紧急解锁失效
            {  
                log_o(LOG_FOTON,"The emergency unlocking transition has been running for %d hours",ey_running_time_max);
                foton_ey_timeout = 1;
                ey_running_time = 0;       //紧急解锁运行时间清0
                if(cfg_set_para(CFG_ITEM_RUNNINGTIME, &ey_running_time, sizeof(ey_running_time)))
                {
                    log_e(LOG_FOTON,"Failed to write ey_running_time");
                }

                foton_lc_spi_cmd cmd;
                cmd.msgid = 0x05;
                cmd._05_pfm_type = 0xF0;  //下发请求锁车
                cmd._05_limit_max = 0;
                cmd._05_limit_type = 0;
                memset(cmd._05_flowid_time,0x00,6);
                cmd.usrlen = 11;   // 
                scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
            }
        }
        else
        {
            Rotat_speed_flag = 0;
        
}	
    }
    
}


static int ft_emergency_lock_test(int argc , char* argv[])
{
    if(argc != 1)
    {
        shellprintf("parameter is 1/0,1 emergency lock 0 emergency unlock");
        return 0;
    }
    int para=0;
    sscanf(argv[0],"%d",&para);
    foton_lc_spi_cmd cmd;
    if(para == 1)
    {
        shellprintf("input: %d,emergency lock happen",para);
        foton_ey_timeout = 1;
        ey_running_time = 0;       //紧急解锁运行时间清0
        if(cfg_set_para(CFG_ITEM_RUNNINGTIME, &ey_running_time, sizeof(ey_running_time)))
        {
            log_e(LOG_FOTON,"Failed to write ey_running_time");
        }
        cmd.msgid = 0x05;
        cmd._05_pfm_type = 0xF0;  //下发请求锁车
        cmd._05_limit_max = 0;
        cmd._05_limit_type = 0;
        memset(cmd._05_flowid_time,0x00,6);
        cmd.usrlen = 11;   // 
        scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);

    }
    else if(para == 0)
    {
        shellprintf("input: %d,emergency unlock happen",para);

        cmd.msgid = 0x05;
        cmd._05_pfm_type = 0xF1;  //下发请求解锁
        cmd._05_limit_max = 0xfffe;
        cmd._05_limit_type = 0;
        memset(cmd._05_flowid_time,0x00,6);
        cmd.usrlen = 11;   // 
        scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
        foton_eyunlock_cmd_flag = 1;  //记录本地下发了紧急解锁的标志
        //foton_emergency_unlock_stage = FOTON_EMERGENCY_UNLOCK_WAITONCHANGE;
    }
    else
    {
        shellprintf("input %d,para default");
    }
    return 0;
}
/************emergency_unlock_main*****************/
void ft_emergency_unlock_main(ft_stat_t *state)
{
    unsigned char foton_powercurrent_status;
    static uint64_t on_time = 0;
    static unsigned char off_on_flag = 0;
    
    /***********************检测上下流程***************************/
    foton_powercurrent_status = foton_emergency_unlock_KL15signal();//获取状态
    if((foton_powercurrent_status == 1) && (foton_ON_status == 0))
    {	//重新上下电，重新走紧急解锁流程
        log_o(LOG_FOTON, "EMERGENCY_UNLOCK off->on status");
        foton_reset_lock_flag();
        foton_emergency_unlock_stage = FOTON_EMERGENCY_UNLOCK_INIT;
        passwd_stage = FOTON_INPUTPASSWD_INIT;
        acc_start_flag = 0;
        acc_10_flag = 0;
        Rotat_speed_flag = 0;
        foton_ON_status = foton_powercurrent_status ;
        on_time = tm_get_time();
        if(foton_ey_timeout == 1 || foton_eyunlock_cmd_flag == 1 )
        {
            off_on_flag = 1;
        }
    }
    else if((foton_powercurrent_status == 0) && (foton_ON_status == 1))
    {
        log_o(LOG_FOTON,"The vehicle has been powered off");
        foton_ON_status = foton_powercurrent_status ;
    }
    
    /**********下发紧急解锁或者主动上锁失败之后超时处理****************/
    if((foton_ON_status == 1)&&(off_on_flag == 1)) //如果在下发紧急解锁或者主动锁车的情况下，off->on 1分钟之后清除相应的标志位
    {
        if(tm_get_time() - on_time > 60000)
        {
            if(foton_ey_timeout == 1) //紧急解锁时间到，下发主动上锁指令
            {
                foton_eyunlockflag = 0;
                if(cfg_set_para(CFG_ITEM_EYUNLOCKGLAG, &foton_eyunlockflag, sizeof(foton_eyunlockflag)))
                {
                    log_e(LOG_FOTON,"Failed to write lockcarstate");
                }
            }
            
            if(foton_eyunlock_cmd_flag == 1) //下发了紧急解锁的标注
            {
                foton_eyunlock_cmd_flag = 0;
            }
            off_on_flag = 0;
        }
    }
    
    foton_emergency_unlock_runtime(); //计算紧急解锁时效
    
    switch(foton_emergency_unlock_stage)
    {
        case FOTON_EMERGENCY_UNLOCK_INIT:
        {
            log_o(LOG_FOTON,"FOTON_EMERGENCY_UNLOCK_INIT");
            foton_emergency_unlock_stage = FOTON_EMERGENCY_UNLOCK_CHECK;
        }
        break;
        case FOTON_EMERGENCY_UNLOCK_CHECK:    //是否满足紧急锁车的场景
        {
            if(tm_get_time() - on_time > 1000)
            {
                if(foton_emergency_unlock_checkscenes(state))
                {
                    log_o(LOG_FOTON,"FOTON_EMERGENCY_UNLOCK_CHECK");
                    foton_emergency_unlock_stage = FOTON_EMERGENCY_UNLOCK_WAITPASSWD;
                }
            }
        }
        break;
        case FOTON_EMERGENCY_UNLOCK_WAITPASSWD:  //等待用户输入密码
        {
            uint8_t success_flag = 0;
            if(foton_emergency_unlock_checkpassword(&success_flag))
            {
                if(success_flag == FOTON_EMERGENCY_UNLOCK_SUCCESS)
                {
                    log_o(LOG_FOTON,"The user entered the password successfully");
                    //在002中标记置位
                    foton_emergency_unlock_stage = FOTON_EMERGENCY_UNLOCK_COMMAND;
                }
                else   //用户输入密码失败
                {
                    log_o(LOG_FOTON,"User failed to enter password!!!!!!");
                    foton_emergency_unlock_stage = FOTON_EMERGENCY_UNLOCK_WAITONCHANGE;
                }
            }	
        }
        break;
        case FOTON_EMERGENCY_UNLOCK_COMMAND:   //本地下发紧急解锁的命令
        {
            foton_lc_spi_cmd cmd;
            cmd.msgid = 0x05;
            cmd._05_pfm_type = 0xF1;  //下发请求解锁
            cmd._05_limit_max = 0xfffe;
            cmd._05_limit_type = 0;
            memset(cmd._05_flowid_time,0x00,6);
            cmd.usrlen = 11;   // 
            scom_tl_send_frame(SCOM_TL_CMD_LC_CMD, SCOM_TL_SINGLE_FRAME, 0, (unsigned char*) &cmd, 4 + cmd.usrlen);
            foton_eyunlock_cmd_flag = 1;  //记录本地下发了紧急解锁的标志
            foton_emergency_unlock_stage = FOTON_EMERGENCY_UNLOCK_WAITONCHANGE;
        }
        break;
        case FOTON_EMERGENCY_UNLOCK_WAITONCHANGE:
        {  //密码输入错误，跳到此处等待，等待下一个上电期待
            
        }
        break;
        default:
        break;
    }
}

int ft_emergency_unlock_init(int phase)
{
    int ret = 0;
    uint32_t cfglen;

    switch (phase)
    {
        case INIT_PHASE_INSIDE:
        break;
        case INIT_PHASE_RESTORE:
        break;
        case INIT_PHASE_OUTSIDE:
            cfglen = sizeof(lockcarstate);
            ret |= cfg_get_para(CFG_ITEM_LOCKCARSTATU, &lockcarstate, &cfglen);
            ret |= cfg_get_para(CFG_ITEM_EYUNLOCKGLAG, &foton_eyunlockflag, &cfglen);
            if(lockcarstate == 1) //已经锁车
            {
                cfglen = sizeof(passwd);
                ret |= cfg_get_para(CFG_ITEM_KEY, &passwd, &cfglen); //如果已经锁车获取密码
            }
            log_o(LOG_FOTON,"lockcarstate = %d",lockcarstate);
            if(foton_eyunlockflag == 1) //已经处于紧急解锁
            {
                cfglen = sizeof(ey_running_time);
                ret |= cfg_get_para(CFG_ITEM_RUNNINGTIME, &ey_running_time, &cfglen); //如果已经锁车获取密码
            }

            cfglen = 2;
    
            cfg_get_para(CFG_ITEM_EVENT_LCKTIME, &ey_running_time_max, &cfglen); 
            
            ret |= shell_cmd_register("ftcreatpasswd", foton_shell_creatpassword, "Generate password");
            ret |= shell_cmd_register("ftunlockcar", foton_shell_unlockcommand, "Emergency unlock");
            ret |= shell_cmd_register("ftlockcar", foton_shell_lockcommand, "lock after emergrny unlock");
            ret |= shell_cmd_register("ftsetlockstate", foton_shell_setlockstate, "Emergency lock state");
            ret |= shell_cmd_register("ftsyncstate", foton_shell_syncstatus, "sync lock state");
            ret |= shell_cmd_register("ftsetbarke", foton_shell_setbrake, "set brake");
            ret |= shell_cmd_register("ftsetacc", foton_shell_setacc, "set acc");
            ret |= shell_cmd_register("ftsetunlockflag", foton_shell_setunlockflag, "set unlock flag");
            ret |= shell_cmd_register("ftsetruntime", foton_shell_setruntime, "set run time yuzhi");
            ret |= shell_cmd_register("ftemtest", ft_emergency_lock_test, "set emergency 0 unlock/ 1 lock");
        break;
        default:
        break;
    }
    return ret;
}

void foton_emergency_unlock_creatkey(int data)
{
    
    uint32_t key;
    
    key = ((uint32_t)data * 71 + 2387) % 10000;  //取10进制后四位
    
    passwd = ( key/1000%5 ? key/1000%5 : 5 ) * 1000  +
                (key%1000/100%5 ? key%1000/100%5 : 5) * 100 +
                (key%100/10%5 ? key%100/10%5 : 5) * 10 +
                (key%10%5 ? key%10%5 : 5 ) ;
    
    log_o(LOG_FOTON,"Generated password : %d",passwd);
    
    if(cfg_set_para(CFG_ITEM_KEY, &passwd, sizeof(passwd)))
    {
        log_e(LOG_FOTON,"Failed to write password");
    }
}

void foton_emergency_unlock_datesync(foton_lc_sync_msg *data)
{
    if(data == NULL)
    {
        return;
    }
    switch(data->cmd.msgid)
    {
        case 0xF1:
        case 0xF4:
        {
            if((data->cmd._F1_pfm_type == 2 || data->cmd._F1_pfm_type == 5) && (data->cmd._F1_pfm_rst == 0))
            {
                //消息ID：0x01，操作类型：锁车/就地锁车，操作状态：成功
                log_o(LOG_FOTON,"MPU received the message of successful lock Emergency");
                lockcarstate = 1;
                if(cfg_set_para(CFG_ITEM_LOCKCARSTATU, &lockcarstate, sizeof(lockcarstate)))
                {
                    log_e(LOG_FOTON,"Failed to write lockcarstate");
                }

                foton_emergency_unlock_creatkey(data->flowid);//生成密码,上报平台 ？上报平台待确定
                
                foton_ey_timeout = 0;
        
                foton_eyunlockflag = 0;  //紧急解锁标志清0
                if(cfg_set_para(CFG_ITEM_EYUNLOCKGLAG, &foton_eyunlockflag, sizeof(foton_eyunlockflag)))
                {
                    log_e(LOG_FOTON,"Failed to write lockcarstate");
                }
                
                //已确定平台有窗口可以根据流水号算出密码
            }

            else if((data->cmd._F1_pfm_type == 3 || data->cmd._F1_pfm_type == 6)  \
            && (data->cmd._F1_pfm_rst == 0 ))
            {
                //解锁成功
                log_o(LOG_FOTON,"MPU received the message of successful unlock Emergency");
                foton_emergency_unlock_creatkey(foton_get_flowid_id());
                foton_set_flowid();
                lockcarstate = 0;
                if(cfg_set_para(CFG_ITEM_LOCKCARSTATU, &lockcarstate, sizeof(lockcarstate)))
                {
                    log_e(LOG_FOTON,"Failed to write lockcarstate");
                }
                
                if(foton_eyunlock_cmd_flag == 1)  //本地下发解锁，并且解锁成功
                {
                    foton_eyunlockflag = 1;
                    if(cfg_set_para(CFG_ITEM_EYUNLOCKGLAG, &foton_eyunlockflag, sizeof(foton_eyunlockflag)))
                    {
                        log_e(LOG_FOTON,"Failed to write foton_eyunlockflag");
                    }
                    foton_eyunlock_cmd_flag = 0; 
                    foton_eyunlock_stamp = tm_get_time();  //本地下发紧急解锁成功，时间记录，标志置起来
                }
            }
            
        }
        break;
        default:
        break;
    }
}


uint8_t foton_emergency_unlock_state(void)
{
    return foton_eyunlockflag || foton_eyunlock_cmd_flag;
}

void foton_reset_emergency_unlock(void)
{
    foton_ey_timeout = 1;
    ey_running_time = 0;       //紧急解锁运行时间清0
    if(cfg_set_para(CFG_ITEM_RUNNINGTIME, &ey_running_time, sizeof(ey_running_time)))
    {
        log_e(LOG_FOTON,"Failed to write ey_running_time");
    }
    foton_eyunlockflag = 0;  //紧急解锁标志清0
    if(cfg_set_para(CFG_ITEM_EYUNLOCKGLAG, &foton_eyunlockflag, sizeof(foton_eyunlockflag)))
    {
        log_e(LOG_FOTON,"Failed to write lockcarstate");
    }
}
void foton_set_emergency_time(unsigned short time)
{
    ey_running_time_max = time;
}