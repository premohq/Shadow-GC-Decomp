/* Force-included at the top of every decomp unit in the PC build (clang-cl /FI). It lets the
 * Metrowerks C/C++ the decomp is written in compile with a host compiler without changing what
 * the GameCube build sees: nothing here is visible to MWCC, and edits in src/ are guarded with
 * TARGET_PC.
 *
 * The PC build targets 32-bit x86 for now. The game's structures are laid out for 32-bit
 * pointers (SIZE_ASSERT checks them) and several file formats (CSD projects, set data, motion
 * banks) are relocated in place, writing pointers into 32-bit slots. A 64-bit build would first
 * need those loaders rewritten. */
#ifndef PORT_PRELUDE_H
#define PORT_PRELUDE_H

#ifndef TARGET_PC
#define TARGET_PC 1
#endif

#if defined(_WIN64) || defined(__x86_64__) || defined(__aarch64__)
#error "The PC port is 32-bit for now: configure with the x86 toolchain (pc/build.ps1)."
#endif

/* The vendored Boost 1.32 only has a Metrowerks configuration (see pc/include/port/boost_compiler.hpp). */
#define BOOST_COMPILER_CONFIG "port/boost_compiler.hpp"
#define BOOST_NO_PLATFORM_CONFIG

/* The game data on disc is big-endian; the host is little-endian. */
#define PC_HOST_LITTLE_ENDIAN 1

#ifdef __cplusplus
extern "C" {
#endif

/* ---- GameCube clocks ---------------------------------------------------------------------- */

/* The values the OS keeps in low memory (0x800000F8 bus, 0x800000FC core); the PC OS layer
 * runs the time base at the GameCube rate (bus clock / 4). */
#define PC_GC_BUS_CLOCK 162000000u
#define PC_GC_CORE_CLOCK 486000000u

/* ---- Code not ported yet ----------------------------------------------------------------- */

/* Stands in for a routine whose PowerPC assembly has not been rewritten in C yet: logs the first
 * call (pc/src/platform/log.cpp) and returns. pc/STATUS.md lists them. */
#ifdef __cplusplus
extern "C" void pc_not_ported(const char *function, const char *file);
#else
void pc_not_ported(const char *function, const char *file);
#endif
#define PC_NOT_PORTED() pc_not_ported(__FUNCTION__, __FILE__)

/* ---- MWCC built-in functions ------------------------------------------------------------- */

#define __memcpy __builtin_memcpy

/* ---- PowerPC intrinsics (Metrowerks __ppc builtins) -------------------------------------- */

static __inline double __fabs(double x) {
    return __builtin_fabs(x);
}

static __inline float __fabsf(float x) {
    return __builtin_fabsf(x);
}

/* Reciprocal square root estimate. Gekko gives ~5 bits; the callers refine it with
 * Newton-Raphson, so an exact value is a valid (better) estimate. */
static __inline double __frsqrte(double x) {
    return 1.0 / __builtin_sqrt(x);
}

static __inline float __fres(float x) {
    return 1.0f / x;
}

static __inline double __fsel(double a, double b, double c) {
    return a >= 0.0 ? b : c;
}

static __inline unsigned int __cntlzw(unsigned int x) {
    return x == 0 ? 32u : (unsigned int)__builtin_clz(x);
}

static __inline unsigned int __rlwinm(unsigned int v, int sh, int mb, int me) {
    unsigned int r = (v << sh) | (sh ? (v >> (32 - sh)) : 0);
    unsigned int mask = (mb <= me) ? ((0xFFFFFFFFu >> mb) & (0xFFFFFFFFu << (31 - me)))
                                   : ((0xFFFFFFFFu >> mb) | (0xFFFFFFFFu << (31 - me)));
    return r & mask;
}

static __inline unsigned int __rlwimi(unsigned int a, unsigned int v, int sh, int mb, int me) {
    unsigned int mask = (mb <= me) ? ((0xFFFFFFFFu >> mb) & (0xFFFFFFFFu << (31 - me)))
                                   : ((0xFFFFFFFFu >> mb) | (0xFFFFFFFFu << (31 - me)));
    unsigned int r = (v << sh) | (sh ? (v >> (32 - sh)) : 0);
    return (r & mask) | (a & ~mask);
}

/* Byte-reversed loads and stores. On the Gekko these read and write little-endian values; on a
 * little-endian host that is a plain access. */
static __inline unsigned int __lwbrx(const void *base, int off) {
    unsigned int v;
    __builtin_memcpy(&v, (const char *)base + off, 4);
    return v;
}

static __inline unsigned short __lhbrx(const void *base, int off) {
    unsigned short v;
    __builtin_memcpy(&v, (const char *)base + off, 2);
    return v;
}

static __inline void __stwbrx(unsigned int v, void *base, int off) {
    __builtin_memcpy((char *)base + off, &v, 4);
}

static __inline void __sthbrx(unsigned short v, void *base, int off) {
    __builtin_memcpy((char *)base + off, &v, 2);
}

/* Cache control and barriers have no meaning for host memory. */
static __inline void __dcbt(const void *p, int off) {
    (void)p;
    (void)off;
}
static __inline void __dcbz(void *p, int off) {
    __builtin_memset((char *)p + off, 0, 32);
}
static __inline void __dcbf(const void *p, int off) {
    (void)p;
    (void)off;
}
static __inline void __dcbst(const void *p, int off) {
    (void)p;
    (void)off;
}
static __inline void __sync(void) {}
static __inline void __isync(void) {}

#ifdef __cplusplus
}
#endif

/* ---- Byte order helpers for the platform layer and ported loaders ------------------------ */

#define PC_BSWAP16(x) ((unsigned short)__builtin_bswap16((unsigned short)(x)))
#define PC_BSWAP32(x) ((unsigned int)__builtin_bswap32((unsigned int)(x)))

#endif /* PORT_PRELUDE_H */
