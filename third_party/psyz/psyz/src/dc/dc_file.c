// Dreamcast file I/O through the KOS VFS (newlib POSIX calls).
#define _DEFAULT_SOURCE // FREAD/FWRITE stay visible next to _POSIX_C_SOURCE
#include <psyz.h>
#include <psyz/log.h>
#include <fcntl.h>
#include <unistd.h>
#include <kernel.h>
#include "dc_card.h"

// psyz.h renames these to psyz_*; here we need the KOS ones
#undef open
#undef close
#undef lseek
#undef read
#undef write

int psyz_open(const char* devname, int flag) {
    if (DcCard_IsPath(devname)) // saves are written by Psyz_DcCardSave
        return flag & (FWRITE | FCREAT) ? -1 : DcCard_Open(devname);
    int oflag;
    if ((flag & (FREAD | FWRITE)) == (FREAD | FWRITE)) {
        oflag = O_RDWR;
    } else if (flag & (FWRITE | FCREAT)) {
        oflag = O_WRONLY;
    } else {
        oflag = O_RDONLY;
    }
    if (flag & FAPPEND) {
        oflag |= O_APPEND;
    }
    if (flag & FCREAT) {
        oflag |= O_CREAT | O_TRUNC;
    }
    if (flag & FTRUNC) {
        oflag |= O_TRUNC;
    }
    char path[0x100];
    Psyz_AdjustPath(path, devname, sizeof(path));
    int fd = open(path, oflag, 0666);
    if (fd < 0) {
        WARNF("failed to open '%s' (mapped from '%s')", path, devname);
    }
    return fd;
}

int psyz_close(int fd) {
    if (fd >= DC_CARD_FD) {
        DcCard_Close(fd);
        return 0;
    }
    return close(fd);
}

unsigned long psyz_lseek(int fd, unsigned int offset, int flag) {
    if (fd >= DC_CARD_FD) // the game only seeks from the start
        return (unsigned long)(flag == SEEK_SET ? DcCard_Seek(fd, (int)offset) : -1);
    return (unsigned long)lseek(fd, (off_t)offset, flag);
}

long psyz_read(long fd, void* buf, long n) {
    return fd >= DC_CARD_FD ? DcCard_Read((int)fd, buf, (int)n) : read((int)fd, buf, n);
}

int psyz_write(int fd, char* buf, int n) { return write(fd, buf, n); }

long psyz_ioctl(int fd, int com, int arg) {
    (void)fd;
    (void)com;
    (void)arg;
    NOT_IMPLEMENTED;
    return -1;
}
