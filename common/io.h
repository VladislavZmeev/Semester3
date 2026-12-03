#ifndef STUDY_IO_H
#define STUDY_IO_H
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
static inline void die(const char *s) {
    perror(s);
    exit(1);
}
static inline long number(const char *s, long lo, long hi) {
    char *end;
    errno = 0;
    long n = strtol(s, &end, 10);
    if (errno || end == s || *end || n < lo || n > hi) {
        fprintf(stderr, "Invalid number: %s\n", s);
        exit(1);
    }
    return n;
}
static inline int write_all(int fd, const void *buf, size_t count) {
    const char *p = buf;
    while (count) {
        ssize_t n = write(fd, p, count);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            if (!n)
                errno = EIO;
            return -1;
        }
        p += n;
        count -= (size_t)n;
    }
    return 0;
}
static inline int copy_fd(int src, int dst) {
    char buf[65536];
    for (;;) {
        ssize_t n = read(src, buf, sizeof buf);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0)
            return -1;
        if (!n)
            return 0;
        if (write_all(dst, buf, (size_t)n))
            return -1;
    }
}
static inline int wait_ok(pid_t pid) {
    int st;
    pid_t r;
    do {
        r = waitpid(pid, &st, 0);
    } while (r < 0 && errno == EINTR);
    return r < 0 || !WIFEXITED(st) || WEXITSTATUS(st) != 0;
}
#endif
