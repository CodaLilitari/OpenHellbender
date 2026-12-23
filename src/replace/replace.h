/*
 * Hand-written replacements for lifted functions (docs/replacements.md).
 *
 * A replacement src/replace/XXXXXXXX_name.c defines sub_XXXXXXXX and is
 * called as the lifted function was: on the guest's stack, g_esp points at
 * the dummy return address and the arguments are above it; the registers
 * are the globals g_eax .. g_ebp. It returns as `ret` would, popping the
 * return address, and keeps ebx, esi, edi and ebp. The lifted body is
 * sub_XXXXXXXX_lifted (tools/replacements.py renames it).
 */
#ifndef OPENHELLBENDER_REPLACE_H
#define OPENHELLBENDER_REPLACE_H
#include "recomp_types.h"
#include "recomp_funcs.h"

#define ARG(n)        MEM32(g_esp + 4u + 4u * (uint32_t)(n))      /* the n-th argument, from 0 */
#define RETURN(v)     do { g_eax = (uint32_t)(v); g_esp += 4u; return; } while (0)   /* cdecl */
#define RETURN_VOID() do { g_esp += 4u; return; } while (0)

/* The function's entry, as the lifted one marks it: the current function for
 * fault reports, and the tracer's count in a traced build. */
#ifdef RECOMP_TRACE
void recomp_trace_enter(uint32_t va);
#define ENTER(va) do { g_cur_func = (va); recomp_trace_enter(va); } while (0)
#else
#define ENTER(va) do { g_cur_func = (va); } while (0)
#endif

/* To the lifted body: an entry into the middle of the function (an alias
 * stub sets g_alias_entry), or OHB_LIFTED=XXXXXXXX[,...] to compare. */
int ohb_use_lifted(uint32_t va);
#ifdef OHB_TEST_BOTH                                     /* both of them, and what they left compared (tools/test_both.c) */
int ohb_both(uint32_t va, void (*lifted)(void));
#define OR_BOTH(va, lifted) do { if (ohb_both(va, lifted)) return; } while (0)
#else
#define OR_BOTH(va, lifted) do { } while (0)
#endif
#define OR_LIFTED(va, lifted) do { if (g_alias_entry || ohb_use_lifted(va)) { lifted(); return; } OR_BOTH(va, lifted); } while (0)

#endif
