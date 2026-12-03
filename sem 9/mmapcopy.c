#include "../common/io.h"
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s SRC DST\n", argv[0]);
        return 1;
    }
    int src = open(argv[1], O_RDONLY);
    if (src < 0)
        die("open src");
    struct stat st, dt;
    if (fstat(src, &st))
        die("fstat");
    if (!S_ISREG(st.st_mode) || st.st_size < 0 || (uintmax_t)st.st_size > SIZE_MAX) {
        fprintf(stderr, "Unsupported input\n");
        close(src);
        return 1;
    }
    int dst = open(argv[2], O_RDWR | O_CREAT, 0644);
    if (dst < 0)
        die("open dst");
    if (fstat(dst, &dt))
        die("fstat dst");
    if (!S_ISREG(dt.st_mode) || (st.st_dev == dt.st_dev && st.st_ino == dt.st_ino)) {
        fprintf(stderr, "Destination must be a different regular file\n");
        close(src);
        close(dst);
        return 1;
    }
    if (ftruncate(dst, st.st_size))
        die("ftruncate");
    int rc = 0;
    if (st.st_size) {
        size_t size = (size_t)st.st_size;
        void *s = mmap(NULL, size, PROT_READ, MAP_PRIVATE, src, 0);
        if (s == MAP_FAILED)
            die("mmap src");
        void *d = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, dst, 0);
        if (d == MAP_FAILED)
            die("mmap dst");
        memcpy(d, s, size);
        if (msync(d, size, MS_SYNC)) {
            perror("msync");
            rc = 1;
        }
        munmap(s, size);
        munmap(d, size);
    }
    close(src);
    if (close(dst))
        rc = 1;
    return rc;
}
