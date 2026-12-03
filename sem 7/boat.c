#include "../common/io.h"
#include <semaphore.h>
#include <sys/mman.h>
#define MAX_PEOPLE 128
struct state {
    sem_t gangway, mutex, boarded, exited, board[MAX_PEOPLE], leave[MAX_PEOPLE];
    int queue[MAX_PEOPLE], head, tail, stop;
};
static void P(sem_t *s) {
    while (sem_wait(s)) {
        if (errno != EINTR)
            _exit(1);
    }
}
static void V(sem_t *s) {
    if (sem_post(s))
        _exit(1);
}
int main(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "Usage: %s people seats gangway trips\n", argv[0]);
        return 1;
    }
    int n = (int)number(argv[1], 1, MAX_PEOPLE), m = (int)number(argv[2], 1, n),
        k = (int)number(argv[3], 1, n), trips = (int)number(argv[4], 1, 10000);
    struct state *s =
        mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (s == MAP_FAILED)
        die("mmap");
    if (sem_init(&s->gangway, 1, (unsigned)k) || sem_init(&s->mutex, 1, 1) ||
        sem_init(&s->boarded, 1, 0) || sem_init(&s->exited, 1, 0))
        die("sem_init");
    for (int i = 0; i < n; i++) {
        s->queue[i] = i;
        if (sem_init(&s->board[i], 1, 0) || sem_init(&s->leave[i], 1, 0))
            die("sem_init");
    }
    s->head = s->tail = s->stop = 0;
    pid_t ids[MAX_PEOPLE];
    int made = 0, rc = 0;
    for (int i = 0; i < n; i++) {
        pid_t p = fork();
        if (p < 0) {
            perror("fork");
            rc = 1;
            break;
        }
        if (!p) {
            for (;;) {
                P(&s->board[i]);
                P(&s->mutex);
                int stop = s->stop;
                V(&s->mutex);
                if (stop)
                    break;
                P(&s->gangway);
                dprintf(1, "board %d\n", i);
                V(&s->gangway);
                V(&s->boarded);
                P(&s->leave[i]);
                P(&s->gangway);
                dprintf(1, "leave %d\n", i);
                V(&s->gangway);
                P(&s->mutex);
                s->queue[s->tail] = i;
                s->tail = (s->tail + 1) % n;
                V(&s->mutex);
                V(&s->exited);
            }
            munmap(s, sizeof *s);
            _exit(0);
        }
        ids[made++] = p;
    }
    if (!rc)
        for (int t = 0; t < trips; t++) {
            int group[MAX_PEOPLE];
            P(&s->mutex);
            for (int j = 0; j < m; j++) {
                group[j] = s->queue[s->head];
                s->head = (s->head + 1) % n;
            }
            V(&s->mutex);
            for (int j = 0; j < m; j++)
                V(&s->board[group[j]]);
            for (int j = 0; j < m; j++)
                P(&s->boarded);
            dprintf(1, "sail %d passengers=%d\n", t + 1, m);
            for (int j = 0; j < m; j++)
                V(&s->leave[group[j]]);
            for (int j = 0; j < m; j++)
                P(&s->exited);
        }
    P(&s->mutex);
    s->stop = 1;
    V(&s->mutex);
    for (int i = 0; i < made; i++)
        V(&s->board[i]);
    for (int i = 0; i < made; i++)
        rc |= wait_ok(ids[i]);
    for (int i = 0; i < n; i++) {
        sem_destroy(&s->board[i]);
        sem_destroy(&s->leave[i]);
    }
    sem_destroy(&s->gangway);
    sem_destroy(&s->mutex);
    sem_destroy(&s->boarded);
    sem_destroy(&s->exited);
    munmap(s, sizeof *s);
    return rc;
}
