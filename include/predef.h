#ifndef __MACROS_H__
#define __MACROS_H__
#ifdef __cplusplus
extern "C" {
#endif

#ifdef __GNUC__

#define OP2(_1, _2, _op) (\
{\
    typeof(_1) __1; typeof(_2) __2; (void)(&__1 == &__2);\
    __builtin_constant_p(_1) ? \
    (__builtin_constant_p(_2) ? _op(_1, _2) : ({__2 = _2; _op(_1, __2);})) : \
    (__builtin_constant_p(_2) ? ({__1 = _1; _op(__1, _2);}) : ({__1 = _1; __2 = _2; _op(__1, __2);}));\
})

#if 1
#define ABS(d)              ((d) < 0 ? -(d) : (d))
#define MIN(a, b)           ((a) < (b) ? (a) : (b))
#define MAX(a, b)           ((a) > (b) ? (a) : (b))
#else
#define ABS(_n) (\
{\
    __builtin_constant_p(_n) ? ((_n) < 0 ? -(_n) : (_n)) : \
    ({typeof(_n) __n = _n; __n < 0 ? -__n : __n;});\
})
#define MIN(_x, _y)             OP2(_x, _y, OP_MIN)
#define MAX(_x, _y)             OP2(_x, _y, OP_MAX)
#endif

#define OP_MIN(_x, _y)          ((_x) < (_y) ? (_x) : (_y))
#define OP_MAX(_x, _y)          ((_x) > (_y) ? (_x) : (_y))
#define OP_ROUND_DIV(_n, _d)    (((_n) + (_d) - 1) / (_d))
#define OP_ROUND(_n, _m)        (((_n) + (_m) - 1) / (_m) *(_m))
#define ROUND_DIV(_n, _d)       OP2(_n, _d, OP_ROUND_DIV)
#define ROUND(_n, _m)           OP2(_n, _m, OP_ROUND)

#define SECT(_name)                 __attribute__((section(_name)))
#define KEEP                        __attribute__((used))
#define WEAK                        __attribute__((weak))
#define ALIGN(_size)                __attribute__((aligned(_size)))
#define PRTF(_fmt, _pva)            __attribute__((format(printf,_fmt,_pva)))
#define ALIGNOF(_type)              __alignof__(_type)
#define AUTOVAR__(_name, _idx)      _name ## _idx
#define AUTOVAR_(_name, _idx)       AUTOVAR__(_name, _idx)
#define AUTOVAR(_name)              AUTOVAR_(_name, __COUNTER__)
#define AUTONAME                    AUTOVAR(__auto_name_)
#define ASSERT_UINT(_val) \
static inline int AUTONAME(void)\
{\
    int __none[_val];\
    return __none[0];\
}
#define ASSERT_EQ(_v1, _v2)         ASSERT_UINT(-ABS((_v1) - (_v2)))
#define ASSERT_NE(_v1, _v2)         ASSERT_UINT(ABS((_v1) - (_v2)) - 1)
#define ASSERT_GT(_v1, _v2)         ASSERT_UINT((_v1) - (_v2) - 1)
#define ASSERT_GE(_v1, _v2)         ASSERT_UINT((_v1) - (_v2))
#define ASSERT_LT(_v1, _v2)         ASSERT_UINT((_v2) - (_v1) - 1)
#define ASSERT_LE(_v1, _v2)         ASSERT_UINT((_v2) - (_v1))
#else
    #error tool chain is not supported
#endif

#define ALIGNED(_addr, _size)       (!((_addr) & ((_size) - 1)))
#define ARRAY_SIZE(_array)          (sizeof(((_array)))/sizeof((((_array)))[0]))
#define ARRAY_LIMIT(_array)         (((_array)) + ARRAY_SIZE((_array)))
#define SUM(_buff, _size, _type)    (\
{\
    _type *__p = (_type*)_buff, __s = 0;\
    unsigned __z = _size;\
    while (__z--) __s += *__p++;\
    __s;\
})
#define SUM08(_buff, _size)         SUM(_buff, _size, unsigned char)
#define SUM16(_buff, _size)         SUM(_buff, _size, unsigned short)
#define SUM32(_buff, _size)         SUM(_buff, _size, unsigned)
#define STRING_(_s)                 # _s
#define STRING(_s)                  STRING_(_s)

#define SYNC_CAS(_p, _c, _s)        __sync_bool_compare_and_swap(_p, _c, _s)
#define SYNC_OAF(_p, _v)            __sync_or_and_fetch(_p, _v)
#define SYNC_XAF(_p, _v)            __sync_xor_and_fetch(_p, _v)
#define SYNC_AAF(_p, _v)            __sync_and_and_fetch(_p, _v)
#define SYNC_NAF(_p, _v)            __sync_nand_and_fetch(_p, _v)
#define SYNC_IAF(_p, _v)            __sync_add_and_fetch(_p, _v)
#define SYNC_DAF(_p, _v)            __sync_sub_and_fetch(_p, _v)
#define SYNC_FAO(_p, _v)            __sync_fetch_and_or(_p, _v)
#define SYNC_FAX(_p, _v)            __sync_fetch_and_xor(_p, _v)
#define SYNC_FAA(_p, _v)            __sync_fetch_and_and(_p, _v)
#define SYNC_FAN(_p, _v)            __sync_fetch_and_nand(_p, _v)
#define SYNC_FAI(_p, _v)            __sync_fetch_and_add(_p, _v)
#define SYNC_FAD(_p, _v)            __sync_fetch_and_sub(_p, _v)


#define FROM_TO(_v, _f, _t)             for (_v = _f; _v < _t; _v++)
#define FROM_TO_AFTER(_v, _f, _t, _a)   for (_a, _v = _f; _v < _t; _v++)
#define FROM_TO_WITH(_v, _f, _t, _w)    FROM_TO(_v, _f, _t) if (!(_w)) continue; else
#define FOREACH(_v, _s, _c)             FROM_TO(_v, _s, (_s) + (_c))
#define FOREACH_AFTER(_v, _s, _c, _a)   for(_a, _v = _s; _v < (_s) + (_c); _v++)
#define FOREACH_WITH(_v, _s, _c, _w)    FOREACH(_v, _s, _c) if (!(_w)) continue; else 

#ifdef __cplusplus
}
#endif
#endif

