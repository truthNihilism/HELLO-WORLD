
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>
#include "dir.h"
#include "file.h"
#include "dev_api.h"
#include "diag.h"
#include "pm_api.h"
#include "drivebehave.h"

#define DUAL_REPORT (ENTRY_REPORT | EXIT_REPORT)

#define RAPID_BRAKE_PRT     (0x00000004)
#define RAPID_ACC_PRT       (0x00000008)
#define RPM_OVERRUN_PRT     (0x00000010)
#define N_GEAR_GLIDE_PRT    (0x00000020)
#define N_LOW_TEMP_DRV_PRT  (0x00000040)
#define N_LONG_BRAKE_PRT    (0x00000080)
#define N_FATIGUE_DRV_PRT   (0x00000800)

extern int g_urge_a_report;
extern int g_dump_all_bufs;
extern int g_print_switches;
extern int g_shell_test1;
extern int g_shell_test2;
extern int g_shell_ext_overspd_test1;
extern int g_shell_ext_overspd_test2;
extern int g_shell_untied_seatbelt_1;
extern int g_shell_untied_seatbelt_2;
extern int g_shell_fatigue_drv_test1;
extern int g_shell_fatigue_drv_test2;
extern int g_shell_fatigue_drv_cfg;

extern unsigned int drb_get_uptime(void);

static DRB_BLOCK blocks[20];
static uint32_t  g_on_again;
static uint32_t  g_last_onstate;

static uint32_t getTimeSec(void)
{
    time_t rawtime;
    time(&rawtime);
        
    return rawtime;
}

#if 0
static uint32_t get_word(uint8_t * pData)
{
    return (((pData[0] << 8) & 0x0000ff00) | (pData[1] & 0x000000ff));
}
#endif

static uint32_t get_dword(uint8_t * pData)
{
    return (((pData[0] << 24) & 0xff000000) | ((pData[1] << 16) & 0x00ff0000) | ((pData[2] << 8) & 0x0000ff00) | (pData[3] & 0x000000ff));
}

static int32_t get_signed_dword(uint8_t * pData)
{
    return (((pData[0] << 24) & 0xff000000) | ((pData[1] << 16) & 0x00ff0000) | ((pData[2] << 8) & 0x0000ff00) | (pData[3] & 0x000000ff));
}

static void fill_word(uint8_t * pDst, uint32_t data)
{
    pDst[0] = ((data >> 8) & 0x000000ff);
    pDst[1] = ((data ) & 0x000000ff);
}

static void fill_dword(uint8_t * pDst, uint32_t data)
{
    pDst[0] = ((data >> 24) & 0x000000ff);
    pDst[1] = ((data >> 16) & 0x000000ff);
    pDst[2] = ((data >> 8) & 0x000000ff);
    pDst[3] = ((data ) & 0x000000ff);
}

static void fill_signed_dword(uint8_t * pDst, int32_t data)
{
    pDst[0] = ((data >> 24) & 0x000000ff);
    pDst[1] = ((data >> 16) & 0x000000ff);
    pDst[2] = ((data >> 8) & 0x000000ff);
    pDst[3] = ((data ) & 0x000000ff);
}

static void fill_upon_entry(DRB_OP * op)
{
    uint32_t entryTime = getTimeSec();
    int lon, lat;
    
    if(drb_get_fixState() == RET_SUCCESS)
    {
        lat = drb_get_latitude();
        lon = drb_get_longitude();
    }
    else
    {
        int invpos = 0xffffffff;
        lat = invpos;
        lon = invpos;
    }

    /* id and len */
    if(op->blocks[0]){
        op->blocks[0]->blkId = op->id;
        op->blocks[0]->dataLen = op->len;
    }
    
    if(op->blocks[1]){
        op->blocks[1]->blkId = op->id;
        op->blocks[1]->dataLen = op->len;
    }

    /* location and time when start */
    if(op->blocks[0]){
        op->blocks[0]->common.startTime = entryTime;
        op->blocks[0]->common.startLongitude = lon;
        op->blocks[0]->common.startLatitude = lat;
    }
    
    if(op->blocks[1]){
        op->blocks[1]->common.startTime = entryTime;
        op->blocks[1]->common.startLongitude = lon;
        op->blocks[1]->common.startLatitude = lat;
    }
}

static void fill_upon_exit(DRB_OP * op)
{
    uint32_t exitTime = getTimeSec();
    int lon, lat;
    
    if(drb_get_fixState() == RET_SUCCESS)
    {
        lat = drb_get_latitude();
        lon = drb_get_longitude();
    }
    else
    {
        int invpos = 0xffffffff;
        lat = invpos;
        lon = invpos;
    }
    
    /* location and time when stop */
    if(op->blocks[0]){
        op->blocks[0]->common.stopTime = exitTime;
        op->blocks[0]->common.stopLongitude = lon;
        op->blocks[0]->common.stopLatitude = lat;
        op->blocks[0]->state = 1;
    }
    
    if(op->blocks[1]){
        op->blocks[1]->common.stopTime = exitTime;
        op->blocks[1]->common.stopLongitude = lon;
        op->blocks[1]->common.stopLatitude = lat;
        op->blocks[1]->state = 1;
    }
}

static void refresh_start(void * p, uint32_t offset)
{
    DRB_OP * op = (DRB_OP *)p;
    
    if(op->blocks[0]){
        op->blocks[0]->common.startTime -= offset;
    }
    
    if(op->blocks[1]){
        op->blocks[1]->common.startTime -= offset;
    }
}

void refresh_entry_info(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);
    double delta = spd / (3.6 * 10);
    
    if(!op->minspdInEntry)
        op->minspdInEntry = spd * 10;

    if(!op->maxspdInEntry)
        op->maxspdInEntry = spd * 10;
    
    if(spd * 10 < op->minspdInEntry)
    {
        op->minspdInEntry = spd * 10;
    }

    if(spd * 10 > op->maxspdInEntry)
    {
        op->maxspdInEntry = spd * 10;
    }

    op->mileageInEntry += delta;

#if 0
    if(spd && op->id == N_GEAR_GLIDE_ID)
        printf(" entry : spd %f, %u, mileage %f, curUpTime %u\n", spd, (spd > 9.9), op->mileageInEntry, drb_get_uptime());
#endif
}

void reset_entry_info(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    
    op->minspdInEntry = 0;
    op->maxspdInEntry = 0;
    op->mileageInEntry = 0;
}

static void fill_upon_pre_exit(DRB_OP * op)
{
    int lon, lat;
    
    if(drb_get_fixState() == RET_SUCCESS)
    {
        lat = drb_get_latitude();
        lon = drb_get_longitude();
    }
    else
    {
        int invpos = 0xffffffff;
        lat = invpos;
        lon = invpos;
    }
    
    /* location and time when stop */
    if(op->blocks[0]){
        op->blocks[0]->common.stopTime = getTimeSec();
        op->blocks[0]->common.stopLongitude = lon;
        op->blocks[0]->common.stopLatitude = lat;
        op->blocks[0]->state = 1;
    }
}

/* BLOCK ID 1 */
DRB_RET over_spd_entry(void * p)
{
    static uint32_t spdCnt;
    double spd = drb_get_speed(NULL);
    
    if(g_shell_test1)
    {
        g_shell_test1 = 0;
        spdCnt = 0;
        return RET_SUFFICE;
    }

    if(spd >= 95 && spd < 105)
    {
        spdCnt++;
        if(spdCnt >= 50)
        {
            spdCnt = 0;
            return RET_SUFFICE;
        }
    }
    else
    {
        if(spdCnt >= 49)
        {
            spdCnt = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        spdCnt = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET over_spd_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);

    if(g_shell_test2)
    {
        g_shell_test2--;

        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData + 8, (uint32_t)op->mileage);
        }

        return RET_SUFFICE;
    }

    if(!(spd >= 95 && spd < 105))
    {
        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData + 8, (uint32_t)op->mileage);

            if(op->mileageInEntry){
                /* minimal speed */
                if(op->minspdInEntry){
                    fill_dword(pData, op->minspdInEntry);
                    op->minspdInEntry = 0;
                }

                /* maximal speed */
                if(op->maxspdInEntry){
                    fill_dword(pData + 4, op->maxspdInEntry);
                    op->maxspdInEntry = 0;
                }

                /* mileage */
                op->mileage = op->mileageInEntry;
                op->mileageInEntry = 0;
                fill_word(pData + 8, (uint32_t)op->mileage);
            }
        }

        refresh_start(p, 5);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void over_spd_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    uint32_t minspd, maxspd;
    double spd = drb_get_speed(NULL);
    uint32_t curspd = spd * 10;
    double delta = spd / (3.6 * 10);
    
    if(op->blocks[0]){
        uint8_t * pData = op->blocks[0]->data;

        if(spd >= 95)
        {            
            /* minimal speed */
            if(op->minspdInEntry){
                fill_dword(pData, op->minspdInEntry);
                op->minspdInEntry = 0;
            }
            
            minspd = get_dword(pData);
            if(!minspd || curspd < minspd)
                fill_dword(pData, curspd);

            /* maximal speed */
            pData += 4;
            if(op->maxspdInEntry){
                fill_dword(pData, op->maxspdInEntry);
                op->maxspdInEntry = 0;
            }
            
            maxspd = get_dword(pData);
            if(!maxspd || curspd > maxspd)
                fill_dword(pData, curspd);

            /* mileage */
            if(op->mileageInEntry){
                op->mileage = op->mileageInEntry;
                op->mileageInEntry = 0;
            }
            
            op->mileage += delta;
        }
    }
}

void over_spd_reset(void * p)
{
    return;
}

/* BLOCK ID 2 */
DRB_RET ext_over_spd_entry(void * p)
{
    static uint32_t extSpdCnt;
    double spd = drb_get_speed(NULL);
    
    if(g_shell_ext_overspd_test1)
    {
        g_shell_ext_overspd_test1 = 0;
        extSpdCnt = 0;
        return RET_SUFFICE;
    }
    
    if(spd >= 105)
    {
        extSpdCnt++;
        if(extSpdCnt >= 50)
        {
            extSpdCnt = 0;
            return RET_SUFFICE;
        }
    }
    else
    {
        if(extSpdCnt >= 49)
        {
            extSpdCnt = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        extSpdCnt = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET ext_over_spd_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);

    if(g_shell_ext_overspd_test2)
    {
        g_shell_ext_overspd_test2--;

        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData + 8, (uint32_t)op->mileage);
        }
        return RET_SUFFICE;
    }
    
    if(!(spd >= 105))
    {
        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData + 8, (uint32_t)op->mileage);

            if(op->mileageInEntry){
                /* minimal speed */
                if(op->minspdInEntry){
                    fill_dword(pData, op->minspdInEntry);
                    op->minspdInEntry = 0;
                }

                /* maximal speed */
                if(op->maxspdInEntry){
                    fill_dword(pData + 4, op->maxspdInEntry);
                    op->maxspdInEntry = 0;
                }

                /* mileage */
                op->mileage = op->mileageInEntry;
                op->mileageInEntry = 0;
                fill_word(pData + 8, (uint32_t)op->mileage);
            }
        }

        refresh_start(p, 5);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void ext_over_spd_tick(void * p)
{
    static uint32_t tickCnt;
    DRB_OP * op = (DRB_OP *)p;
    uint32_t minspd, maxspd;
    double spd = drb_get_speed(NULL);
    uint32_t curspd = spd * 10;
    double delta = spd / (3.6 * 10);
    
    if(op->blocks[0]){
        uint8_t * pData = op->blocks[0]->data;

        if(spd >= 105)
        {
            /* minimal speed */
            if(op->minspdInEntry){
                fill_dword(pData, op->minspdInEntry);
                op->minspdInEntry = 0;
            }
            
            minspd = get_dword(pData);
            if(!minspd || curspd < minspd){
                //printf(" min update \n");
                fill_dword(pData, curspd);
            }
            
            /* maximal speed */
            pData += 4;
            if(op->maxspdInEntry){
                fill_dword(pData, op->maxspdInEntry);
                op->maxspdInEntry = 0;
            }
            
            maxspd = get_dword(pData);
            if(!maxspd || curspd > maxspd){
                //printf(" max update \n");
                fill_dword(pData, curspd);
            }

            /* mileage */
            if(op->mileageInEntry){
                op->mileage = op->mileageInEntry;
                op->mileageInEntry = 0;
            }
            
            op->mileage += delta;

            //printf(" %u, curspd %u, minspd %u, maxspd %u, mileage %f, delta %f \n", tickCnt, curspd, minspd, maxspd, op->mileage, delta);
            tickCnt++;
        }
    }
}

void ext_over_spd_reset(void * p)
{
    return;
}

/* BLOCK ID 3 */
DRB_RET rapid_brake_entry(void * p)
{
#if 0
    static uint32_t timeGridCnt;
    static uint32_t brakeCnt;
    static double lastSpd;
    double spd = drb_get_speed(NULL);
    uint32_t braking = drb_get_braking(NULL);

    if(!lastSpd)
    {
        lastSpd = spd;
        if(spd)
            timeGridCnt = 0;
        
        if(spd && (g_print_switches & RAPID_BRAKE_PRT))
            printf(" rapid_brake_entry: 0 lastSpd %f spd %f timeGridCnt %u\n", lastSpd, spd, timeGridCnt);
    }
    else
    {
        if(spd && (g_print_switches & RAPID_BRAKE_PRT))
            printf(" rapid_brake_entry: 1 lastSpd %f spd %f timeGridCnt %u\n", lastSpd, spd, timeGridCnt);
    }
    
    if((++timeGridCnt) % 10 == 0)
    {
        if(braking && (lastSpd >= (spd + (6.0 * 0.9 - 0.1))))
        {
            brakeCnt++;
            
            if(g_print_switches & RAPID_BRAKE_PRT)
                printf(" rapid_brake_entry: 2 lastSpd %f spd %f brakeCnt %u\n", lastSpd, spd, brakeCnt);
            
            if((brakeCnt >= 2))
            {
                if(g_print_switches & RAPID_BRAKE_PRT)
                    printf(" rapid_brake_entry: 3 lastSpd %f spd %f brakeCnt %u\n", lastSpd, spd, brakeCnt);
                
                timeGridCnt = 0;
                brakeCnt = 0;
                lastSpd = 0;
                return RET_SUFFICE;
            }
        }
        else
        {
            timeGridCnt = 0;
            brakeCnt = 0;
            lastSpd = 0;
            reset_entry_info(p);
            return RET_N_SUFFICE;
        }
        
        timeGridCnt = 0;
        lastSpd = 0;
    }
#endif

    return RET_N_SUFFICE;
}

DRB_RET rapid_brake_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    static uint32_t timeGridCnt;
    static double lastSpd;
    double spd = drb_get_speed(NULL);
    uint32_t braking = drb_get_braking(NULL);

    if(!lastSpd)
    {
        lastSpd = spd;
        
        if(g_print_switches & RAPID_BRAKE_PRT)
            printf(" -- 000 %u, lastSpd %f, spd %f, timeGridCnt %u \n", braking, lastSpd, spd, timeGridCnt);
    }

    if(g_print_switches & RAPID_BRAKE_PRT)
        printf(" -- 111 %u, lastSpd %f, spd %f, timeGridCnt %u \n", braking, lastSpd, spd, timeGridCnt);
    
    if((++timeGridCnt) % 10 == 0)
    {
        if(!(braking && (lastSpd >= (spd + (6.0 * 0.9 - 0.1)))))
        {
            if(g_print_switches & RAPID_BRAKE_PRT)
                printf(" -- 222 %u, lastSpd %f, spd %f, timeGridCnt %u \n", braking, lastSpd, spd, timeGridCnt);

            if(op->blocks[0]){
                uint8_t * pData = op->blocks[0]->data;
                fill_word(pData + 8, (uint32_t)op->mileage);

                /* minimal speed */
                fill_dword(pData + 4, lastSpd);
            }

            timeGridCnt = 0;
            lastSpd = 0;
            
            refresh_start(p, 2);
            return RET_SUFFICE;
        }
        
        timeGridCnt = 0;
        lastSpd = 0;
    }
    
    return RET_N_SUFFICE;
}

void rapid_brake_tick(void * p)
{
    static uint32_t tickCnt;
    DRB_OP * op = (DRB_OP *)p;
    uint32_t minspd, maxspd;
    uint32_t curspd = drb_get_speed(NULL) * 10;
    double delta = drb_get_speed(NULL) / (3.6 * 10);
    
    if(op->blocks[0]){
        uint8_t * pData = op->blocks[0]->data;
        
        /* maximal speed */
        if(op->maxspdInEntry){
            fill_dword(pData, op->maxspdInEntry);
            op->maxspdInEntry = 0;
        }
        
        maxspd = get_dword(pData);
        if(!maxspd || curspd > maxspd){
            if(g_print_switches & RAPID_BRAKE_PRT)
                printf(" max update \n");
            
            fill_dword(pData, curspd);
        }
        
        /* minimal speed */
        pData += 4;
        if(op->minspdInEntry){
            fill_dword(pData, op->minspdInEntry);
            op->minspdInEntry = 0;
        }
        
        minspd = get_dword(pData);
        if(!minspd || curspd < minspd){
            if(g_print_switches & RAPID_BRAKE_PRT)
                printf(" min update \n");
            
            fill_dword(pData, curspd);
        }

        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;

        if(g_print_switches & RAPID_BRAKE_PRT)
            printf(" %u, curspd %u, minspd %u, maxspd %u, mileage %f, delta %f \n", tickCnt, curspd, minspd, maxspd, op->mileage, delta);

        tickCnt++;
    }
    
}

void rapid_brake_reset(void * p)
{

}

/* BLOCK ID 4 */
DRB_RET rapid_acc_entry(void * p)
{
#if 0
    static uint32_t timeGridCnt;
    static uint32_t accCnt;
    static double lastSpd;
    double spd = drb_get_speed(NULL);
    uint32_t fuelPedal = drb_get_fuelPedal(NULL);

    if(!lastSpd)
    {
        lastSpd = spd;
        if(spd)
            timeGridCnt = 0;
        
        if(spd && (g_print_switches & RAPID_ACC_PRT))
            printf(" rapid_acc_entry: 0 lastSpd %f spd %f timeGridCnt %u\n", lastSpd, spd, timeGridCnt);
    }
    else
    {
        if(spd && (g_print_switches & RAPID_ACC_PRT))
            printf(" rapid_acc_entry: 1 lastSpd %f spd %f timeGridCnt %u\n", lastSpd, spd, timeGridCnt);
    }
    
    if((++timeGridCnt) % 10 == 0)
    {
        if((fuelPedal > 30) && (spd >= (lastSpd + (4.0 * 0.9 - 0.1))))
        {
            accCnt++;

            if(g_print_switches & RAPID_ACC_PRT)
                printf(" rapid_acc_entry: 2 lastSpd %f spd %f accCnt %u\n", lastSpd, spd, accCnt);
            
            if((accCnt >= 2))
            {
                if(g_print_switches & RAPID_ACC_PRT)
                    printf(" rapid_acc_entry: 3 lastSpd %f spd %f accCnt %u\n", lastSpd, spd, accCnt);
                
                timeGridCnt = 0;
                lastSpd = 0;
                accCnt = 0;
                return RET_SUFFICE;
            }
            else
            {
                timeGridCnt = 0;
                lastSpd = 0;
                return RET_N_SUFFICE;
            }
        }
        else
        {
            timeGridCnt = 0;
            accCnt = 0;
            lastSpd = 0;
            reset_entry_info(p);
            return RET_N_SUFFICE;
        }
    }
#endif

    return RET_N_SUFFICE;
}

DRB_RET rapid_acc_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    static uint32_t timeGridCnt;
    static double lastSpd;
    double spd = drb_get_speed(NULL);
    uint32_t fuelPedal = drb_get_fuelPedal(NULL);

    if(!lastSpd)
    {
        lastSpd = spd;
    }
    
    if((++timeGridCnt) % 10 == 0)
    {
        if(!((fuelPedal > 30) && (spd >= (lastSpd + (4.0 * 0.9 - 0.1)))))
        {
            if(op->blocks[0]){
                uint8_t * pData = op->blocks[0]->data;
                fill_word(pData + 8, (uint32_t)op->mileage);

                /* maximal speed */
                fill_dword(pData + 4, lastSpd);
            }

            timeGridCnt = 0;
            lastSpd = 0;
            
            refresh_start(p, 2);
            return RET_SUFFICE;
        }
        
        timeGridCnt = 0;
        lastSpd = 0;
    }
    
    return RET_N_SUFFICE;
}

void rapid_acc_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    uint32_t minspd, maxspd;
    uint32_t curspd = drb_get_speed(NULL) * 10;
    double delta = drb_get_speed(NULL) / (3.6 * 10);
    
    if(op->blocks[0]){
        uint8_t * pData = op->blocks[0]->data;

        /* minimal speed */
        if(op->minspdInEntry){
            fill_dword(pData, op->minspdInEntry);
            op->minspdInEntry = 0;
        }
        
        minspd = get_dword(pData);
        if(!minspd || curspd < minspd)
            fill_dword(pData, curspd);
        
        /* maximal speed */
        pData += 4;
        if(op->maxspdInEntry){
            fill_dword(pData, op->maxspdInEntry);
            op->maxspdInEntry = 0;
        }
        
        maxspd = get_dword(pData);
        if(!maxspd || curspd > maxspd)
            fill_dword(pData, curspd);

        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;

        if(g_print_switches & RAPID_ACC_PRT)
            printf(" curspd %u, minspd %u, maxspd %u, mileage %f, delta %f \n", curspd, minspd, maxspd, op->mileage, delta);
    }
}

void rapid_acc_reset(void * p)
{
    
}

/* BLOCK ID 5 */
DRB_RET rpm_overrun_entry(void * p)
{
    static uint32_t count;
    double spd = drb_get_speed(NULL);
    
    if((drb_get_fwd_warning(NULL) || drb_get_backward_warning(NULL)) && (spd > 2.0))
    {
        count++;
        if(count >= 20)
        {
            count = 0;
            
            if(g_print_switches & RPM_OVERRUN_PRT)
                printf(" entry: fwdwarn %u, backwarn %u, spd %f, %u, curUpTime %u\n", (uint32_t)drb_get_fwd_warning(NULL), \
                (uint32_t)drb_get_backward_warning(NULL), spd, (spd > 2.0), drb_get_uptime());

            return RET_SUFFICE;
        }
    }
    else
    {
        if(count >= 19)
        {
            count = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        count = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET rpm_overrun_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);
    
    if(!((drb_get_fwd_warning(NULL) || drb_get_backward_warning(NULL)) && (spd > 2.0)))
    {
        if(op->blocks[0]){
            int32_t minrpm, maxrpm;
            
            uint8_t * pData = op->blocks[0]->data;

            /* mileage */
            fill_word(pData + 8, (uint32_t)op->mileage);

            /* add offset to minimal rpm */
            minrpm = get_signed_dword(pData);
            minrpm += 20000;
            fill_dword(pData, (uint32_t)minrpm);
            
            /* add offset to maximal rpm */
            pData += 4;
            maxrpm = get_signed_dword(pData);
            maxrpm += 20000;
            fill_dword(pData, (uint32_t)maxrpm);
        }
        
        refresh_start(p, 2);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void rpm_overrun_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    int32_t minrpm, maxrpm;
    int32_t currpm = drb_get_rpm(NULL);
    double spd = drb_get_speed(NULL);
    double delta = spd / (3.6 * 10);
    
    if(op->blocks[0]){
        uint8_t * pData = op->blocks[0]->data;

        /* minimal rpm */
        minrpm = get_signed_dword(pData);
        if(!minrpm || currpm < minrpm)
            fill_signed_dword(pData, currpm);

        /* maximal rpm */
        pData += 4;
        maxrpm = get_signed_dword(pData);
        if(!maxrpm || currpm > maxrpm)
            fill_signed_dword(pData, currpm);
        
        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;

        if(g_print_switches & RPM_OVERRUN_PRT)
                printf(" tick : fwdwarn %u, backwarn %u, spd %f, %u, rpm %d, minrpm %d, maxrpm %d, mileage %f curUpTime %u\n", (uint32_t)drb_get_fwd_warning(NULL), \
                (uint32_t)drb_get_backward_warning(NULL), spd, (spd > 2.0), currpm, minrpm, maxrpm, op->mileage, drb_get_uptime());
    }
}

void rpm_overrun_reset(void * p)
{
    return;
}

/* BLOCK ID 6 */
DRB_RET n_gear_glide_entry(void * p)
{
    static uint32_t count;
    double spd = drb_get_speed(NULL);
    
    if((drb_get_gear(NULL) == 'N') && (spd >= 10.0))
    {
        count++;
        if(count >= 50)
        {
            count = 0;
            return RET_SUFFICE;
        }
    }
    else
    {
        if(count >= 49)
        {
            count = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        count = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET n_gear_glide_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);

    if(!((drb_get_gear(NULL) == 'N') && (spd >= 10.0)))
    {
        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData, (uint32_t)op->mileage);
        }
        refresh_start(p, 5);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void n_gear_glide_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);
    double delta = spd / (3.6 * 10);
    
    if(op->blocks[0]){                
        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;

        if(g_print_switches & N_GEAR_GLIDE_PRT)
            printf(" tick : gear %c, spd %f, %u, mileage %f, curUpTime %u\n", drb_get_gear(NULL), spd, (spd > 9.9), op->mileage, drb_get_uptime());
    }
}

void n_gear_glide_reset(void * p)
{
    return;
}

extern int getflg(void);
/* BLOCK ID 7 */ 
DRB_RET low_bat_temp_drv_entry(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    static uint32_t count;
    double spd = drb_get_speed(NULL);
    double temp = drb_get_bat_temp(NULL);
    
    if((temp <= 0) && (spd >= 30))
    {
        count++;
        
        if(g_print_switches & N_LOW_TEMP_DRV_PRT)
            printf(" entry: temp %f, spd %f, %u, mileage %f, curUpTime %u\n", temp, spd, (spd >= 30), op->mileage, drb_get_uptime());
        
        if(count >= 20)
        {
            count = 0;
            return RET_SUFFICE;
        }
    }
    else
    {
        if(g_print_switches & N_LOW_TEMP_DRV_PRT)
            printf(" entry1: temp %f, spd %f, %u, mileage %f, curUpTime %u\n", temp, spd, (spd >= 30), op->mileage, drb_get_uptime());

        if(count >= 19)
        {
            count = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        count = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET low_bat_temp_drv_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);

    if(!((drb_get_bat_temp(NULL) <= 0) && (spd >= 30)))
    {
        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData, (uint32_t)op->mileage);
        }
        refresh_start(p, 2);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void low_bat_temp_drv_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double delta = drb_get_speed(NULL) / (3.6 * 10);
    
    if(op->blocks[0]){
        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;
    }
}

void low_bat_temp_drv_reset(void * p)
{
    return;
}

/* BLOCK ID 8 */
DRB_RET long_brake_entry(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    static uint32_t count;
    double spd = drb_get_speed(NULL);
    uint32_t braking = drb_get_braking(NULL);

    if(g_print_switches & N_LONG_BRAKE_PRT)
        printf(" entry: brake %u, spd %f, %u, mileage %f, curUpTime %u\n", braking, spd, (spd >= 30), op->mileage, drb_get_uptime());
    
    if((braking > 1) && (spd >= 10))
    {
        count++;
        
        if(count >= 150)
        {
            count = 0;
            return RET_SUFFICE;
        }
    }
    else
    {
        if(count >= 149)
        {
            count = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        count = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET long_brake_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);
    uint32_t braking = drb_get_braking(NULL);

    if(!((braking > 1) && (spd >= 10)))
    {
        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData, (uint32_t)op->mileage);
        }
        
        refresh_start(p, 15);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void long_brake_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double delta = drb_get_speed(NULL) / (3.6 * 10);
    
    if(op->blocks[0]){
        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;
    }
}

void long_brake_reset(void * p)
{
    return;
}

/* BLOCK ID 9 */
DRB_RET stationary_brake_entry(void * p)
{
    static uint32_t count;
    double spd = drb_get_speed(NULL);
    
    if((drb_get_gear(NULL) == 'N') && (spd < 0.1) && (drb_get_fuelPedal(NULL) > 29.9))
    {
        count++;
        if(count >= 50)
        {
            count = 0;
            return RET_SUFFICE;
        }
    }
    else
    {
        if(count >= 49)
        {
            count = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        count = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET stationary_brake_exit(void * p)
{
    double spd = drb_get_speed(NULL);

    if(!((drb_get_gear(NULL) == 'N') && (spd < 0.1) && (drb_get_fuelPedal(NULL) > 29.9)))
    {
        refresh_start(p, 5);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void stationary_brake_tick(void * p)
{
    /* do nothing */
}

void stationary_brake_reset(void * p)
{
    return;
}

/* BLOCK ID 10 */
DRB_RET pedal_pound_entry(void * p)
{
    static uint32_t count;
    double spd = drb_get_speed(NULL);
    
    if((drb_get_fuelPedal(NULL) > 97.9) && (spd > 2))
    {
        count++;
        if(count >= 80)
        {
            count = 0;
            return RET_SUFFICE;
        }
    }
    else
    {
        if(count >= 79)
        {
            count = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        count = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET pedal_pound_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);

    if(!((drb_get_fuelPedal(NULL) > 97.9) && (spd > 2)))
    {
        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData, (uint32_t)op->mileage);
        }
        refresh_start(p, 8);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void pedal_pound_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double delta = drb_get_speed(NULL) / (3.6 * 10);
    
    if(op->blocks[0]){
        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;
    }
}

void pedal_pound_reset(void * p)
{
    return;
}

/* BLOCK ID 11 */
DRB_RET untied_seatbelt_entry(void * p)
{
    static uint32_t count;
    double spd = drb_get_speed(NULL);
    
    if(g_shell_untied_seatbelt_1)
    {
        g_shell_untied_seatbelt_1 = 0;
        return RET_SUFFICE;
    }
    
    if((drb_get_seatbelt(NULL) == 0) && (spd > 19.9))
    {
        count++;
        if(count >= 20)
        {
            count = 0;
            return RET_SUFFICE;
        }
    }
    else
    {
        if(count >= 19)
        {
            count = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        count = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET untied_seatbelt_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);

    if(g_shell_untied_seatbelt_2)
    {
        g_shell_untied_seatbelt_2 = 0;

        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData, (uint32_t)(op->mileage / 100));
        }
        return RET_SUFFICE;
    }
    
    if(!((drb_get_seatbelt(NULL) == 0) && (spd > 19.9)))
    {
        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData, (uint32_t)((op->mileage / 100) + 0.5));
        }
        refresh_start(p, 2);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void untied_seatbelt_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double delta = drb_get_speed(NULL) / (3.6 * 10);
    
    if(op->blocks[0]){
        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;
    }
}

void untied_seatbelt_reset(void * p)
{
    return;
}

/* BLOCK ID 12 */
static uint32_t fatigue_drv_pre_entry;
DRB_RET fatigue_drv_entry(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    static uint32_t count, preCount;
    double spd = drb_get_speed(NULL);
    
    if(g_shell_fatigue_drv_test1)
    {
        g_shell_fatigue_drv_test1 = 0;
        return RET_SUFFICE;
    }

    if(g_print_switches & N_FATIGUE_DRV_PRT)
    {
        printf(" entry: pre %u, preCount %u, count %u, spd %f, %u, mileage %f, curUpTime %u\n", \
        fatigue_drv_pre_entry, preCount, count, spd, (spd > 4.9), op->mileage, drb_get_uptime());
    }
    
    if(!fatigue_drv_pre_entry)
    {
        if(spd > 4.9)
        {
            preCount++;
            if(preCount >= 100)
            {
                count = preCount;
                preCount = 0;
                fatigue_drv_pre_entry = 1;
                return RET_N_SUFFICE;
            }
        }
        else
        {
            if(preCount >= 99)
            {
                count = preCount;
                preCount = 0;
                fatigue_drv_pre_entry = 1;
                return RET_N_SUFFICE;
            }

            reset_entry_info(p);
            preCount = 0;
        }
    }
    else
    {
        if(spd > 4.9)
        {
            count++;
            preCount = 0;
            
            if(count >= (4 * 3600 * 10 / g_shell_fatigue_drv_cfg))
            {
                count = 0;
                fatigue_drv_pre_entry = 0;
                
                if(g_print_switches & N_FATIGUE_DRV_PRT)
                {
                    printf(" entry: pre %u, preCount %u, count %u, spd %f, %u, mileage %f, curUpTime %u (SUFFICE)\n", \
                    fatigue_drv_pre_entry, preCount, count, spd, (spd > 4.9), op->mileage, drb_get_uptime());
                }
                
                return RET_SUFFICE;
            }
        }
        else
        {
            count++;
            preCount++;
            if(preCount >= (20 * 60 * 10 / g_shell_fatigue_drv_cfg))
            {
                count = 0;
                preCount = 0;
                fatigue_drv_pre_entry = 0;
                reset_entry_info(p);
                return RET_N_SUFFICE;
            }
        }
    }
    
    return RET_N_SUFFICE;
}

DRB_RET fatigue_drv_exit(void * p)
{
    static uint32_t count;
    uint32_t thisUpTime = 0;
    double spd = drb_get_speed(&thisUpTime);
    DRB_OP * op = (DRB_OP *)p;

    if(g_shell_fatigue_drv_test2)
    {
        g_shell_fatigue_drv_test2 = 0;

        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData, (uint32_t)(op->mileage / 100));
        }
        return RET_SUFFICE;
    }

    if(thisUpTime && (drb_get_uptime() > thisUpTime + 3 * 100))
    {
        if(g_print_switches & N_FATIGUE_DRV_PRT)
        {
            printf(" exit: pre %u, count %u, spd %f, %u, mileage %f, thisUpTime %u, curUpTime %u (tmo)\n", \
            fatigue_drv_pre_entry, count, spd, (spd < 5.1), op->mileage, thisUpTime, drb_get_uptime());
        }
        
        count = 0;
        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData, (uint32_t)((op->mileage / 100) + 0.5));
        }
        refresh_start(p, 4 * 3600 / g_shell_fatigue_drv_cfg);
                
        return RET_SUFFICE;
    }
    else
    {
        if(spd < 5.1)
        {
            count++;
            if(count >= (20 * 60 * 10 / g_shell_fatigue_drv_cfg))
            {
                if(g_print_switches & N_FATIGUE_DRV_PRT)
                {
                    printf(" exit: pre %u, count %u, spd %f, %u, mileage %f, thisUpTime %u, curUpTime %u (suffice)\n", \
                    fatigue_drv_pre_entry, count, spd, (spd < 5.1), op->mileage, thisUpTime, drb_get_uptime());
                }
                
                count = 0;
                if(op->blocks[0]){
                    uint8_t * pData = op->blocks[0]->data;
                    fill_word(pData, (uint32_t)((op->mileage / 100) + 0.5));
                }
                refresh_start(p, 4 * 3600 / g_shell_fatigue_drv_cfg);
                
                return RET_SUFFICE;
            }
        }
        else
        {
            if(count >= (20 * 60 * 10 / g_shell_fatigue_drv_cfg) - 1)
            {
                if(g_print_switches & N_FATIGUE_DRV_PRT)
                {
                    printf(" exit: pre %u, count %u, spd %f, %u, mileage %f, thisUpTime %u, curUpTime %u (suffice1)\n", \
                    fatigue_drv_pre_entry, count, spd, (spd < 5.1), op->mileage, thisUpTime, drb_get_uptime());
                }
                
                count = 0;
                if(op->blocks[0]){
                    uint8_t * pData = op->blocks[0]->data;
                    fill_word(pData, (uint32_t)((op->mileage / 100) + 0.5));
                }
                refresh_start(p, 4 * 3600 / g_shell_fatigue_drv_cfg);
                
                return RET_SUFFICE;
            }
            
            count = 0;
        }
        
        return RET_N_SUFFICE;
    }
}

void fatigue_drv_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);
    double delta = spd / (3.6 * 10);

    if(op->blocks[0]){
        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;

        if(g_print_switches & N_FATIGUE_DRV_PRT)
        {
            printf(" tick: pre %u, spd %f, %u, mileage %f, curUpTime %u \n", \
            fatigue_drv_pre_entry, spd, (spd > 4.9), op->mileage, drb_get_uptime());
        }
    }
}

void fatigue_drv_reset(void * p)
{
    return;
}

/* BLOCK ID 13 */
DRB_RET handbrake_drv_entry(void * p)
{
    static uint32_t count;
    double spd = drb_get_speed(NULL);
    double currpm = drb_get_rpm(NULL);
    
    if((drb_get_handbrake(NULL) == 1) && (spd > 0.9) && (currpm > 599.1))
    {
        count++;
        if(count >= 20)
        {
            count = 0;
            return RET_SUFFICE;
        }
    }
    else
    {
        if(count >= 19)
        {
            count = 0;
            return RET_SUFFICE;
        }

        reset_entry_info(p);
        count = 0;
    }
    
    return RET_N_SUFFICE;
}

DRB_RET handbrake_drv_exit(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double spd = drb_get_speed(NULL);
    double currpm = drb_get_rpm(NULL);
    
    if(!((drb_get_handbrake(NULL) == 1) && (spd > 0.9) && (currpm > 599.1)))
    {
        if(op->blocks[0]){
            uint8_t * pData = op->blocks[0]->data;
            fill_word(pData, (uint32_t)op->mileage);
        }
        refresh_start(p, 2);
        return RET_SUFFICE;
    }
    
    return RET_N_SUFFICE;
}

void handbrake_drv_tick(void * p)
{
    DRB_OP * op = (DRB_OP *)p;
    double delta = drb_get_speed(NULL) / (3.6 * 10);
    
    if(op->blocks[0]){
        /* mileage */
        if(op->mileageInEntry){
            op->mileage = op->mileageInEntry;
            op->mileageInEntry = 0;
        }
        
        op->mileage += delta;
    }
}

void handbrake_drv_reset(void * p)
{
    return;
}

DRB_OP instances[13] = {
    {OVER_SPEED_ID,            EXIT_REPORT | MULTI_REPORTS, 34, 0, {0}, &over_spd_entry,         &over_spd_exit,         &over_spd_tick,          &over_spd_reset},
    {EXT_OVER_SPEED_ID,        EXIT_REPORT | MULTI_REPORTS, 34, 0, {0}, &ext_over_spd_entry,     &ext_over_spd_exit,     &ext_over_spd_tick,      &ext_over_spd_reset},
    {RAPID_BRAKE_ID,           EXIT_REPORT | MULTI_REPORTS, 34, 0, {0}, &rapid_brake_entry,      &rapid_brake_exit,      &rapid_brake_tick,       &rapid_brake_reset},
    {RAPID_ACC_ID,             EXIT_REPORT | MULTI_REPORTS, 34, 0, {0}, &rapid_acc_entry,        &rapid_acc_exit,        &rapid_acc_tick,         &rapid_acc_reset},
    {RPM_OVERRUN_ID,           EXIT_REPORT | MULTI_REPORTS, 34, 0, {0}, &rpm_overrun_entry,      &rpm_overrun_exit,      &rpm_overrun_tick,       &rpm_overrun_reset},
    {N_GEAR_GLIDE_ID,          EXIT_REPORT | MULTI_REPORTS, 26, 0, {0}, &n_gear_glide_entry,     &n_gear_glide_exit,     &n_gear_glide_tick,      &n_gear_glide_reset},
    {DRIVE_IN_LOW_BATTEMP_ID,  EXIT_REPORT | MULTI_REPORTS, 26, 0, {0}, &low_bat_temp_drv_entry, &low_bat_temp_drv_exit, &low_bat_temp_drv_tick,  &low_bat_temp_drv_reset},
    {BRAKE_FOR_LONGTIME_ID,    EXIT_REPORT | MULTI_REPORTS, 26, 0, {0}, &long_brake_entry,       &long_brake_exit,       &long_brake_tick,        &long_brake_reset},
    {BRAKE_WHEN_STATIONED_ID,  EXIT_REPORT | MULTI_REPORTS, 24, 0, {0}, &stationary_brake_entry, &stationary_brake_exit, &stationary_brake_tick,  &stationary_brake_reset},
    {POUNDING_ON_PEDAL_ID,     EXIT_REPORT | MULTI_REPORTS, 26, 0, {0}, &pedal_pound_entry,      &pedal_pound_exit,      &pedal_pound_tick,       &pedal_pound_reset},
    {UNTIED_SEATBELT_ID,       EXIT_REPORT                , 26, 0, {0}, &untied_seatbelt_entry,  &untied_seatbelt_exit,  &untied_seatbelt_tick,   &untied_seatbelt_reset},
    {FATIGUE_DRIVE_ID,         EXIT_REPORT | MULTI_REPORTS, 26, 0, {0}, &fatigue_drv_entry,      &fatigue_drv_exit,      &fatigue_drv_tick,       &fatigue_drv_reset},
    {HANDBRAKE_DRIVE_ID,       EXIT_REPORT | MULTI_REPORTS, 26, 0, {0}, &handbrake_drv_entry,    &handbrake_drv_exit,    &handbrake_drv_tick,     &handbrake_drv_reset}
};

static DRB_BLOCK * alloc_drb_block(uint32_t * idx)
{
    int cnt = sizeof(blocks) / sizeof(DRB_BLOCK);
    int ii;

    for(ii = 0; ii < cnt; ii++)
    {
        DRB_BLOCK * block = &blocks[ii];
        if(block->blkId == NULL_ID)
        {
            memset((char *)block, 0, sizeof(DRB_BLOCK));
            //log_o(LOG_DRB, " [ctl] alloc idx %u", ii);
            block->blkId = MAX_ID;

            if(idx)
            {
                *idx = ii;
            }
            
            return block;
        }
    }
    
    return NULL;
}

static void free_drb_block(DRB_BLOCK * block)
{
    if(block)
    {
        block->blkId = NULL_ID;
    }
}

static uint32_t update_blocks(uint32_t * pTime)
{
    uint32_t ii;
    uint32_t maxTime = 0;
    uint32_t validBlkCnt = 0;

    for(ii = 0 ; ii < sizeof(blocks) / sizeof(DRB_BLOCK); ii++)
    {
        DRB_BLOCK * block = &blocks[ii];

        if((block->blkId != NULL_ID) && (block->state))
        {
            block->waitCnt++;

            if(block->waitCnt > maxTime)
            {
                maxTime = block->waitCnt;
            }
            validBlkCnt++;
        }
    }

    if(pTime)
    {
        *pTime = maxTime / 10;
    }
    
    return validBlkCnt;
}

static void dump_blocks(void)
{
    uint32_t ii;

    log_o(LOG_DRB, " dumping");
    for(ii = 0 ; ii < sizeof(blocks) / sizeof(DRB_BLOCK); ii++)
    {
        DRB_BLOCK * block = &blocks[ii];
        log_o(LOG_DRB, " idx %02u, blkid %u, dataLen %u, state %u, waitcnt %u", ii, block->blkId, block->dataLen, block->state, block->waitCnt);
    }
    log_o(LOG_DRB, " ------------------------------------");
    return;
}

static void dump_all_buf(void)
{
    dump_blocks();
    drb_tsp_dump();
}

void push_to_sendbuf()
{
    //dump_blocks();
    log_o(LOG_DRB, " pushing all ready blocks ...");
    drb_tsp_push_to_buf(blocks, sizeof(blocks) / sizeof(DRB_BLOCK));
    //dump_blocks();
}

void drb_init(int phase)
{
    if(!phase)
    {
        log_o(LOG_DRB, " sizeof(DRB_STORE_ITEM) %u", sizeof(DRB_STORE_ITEM));
        log_o(LOG_DRB, " sizeof(DRB_TSP_ITEM) %u", sizeof(DRB_TSP_ITEM));
    }
}

void drb_tick(void)
{
    int ii;
    uint32_t longestTime;
    uint32_t readyBlks = update_blocks(&longestTime);
    int cnt = sizeof(instances) / sizeof(DRB_OP);
    static uint32_t ticks;
    
    /* do a reset incase ON again */
    if(g_on_again)
    {
        g_on_again = 0;
        
        for(ii = 0; ii < cnt; ii++)
        {
            DRB_OP * op = &instances[ii];
            op->flags &= 0x0000ffff;
        }
    }
    
    /* push to tsp buf in case many blocks ready or long waited */
    if((readyBlks >= 10) || longestTime >= 15)
    {
        log_o(LOG_DRB, " %u blocks ready, longest waiting time of them is %u sec", readyBlks, longestTime);
        push_to_sendbuf();
    }

    if(g_urge_a_report)
    {
        g_urge_a_report = 0;
        push_to_sendbuf();
    }

    if(g_dump_all_bufs)
    {
        g_dump_all_bufs = 0;
        dump_all_buf();
    }

    if((ticks++ % 10) == 0)
    {
        //printf(" spd %lf \n", drb_get_speed(NULL));
    }
    
    /* drive all the op logic */
    for(ii = 0; ii < cnt; ii++)
    {
        DRB_OP * op = &instances[ii];
        uint32_t idx0 = 0, idx1 = 0;
        
        if(op->state != DRB_STATE_ENTERED)
        {
            refresh_entry_info(op);
            if(((op->flags & MULTI_REPORTS) || (!(op->flags & MULTI_REPORTS) && !((op->flags >> 16) & MULTI_REPORTS))) && (op->entryCond(op) == RET_SUFFICE))
            {
                op->blocks[0] = NULL;
                op->blocks[1] = NULL;
                
                /* request for resources */
                op->blocks[0] = alloc_drb_block(&idx0);
                if((op->flags & DUAL_REPORT) == DUAL_REPORT)
                {
                    op->blocks[1] = alloc_drb_block(&idx1);
                }

                if( !op->blocks[0] || (((op->flags & DUAL_REPORT) == DUAL_REPORT) && !op->blocks[1]) )
                {
                    free_drb_block(op->blocks[0]);
                    free_drb_block(op->blocks[1]);
                    continue;
                }

                fill_upon_entry(op);
                /* start statistics on current behavior */
                log_o(LOG_DRB, " [ctl] id: %u, entry, blk0 0x%x(%u), blk1 0x%x(%u), minspd %f, maxspd %f", op->id, op->blocks[0], idx0, op->blocks[1], idx1, op->minspdInEntry, op->maxspdInEntry);
                op->mileage = 0;
                op->state = DRB_STATE_ENTERED;
                if(!(op->flags & MULTI_REPORTS))
                {
                    op->flags |= (MULTI_REPORTS << 16);
                }
            }
        }
        else
        {
            DRB_RET ret;

            op->tick(op);

            ret = op->exitCond(op);
            if(ret == RET_PRE_SUFFICE)
            {
                log_o(LOG_DRB, " [ctl] id: %u, pre exit", op->id);
                fill_upon_pre_exit(op);
                push_to_sendbuf();

                op->blocks[0] = NULL;
                ret = op->exitCond(op);
            }

            if(ret == RET_SUFFICE)
            {
                log_o(LOG_DRB, " [ctl] id: %u, exit", op->id);
                reset_entry_info(op);
                fill_upon_exit(op);
                op->state = DRB_STATE_EXITED;
            }
        }
    }
}

void drb_set_onstate(uint32_t state)
{
    if(state != g_last_onstate)
    {
        if(g_last_onstate && !state)
        {
            g_on_again = 1;
        }
        
        g_last_onstate = state;
    }
}

