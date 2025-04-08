#ifndef __LOCK_H__
#define __LOCK_H__

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <unistd.h>
#include <limits.h>
#include <linux/futex.h>
#include <sys/syscall.h>
#include "predef.h"
#include "systime.h"
#include "log.h"

#define FWAKE(_f,_n)            syscall(__NR_futex, _f, FUTEX_WAKE, _n)
#define FWAIT(_f,_n, _t)        syscall(__NR_futex, _f, FUTEX_WAIT, _n, _t)
#define GETID()                 syscall(__NR_gettid)

typedef struct {
    volatile int val;
    pid_t own;
    int rcs;
} lock_t;

typedef struct {
    volatile int val;
    int max;
} sync_t;

#define LOCK_INITIALIZER                {.val = 1}
#define SYNC_INITIALIZER(_v, _m)        {.val = _v, .max = (_m) > 0 ? (_m) : INT_MAX}

static inline void
lock_init(lock_t *lock)
{
    assert(lock);
    lock->own = 0;
    lock->val = 1;
    lock->rcs = 0;
}

static inline int
lock_test(lock_t *lock)
{    
    assert(lock);
    pid_t tid = GETID();

    if (lock->own == tid) return ++(lock->rcs);
    else if (__sync_bool_compare_and_swap(&lock->val, 1, 0)) {
        lock->own = tid;
        return ++(lock->rcs);
    }
    else return 0;
}

static inline void
lock_wait(lock_t *lock)
{
    assert(lock);
    pid_t tid = GETID();

    if (lock->own != tid) {
        if (__sync_sub_and_fetch(&lock->val, 1) < 0) {
            while (FWAIT(&lock->val, lock->val, 0)) {
                if (errno != EINTR && errno != EWOULDBLOCK) {
                    perror("Failed to wait lock");
                    exit(0);
                }
            }
        }

        lock->own = tid;
    }

    lock->rcs++;
}

static inline void
lock_free(lock_t *lock)
{
    assert(lock);

    if (lock->own == GETID() && !--(lock->rcs)) {
        lock->own = 0;
        if (__sync_fetch_and_add(&lock->val, 1) < 0) while (!FWAKE(&lock->val, 1));
    }
}

static inline void
sync_init(sync_t *sync, int ival, int maxv)
{
    assert(sync);
    sync->val = ival;
    sync->max = maxv > 0 ? maxv : INT_MAX;
}


static inline unsigned
sync_wait(sync_t *sync, int time)
{
    unsigned err, tmo, end;
    int val;
    assert(sync);

    if (!time) {
        for (val = sync->val; val > 0; val = sync->val) {
            if (__sync_bool_compare_and_swap(&sync->val, val, val - 1)) return 0;
        }
        return EWOULDBLOCK;
    }
    else if (time > 0) end = time_msec() + time;

    val = __sync_sub_and_fetch(&sync->val, 1);
    err = EWOULDBLOCK;

    while (val < 0 && (err == EWOULDBLOCK || err == EINTR)) {
        if (time < 0) err = FWAIT(&sync->val, val, 0) ? errno : 0;
        else if ((tmo = time_left(end))) {
            struct timespec tsp;
            tsp.tv_sec  = tmo / 1000;
            tsp.tv_nsec = tmo % 1000 * 1000000;
            err = FWAIT(&sync->val, val, &tsp) ? errno : 0;
        }
        else err = ETIMEDOUT;

        if (err == ETIMEDOUT) __sync_add_and_fetch(&sync->val, 1);
        else if (err == EWOULDBLOCK || err == EINTR) val = sync->val;
        else if (err) {
            perror("Failed to wait synchronizer");
            exit(0);
        }
    }

    return val < 0 ? err : 0;
}

static inline void
sync_post(sync_t *sync)
{
    assert(sync);
    int val, set;

    do {
        val = sync->val;
        set = MIN(val + 1, sync->max);
    } while (!__sync_bool_compare_and_swap(&sync->val, val, set));

    if (set < 1) while (!FWAKE(&sync->val, 1) && sync->val < 0);
}

#endif
