/*
 * SPDX-FileCopyrightText: 2026 RasifoX
 * SPDX-License-Identifier: EUPL-1.2
 */
#ifndef UAPI_REAOS_PRCTL_H
#define UAPI_REAOS_PRCTL_H
/* REaOS-only prctl options. 0x5258xxxx is the "RX" range; asess.h holds 0x52580001. */
#define PR_REAOS_UNAME_LINUX     0x52580010   /* arg2 1: uname/ostype say "Linux" for this process tree, 0: "REaOS" */
#define PR_REAOS_GET_UNAME_LINUX 0x52580011
/* Test kernels only (booted with reaos.test_hooks, else EINVAL): arg2 is a bit set. 1 = swap out
 * the page mprotect or a THP collapse is about to rewrite, just before it does; 2 = pause 200 ms
 * between the hangup and the reader wakeup of a pty master close (tests/reaos_test.sh); 4 = the
 * same between a rename's answer and its dentry update; 8 = the same between a create's (open
 * O_CREAT, mkdir, mknod, symlink) answer and caching the new name; 16 = the same in an unlink or
 * rmdir between detaching the name's dentries and asking the filesystem */
#define PR_REAOS_TEST_HOOK       0x52580020
#endif
