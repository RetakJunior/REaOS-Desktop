/*
 * SPDX-FileCopyrightText: 2026 RasifoX
 * SPDX-License-Identifier: EUPL-1.2
 */
#ifndef KERNEL_KSYMS_H
#define KERNEL_KSYMS_H

#include <uapi/types.h>

/* Resolve a kernel text address to "name+offset". Returns the symbol name and
 * sets *off to the byte offset into it, or NULL if no symbol covers addr. */
const char *ksym_lookup(uint64_t addr, uint64_t *off);

/* the table scripts/gen_ksyms.sh makes, sorted by address (kernel/ksyms.c) */
extern const unsigned long ksym_count;
extern const unsigned long ksym_addrs[];
extern const char *const   ksym_names[];

extern const char reaos_version[];
extern const char reaos_gitrev[];
extern const char reaos_builddate[];
extern const char reaos_arch[];

/* uname -r: the Linux ABI release ("6.6.0-reaos", or reaos.linux_release=) */
const char *reaos_uts_release(void);
void reaos_uts_version(char *out, size_t sz);   /* uname's version: "#1 SMP REaOS ..." (syscall_proc.c) */

#endif
