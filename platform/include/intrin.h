// intrin.h for the Linux server build (#12): the MSVC intrinsics the code uses.
#pragma once
#include <stdint.h>
#if defined(__x86_64__) || defined(__i386__)
#include <x86intrin.h>
#else
#include <time.h>
// A cycle counter in name: the code only compares two readings, so a nanosecond clock does.
static inline uint64_t __rdtsc(void)
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * 1000000000u + (uint64_t)now.tv_nsec;
}
#endif

static inline void __nop(void) { __asm__ volatile("nop"); }
