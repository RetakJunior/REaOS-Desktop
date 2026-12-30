/* SPDX-License-Identifier: EUPL-1.2 */
#pragma once
#include <grp.h>
#include <sys/prctl.h>
#include <unistd.h>
#include "../../include/uapi/reaos_prctl.h"

/* Child only. Keep the native desktop's uname, UID and /root private. */
static int linux_identity(void)
{
    return prctl(PR_REAOS_UNAME_LINUX,1L,0L,0L,0L) ||
           prctl(PR_SET_NO_NEW_PRIVS,1L,0L,0L,0L) ||
           setgroups(0,NULL) || setgid(1000) || setuid(1000) ||
           getuid()!=1000 || geteuid()!=1000 || getgid()!=1000 || getegid()!=1000;
}
