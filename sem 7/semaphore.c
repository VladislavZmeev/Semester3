#include "../common/io.h"
#include <sys/sem.h>
union semun {
    int val;
};
static int semid;
static int op(unsigned short index, short change, short flags) {
    struct sembuf s = {index, change, flags};
    int r;
    do {
        r = semop(semid, &s, 1);
    } while (r < 0 && errno == EINTR);
    return r;
}
int main(int argc, char **argv) {
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [N]\n", argv[0]);
        return 1;
    }
    int n = argc == 2 ? (int)number(argv[1], 1, 128) : 5;
    semid = semget(IPC_PRIVATE, 2, IPC_CREAT | 0600);
    if (semid < 0)
        die("semget");
    union semun arg;
    arg.val = 1;
    if (semctl(semid, 0, SETVAL, arg) < 0)
        die("SETVAL");
    arg.val = n;
    if (semctl(semid, 1, SETVAL, arg) < 0)
        die("SETVAL");
    pid_t ids[128];
    int made = 0, rc = 0;
    for (int i = 0; i < n; i++) {
        pid_t p = fork();
        if (p < 0) {
            perror("fork");
            rc = 1;
            semctl(semid, 0, IPC_RMID);
            break;
        }
        if (!p) {
            if (op(1, -1, 0) || op(1, 0, 0) || op(0, -1, SEM_UNDO))
                _exit(1);
            char text[32];
            int len = snprintf(text, sizeof text, "%d", i);
            int bad = write_all(1, "Process ", 8) || write_all(1, text, (size_t)len) ||
                      write_all(1, ": Hello\n", 8);
            if (op(0, 1, SEM_UNDO))
                bad = 1;
            _exit(bad ? 1 : 0);
        }
        ids[made++] = p;
    }
    for (int i = 0; i < made; i++)
        rc |= wait_ok(ids[i]);
    if (semctl(semid, 0, IPC_RMID) < 0 && errno != EINVAL && errno != EIDRM)
        rc = 1;
    return rc;
}
