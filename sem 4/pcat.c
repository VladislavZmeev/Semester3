#include "../common/io.h"
#include <fcntl.h>
int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s FILE\n", argv[0]);
        return 1;
    }
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0)
        die("open");
    int p[2];
    if (pipe(p))
        die("pipe");
    signal(SIGPIPE, SIG_IGN);
    pid_t pid = fork();
    if (pid < 0)
        die("fork");
    if (!pid) {
        close(p[0]);
        int rc = copy_fd(fd, p[1]);
        if (rc)
            perror("copy");
        close(fd);
        close(p[1]);
        _exit(rc ? 1 : 0);
    }
    close(fd);
    close(p[1]);
    int rc = copy_fd(p[0], 1);
    if (rc)
        perror("copy");
    close(p[0]);
    return (rc != 0) | wait_ok(pid);
}
