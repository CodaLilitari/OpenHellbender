/*
 * Linux: the two Windows calls pcrecomp's tracer makes
 * (runtime/recomp32/recomp_trace.c), for the build with
 * -DHELLBENDER_TRACE=ON. Only that file sees this header (CMakeLists.txt).
 */
#ifndef OPENHELLBENDER_COMPAT_WINDOWS_H
#define OPENHELLBENDER_COMPAT_WINDOWS_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE   /* process_vm_readv */
#endif
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/uio.h>

uint32_t hle_thread_id(void);   /* runtime/win32hle: GetCurrentThreadId's answer */
#define GetCurrentThreadId() ((unsigned long)hle_thread_id())

/* Whether the n bytes at p can't be read: the kernel copies them or says
 * EFAULT, which also catches mapped pages that are not readable. */
static inline int IsBadReadPtr(const void *p, size_t n) {
    char buf[64];
    if (n > sizeof buf) n = sizeof buf;
    struct iovec here = { buf, n }, there = { (void *)p, n };
    return process_vm_readv(getpid(), &here, 1, &there, 1, 0) != (ssize_t)n;
}

#endif
