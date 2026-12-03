#include "../common/io.h"
#include <fcntl.h>

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s FILE\n", argv[0]);
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0)
        die("open");
    sigset_t set, old;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    sigaddset(&set, SIGUSR2);
    sigaddset(&set, SIGTERM);
    sigaddset(&set, SIGCHLD);
    if (sigprocmask(SIG_BLOCK, &set, &old))
        die("sigprocmask");
    pid_t parent = getpid(), pid = fork();
    if (pid < 0)
        die("fork");
    if (!pid) {
        int rc = 0;
        unsigned char byte;
        sigset_t ack;
        sigemptyset(&ack);
        sigaddset(&ack, SIGUSR1);
        for (;;) {
            ssize_t n = read(fd, &byte, 1);
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0) {
                rc = 1;
                break;
            }
            if (!n)
                break;
            for (int bit = 7; bit >= 0; bit--) {
                if (kill(parent, (byte & (1u << bit)) ? SIGUSR2 : SIGUSR1))
                    _exit(1);
                siginfo_t info;
                int sign;
                do {
                    sign = sigwaitinfo(&ack, &info);
                } while (sign < 0 && errno == EINTR);
                if (sign < 0 || info.si_pid != parent)
                    _exit(1);
            }
        }
        close(fd);
        if (kill(parent, SIGTERM))
            rc = 1;
        _exit(rc);
    }
    close(fd);
    unsigned char byte = 0;
    int bits = 0, rc = 0;
    for (;;) {
        siginfo_t info;
        int sign = sigwaitinfo(&set, &info);
        if (sign < 0 && errno == EINTR)
            continue;
        if (sign < 0) {
            perror("sigwaitinfo");
            rc = 1;
            break;
        }
        if (info.si_pid != pid)
            continue;
        if (sign == SIGTERM || sign == SIGCHLD) {
            if (bits)
                rc = 1;
            break;
        }
        byte = (unsigned char)((byte << 1) | (sign == SIGUSR2));
        bits++;
        if (bits == 8) {
            if (write_all(STDOUT_FILENO, &byte, 1)) {
                perror("write");
                rc = 1;
                break;
            }
            bits = 0;
            byte = 0;
        }
        if (kill(pid, SIGUSR1)) {
            rc = 1;
            break;
        }
    }
    if (rc)
        kill(pid, SIGKILL);
    rc |= wait_ok(pid);

    struct timespec zero = {0, 0};
    while (sigtimedwait(&set, NULL, &zero) >= 0 || errno == EINTR) {
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return rc;
}
