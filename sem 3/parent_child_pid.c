#include "../common/io.h"
int main(void) {
    pid_t pid = fork();
    if (pid < 0)
        die("fork");
    if (!pid) {
        printf("child pid=%ld parent=%ld\n", (long)getpid(), (long)getppid());
        return 0;
    }
    printf("parent pid=%ld child=%ld\n", (long)getpid(), (long)pid);
    return wait_ok(pid);
}
