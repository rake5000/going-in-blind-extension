#pragma once
/* The shipping module always uses the accepted roof mask and fast fog path.
   Historical modes and timing instrumentation remain available only to the
   independent offline regression executable, never through saved settings. */
#ifdef FOG_MASK_TEST
#include "performance.h"
#define FOM_DIRECT_MODE (performance.direct_roofs)
#define FOM_FAST_ROOF (performance.fast_roof)
#else
#define FOM_DIRECT_MODE true
#define FOM_FAST_ROOF true
enum {P_TRANSFER,P_RESOLVE,P_ROOF,P_SCENE,P_UI,P_COUNT};
static void perf_frame(bool enabled){(void)enabled;}
static LONGLONG perf_cpu_begin(void){return 0;}
static void perf_cpu_add(LONGLONG start,int kind){(void)start;(void)kind;}
static int perf_begin(unsigned kind){(void)kind;return -1;}
static void perf_end(int token){(void)token;}
static void perf_submit(void){}
#endif
