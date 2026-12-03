#include "../common/io.h"
#include <sys/resource.h>
#include <time.h>
int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s COMMAND [ARGS...]\n", argv[0]);
        return 1;
    }
    struct timespec start, end;
    if (clock_gettime(CLOCK_MONOTONIC, &start))
        die("clock_gettime");
    pid_t pid = fork();
    if (pid < 0)
        die("fork");
    if (!pid) {
        execvp(argv[1], argv + 1);
        perror("execvp");
        _exit(127);
    }
    int status;
    struct rusage usage;
    pid_t r;
    do {
        r = wait4(pid, &status, 0, &usage);
    } while (r < 0 && errno == EINTR);
    if (r < 0)
        die("wait4");
    if (clock_gettime(CLOCK_MONOTONIC, &end))
        die("clock_gettime");
    fprintf(stderr, "real: %.6f\nuser: %.6f\nsystem: %.6f\n",
            (double)(end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9,
            usage.ru_utime.tv_sec + usage.ru_utime.tv_usec / 1e6,
            usage.ru_stime.tv_sec + usage.ru_stime.tv_usec / 1e6);
    if (WIFEXITED(status)) {
        fprintf(stderr, "exit code: %d\n", WEXITSTATUS(status));
        return WEXITSTATUS(status);
    }
    fprintf(stderr, "signal: %d\n", WTERMSIG(status));
    return 128 + WTERMSIG(status);
}
