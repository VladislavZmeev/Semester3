#include "../common/io.h"
int main(void) {
    int p[2];
    if (pipe(p))
        die("pipe");
    pid_t pid = fork();
    if (pid < 0)
        die("fork");
    if (!pid) {
        close(p[0]);
        const char message[] = "Hello, World!\n";
        int rc = write_all(p[1], message, sizeof message - 1);
        close(p[1]);
        _exit(rc ? 1 : 0);
    }
    close(p[1]);
    int rc = copy_fd(p[0], 1);
    close(p[0]);
    return (rc != 0) | wait_ok(pid);
}
