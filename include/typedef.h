/*****************************************************************************
 * File describe: Type definition
 * Modify record: 
 * 1. 2022-12-24 nizhijun Create
 *****************************************************************************/
#ifndef _TYPEDEF_20221224_H
#define _TYPEDEF_20221224_H


#ifndef _BASE_TYPES
	#define _BASE_TYPES
	typedef unsigned char			u8;
	typedef signed char				i8;
	typedef unsigned short			u16;
	typedef signed short			i16;
	typedef unsigned int			u32;
	typedef signed int				i32;
	typedef unsigned long long int	u64;
	typedef signed long long int	i64;
#endif


#if !defined(_I8_MIN)
	#define _I8_MIN					(-127 - 1)			/* minimum signed 8 bit value */
	#define _I8_MAX					127					/* maximum signed 8 bit value */
	#define _UI8_MAX				0xff				/* maximum unsigned 8 bit value */
	#define _I16_MIN				(-32767 - 1)		/* minimum signed 16 bit value */
	#define _I16_MAX				32767				/* maximum signed 16 bit value */
	#define _UI16_MAX				0xffff				/* maximum unsigned 16 bit value */
	#define _I32_MIN				(-2147483647 - 1)	/* minimum signed 32 bit value */
	#define _I32_MAX				2147483647			/* maximum signed 32 bit value */
	#define _UI32_MAX				0xffffffffu			/* maximum unsigned 32 bit value */
	#define _I64_MIN				(-9223372036854775807 - 1)	/* minimum signed 64 bit value */
	#define _I64_MAX				9223372036854775807	/* maximum signed 64 bit value */
	#define _UI64_MAX				0xffffffffffffffffu	/* maximum unsigned 64 bit value */
#endif

#if !defined(_tolower)
	#define _tolower(_c)				((_c)-'A'+'a')
	#define _toupper(_c)				((_c)-'a'+'A')
#endif

#ifdef __BIG_ENDIAN
	#define HHPBYTE(_l)			*((BYTE *)(&(_l))+0)
	#define LHPBYTE(_l)			*((BYTE *)(&(_l))+1)
	#define HLPBYTE(_l)			*((BYTE *)(&(_l))+2)
	#define LLPBYTE(_l)			*((BYTE *)(&(_l))+3)
#else
	#define HHPBYTE(_l)			*((BYTE *)(&(_l))+3)
	#define LHPBYTE(_l)			*((BYTE *)(&(_l))+2)
	#define HLPBYTE(_l)			*((BYTE *)(&(_l))+1)
	#define LLPBYTE(_l)			*((BYTE *)(&(_l))+0)
#endif


typedef char	CHAR;

#ifdef FALSE
	#undef FALSE
#endif
#define FALSE		0

#ifdef TRUE
	#undef TRUE
#endif
#define TRUE		1

#ifdef true
#undef true
#endif
#define true ((int)1)

#ifdef false
#undef false
#endif
#define false ((int)0)



#ifdef bool
#undef bool
#endif
#define bool 	u32

#ifdef __cplusplus
#define BEGIN_EXTERN_C       extern "C" {
#define END_EXTERN_C         }
#else
#define BEGIN_EXTERN_C
#define END_EXTERN_C
#endif


#endif // !_TYPEDEF_20221224_H