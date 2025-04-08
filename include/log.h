#ifndef __LOG_H__
#define __LOG_H__
#ifdef __cplusplus
extern "C" {
#endif

#include "task.h"

#define LOG_BLACK                   "\033[0m"
#define LOG_RED                     "\033[47;31m"
#define LOG_GREEN                   "\033[47;32m"
#define LOG_PURPLE                  "\033[47;35m"
#define LOG_BLUE                    "\033[47;34m"

enum {
    LOGLV_ERROR,
    LOGLV_WARNN,
    LOGLV_INFOR,
    LOGLV_DEBUG,
    LOGLV_INVAL,
};

#define TASK_LOGMSG(loglv,name,func,format,...) \
    do{\
        if(loglv <= task_level()){\
            log_msg_task(loglv,name, func, format, ##__VA_ARGS__);  \
        }\
    }while(0)\

#define TASK_LOGHEX(loglv,name,tips,data,size) \
    do{\
        if(loglv <= task_level()){\
            log_hex_task(loglv,name, tips, data,size);  \
        }\
    }while(0)\

#define ERROR(_fmt, ...)            TASK_LOGMSG(LOGLV_ERROR,task_name(),__func__, _fmt, ##__VA_ARGS__)
#define WARNN(_fmt, ...)            TASK_LOGMSG(LOGLV_WARNN,task_name(), __func__, _fmt, ##__VA_ARGS__)
#define INFOR(_fmt, ...)            TASK_LOGMSG(LOGLV_INFOR,task_name(), __func__, _fmt, ##__VA_ARGS__)
#define DEBUG(_fmt, ...)            TASK_LOGMSG(LOGLV_DEBUG,task_name(), __func__, _fmt, ##__VA_ARGS__)
#define EDUMP(_tips, _data, _size)  TASK_LOGHEX(LOGLV_ERROR,task_name(), _tips, _data, _size)
#define WDUMP(_tips, _data, _size)  TASK_LOGHEX(LOGLV_WARNN,task_name(), _tips, _data, _size)
#define IDUMP(_tips, _data, _size)  TASK_LOGHEX(LOGLV_INFOR,task_name(), _tips, _data, _size)
#define DDUMP(_tips, _data, _size)  TASK_LOGHEX(LOGLV_DEBUG,task_name(), _tips, _data, _size)

#define INIT_INFO(_fmt, ...)        log_msg(LOGLV_INFOR, __func__, _fmt, ##__VA_ARGS__)
#define INIT_WARN(_fmt, ...)        log_msg(LOGLV_WARNN, __func__, _fmt, ##__VA_ARGS__)
#define INIT_FAIL(_fmt, ...)        log_msg(LOGLV_ERROR, __func__, _fmt, ##__VA_ARGS__)
#define INIT_IDUMP(_tips, _data, _size)       log_hex(LOGLV_INFOR, _tips, _data, _size)

extern void log_msg(unsigned level, const char *tips, const char *format, ...) __attribute__((format(printf,3,4)));
extern void log_hex(unsigned level, const char *tips, const void *data, unsigned size);
extern void log_msg_task(unsigned level,const char *name,const char *tips, const char *format, ...);
extern void log_hex_task(unsigned level,const char *name,const char *tips, const void *data, unsigned size);

#define ERROR_CHECK(ret, statement, format, ...) \
    do {                                                        \
        if (!(ret)) {                                           \
            log_msg_task(LOGLV_ERROR,task_name(), __func__, format, ##__VA_ARGS__);  \
            statement;                                          \
        }                                                       \
    } while (0)

#define INFO_CHECK(ret, statement, format, ...) \
    do {                                                        \
        if (!(ret)) {                                           \
            log_msg_task(LOGLV_INFOR,task_name(), __func__, format, ##__VA_ARGS__);  \
            statement;                                          \
        }                                                       \
    } while (0)
extern void set_dbg_level(unsigned level);
extern unsigned int get_dbg_level(void);
#ifdef __cplusplus
}
#endif
#endif
