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

/* MWCC's size_t is unsigned long, so the game declares operator new and C library functions
 * with u32/unsigned long sizes. Those declarations use mw_size_t, which a host compiler needs to
 * be its own size_t. */
#ifdef TARGET_PC
typedef __SIZE_TYPE__ mw_size_t;
#else
typedef u32 mw_size_t;
#endif

/* A cast of a temporary to a reference, as in `&(const Vec3f &)fn()`. MWCC accepts the plain
 * cast; standard C++ does not bind a temporary that way, so on PC it goes through a function
 * whose parameter holds the temporary until the end of the full expression. */
#ifdef __cplusplus
#ifdef TARGET_PC
template <class R, class U> inline R pc_ref_cast(const U &u) {
    return (R)u;
}
#define PC_REF_CAST(R, x) pc_ref_cast<R>(x)
#define PC_REINTERPRET_REF(R, x) pc_ref_cast<R>(x)
#else
#define PC_REF_CAST(R, x) ((R)(x))
#define PC_REINTERPRET_REF(R, x) reinterpret_cast<R>(x)
#endif
#endif

/* A second declaration of a function under another signature, in a namespace of its own (`ret::`
 * and the like): `ALIAS_EXTERN_C Vec3f fn_X(const Vec3f *v) ALIAS_OF(fn_X);`. MWCC links it to the
 * same C symbol. A host compiler rejects two C declarations that differ, so on PC it gets C++
 * linkage and the symbol's name. Both forms pass aggregates back through a hidden first argument,
 * as on PowerPC, because the PC build returns every struct that way (-fpcc-struct-return). */
#ifdef TARGET_PC
#define ALIAS_EXTERN_C
#define ALIAS_OF(name) __asm__("_" #name)
#else
#define ALIAS_EXTERN_C extern "C"
#define ALIAS_OF(name)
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
