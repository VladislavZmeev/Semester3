#include "../common/io.h"
#include <sys/msg.h>
#include <time.h>
#define READY 1
#define FINISH 2
#define STICK 100
struct message {
    long mtype;
};
static int q;
static void send_event(long type) {
    struct message m = {type};
    int r;
    do {
        r = msgsnd(q, &m, 0, 0);
    } while (r < 0 && errno == EINTR);
    if (r < 0) {
        perror("msgsnd");
        msgctl(q, IPC_RMID, NULL);
        _exit(1);
    }
}
static void receive(long type) {
    struct message m;
    ssize_t r;
    do {
        r = msgrcv(q, &m, 0, type, 0);
    } while (r < 0 && errno == EINTR);
    if (r < 0) {
        perror("msgrcv");
        msgctl(q, IPC_RMID, NULL);
        _exit(1);
    }
}
int main(int argc, char **argv) {
    if (argc > 3) {
        fprintf(stderr, "Usage: %s [runners [lap_ms]]\n", argv[0]);
        return 1;
    }
    int n = argc > 1 ? (int)number(argv[1], 1, 128) : 4;
    long ms = argc > 2 ? number(argv[2], 0, 60000) : 1000;
    q = msgget(IPC_PRIVATE, IPC_CREAT | 0600);
    if (q < 0)
        die("msgget");
    fflush(NULL);
    pid_t ids[129];
    int made = 0, rc = 0;
    for (int i = 0; i <= n; i++) {
        pid_t p = fork();
        if (p < 0) {
            perror("fork");
            rc = 1;
            msgctl(q, IPC_RMID, NULL);
            break;
        }
        if (!p) {
            if (i == 0) {
                for (int j = 0; j < n; j++)
                    receive(READY);
                struct timespec a, b;
                clock_gettime(CLOCK_MONOTONIC, &a);
                send_event(STICK + 1);
                receive(FINISH);
                clock_gettime(CLOCK_MONOTONIC, &b);
                dprintf(1, "Finish: %.6f seconds\n",
                        (double)(b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9);
            } else {
                send_event(READY);
                receive(STICK + i);
                struct timespec t = {ms / 1000, (ms % 1000) * 1000000};
                while (nanosleep(&t, &t) && errno == EINTR) {
                }
                dprintf(1, "Runner %d finished\n", i);
                send_event(i == n ? FINISH : STICK + i + 1);
            }
            _exit(0);
        }
        ids[made++] = p;
    }
    for (int i = 0; i < made; i++)
        rc |= wait_ok(ids[i]);
    if (msgctl(q, IPC_RMID, NULL) < 0 && errno != EINVAL && errno != EIDRM) {
        perror("msgctl");
        rc = 1;
    }
    return rc;
}
