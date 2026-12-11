#ifndef DOLPHIN_TYPES_H
#define DOLPHIN_TYPES_H

/* Sized scalar names in the style the Dolphin SDK uses. On the Gekko with MWCC, char is 8 bits,
 * short 16, int and long 32, long long 64. */

/* Unsigned and signed integers. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;
typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;

/* Floating point. */
typedef float f32;
typedef double f64;

/* Volatile variants, for hardware registers and memory shared with interrupts. */
typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

/* The size parameter of the game's operator new overloads. MWCC's size_t is unsigned long, so
 * the game declares them with u32; a host compiler insists on its own size_t there. */
#ifdef TARGET_PC
typedef __SIZE_TYPE__ new_size_t;
#else
typedef u32 new_size_t;
#endif

/* SDK-style truth values. */
typedef int BOOL;
#ifndef FALSE
#define FALSE 0
#endif
#ifndef TRUE
#define TRUE 1
#endif

#ifndef NULL
#define NULL 0
#endif

#endif
