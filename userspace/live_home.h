/* SPDX-License-Identifier: EUPL-1.2 */
#pragma once
#include <stdint.h>
#include <sys/statvfs.h>
#include <sys/stat.h>

/* Only init mounts a home volume. Never format, repair, or pivot into a disk.
 * The live kernel's reaos.safe allow list accepts precisely this VirtIO ID. */
static int mount_live_home(void)
{
    const char *device = "/dev/vda";
    int fd = open(device, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return 0;
    const char serial[] = "serial:REAOS-HOME-V1\n";
    char id[64];
    int identity = open("/sys/block/vda/id", O_RDONLY|O_CLOEXEC);
    int identified = identity >= 0 && read(identity, id, sizeof id) == sizeof serial-1 &&
        !memcmp(id, serial, sizeof serial-1);
    if (identity >= 0) close(identity);
    struct stat st;
    uint64_t size = 0;
    int ro = 1;
    unsigned char header[2048];
    const char marker[] = "REaOS home volume v1\n";
    const char label[] = "REAOS_HOME_V1";
    int match = identified && fstat(fd, &st) == 0 && S_ISBLK(st.st_mode) &&
        ioctl(fd, 0x125E /* BLKROGET */, &ro) == 0 && !ro &&
        ioctl(fd, 0x80081272 /* BLKGETSIZE64 */, &size) == 0 && size == 128ULL*1024*1024 &&
        read(fd, header, sizeof header) == sizeof header &&
        !memcmp(header, marker, sizeof marker-1) &&
        !memcmp(header+1024+56, "\x53\xef", 2) &&
        !memcmp(header+1024+120, label, sizeof label) &&
        (header[1024+92] & 4);  /* ext3 journal */
    close(fd);
    if (!match) {
        puts("REaOS home: rejected image");
        return 0;
    }
    if (mount(device, "/root", "ext3", MS_NOSUID|MS_NODEV|MS_NOEXEC|MS_NOATIME, NULL)) {
        perror("REaOS home: mount");
        return 0;
    }
    struct statvfs v;
    if (statvfs("/root", &v) || (v.f_flag & ST_RDONLY)) {
        if (umount("/root")) perror("REaOS home: unmount");
        puts("REaOS home: not writable");
        return 0;
    }
    return 1;
}
