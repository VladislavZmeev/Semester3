#include "../common/io.h"
#include <pthread.h>
#include <string.h>
#include <time.h>

struct plate {
    int id, stage, busy;
    char recipe[80];
};
struct monitor {
    pthread_mutex_t m;
    pthread_cond_t changed;
    struct plate *plates;
    int *boxes;
    int P, W, S, Q, N, started, produced, delivered, head, count;
};
static struct monitor mon;
static void check(int e) {
    if (e) {
        errno = e;
        die("pthread");
    }
}
static void *cook(void *arg) {
    (void)arg;
    for (;;) {
        check(pthread_mutex_lock(&mon.m));
        int slot = -1;
        for (;;) {
            if (mon.produced == mon.N) {
                check(pthread_mutex_unlock(&mon.m));
                return NULL;
            }
            for (int i = 0; i < mon.W; i++)
                if (!mon.plates[i].busy && (mon.plates[i].id || mon.started < mon.N)) {
                    slot = i;
                    break;
                }
            if (slot >= 0)
                break;
            check(pthread_cond_wait(&mon.changed, &mon.m));
        }
        struct plate *p = &mon.plates[slot];
        if (!p->id) {
            p->id = ++mon.started;
            p->stage = 0;
            p->recipe[0] = '\0';
        }
        p->busy = 1;
        check(pthread_mutex_unlock(&mon.m));
        struct timespec delay = {0, 1000000};
        nanosleep(&delay, NULL);
        check(pthread_mutex_lock(&mon.m));
        const char *steps[] = {"base", "+filling", "+sauce", "+bake", "+pack"};
        strcat(p->recipe, steps[p->stage++]);
        if (p->stage == 5) {
            while (mon.count == mon.S)
                check(pthread_cond_wait(&mon.changed, &mon.m));
            mon.boxes[(mon.head + mon.count) % mon.S] = p->id;
            mon.count++;
            mon.produced++;
            printf("ready %d %s\n", p->id, p->recipe);
            p->id = 0;
        }
        p->busy = 0;
        check(pthread_cond_broadcast(&mon.changed));
        check(pthread_mutex_unlock(&mon.m));
    }
}
static void *courier(void *arg) {
    (void)arg;
    check(pthread_mutex_lock(&mon.m));
    while (mon.delivered < mon.N) {
        while (mon.count < mon.Q && mon.produced < mon.N)
            check(pthread_cond_wait(&mon.changed, &mon.m));
        int take = mon.count < mon.Q ? mon.count : mon.Q;
        for (int i = 0; i < take; i++) {
            printf("delivered %d\n", mon.boxes[mon.head]);
            mon.head = (mon.head + 1) % mon.S;
            mon.count--;
            mon.delivered++;
        }
        check(pthread_cond_broadcast(&mon.changed));
    }
    check(pthread_mutex_unlock(&mon.m));
    return NULL;
}
int main(int argc, char **argv) {
    if (argc != 6) {
        fprintf(stderr, "Usage: %s cooks places warehouse batch pizzas\n", argv[0]);
        return 1;
    }
    mon.P = (int)number(argv[1], 1, 128);
    mon.W = (int)number(argv[2], 1, 1024);
    mon.S = (int)number(argv[3], 1, 10000);
    mon.Q = (int)number(argv[4], 1, mon.S);
    mon.N = (int)number(argv[5], 1, 1000000);
    mon.plates = calloc((size_t)mon.W, sizeof *mon.plates);
    mon.boxes = calloc((size_t)mon.S, sizeof *mon.boxes);
    pthread_t *workers = calloc((size_t)mon.P, sizeof *workers);
    if (!mon.plates || !mon.boxes || !workers)
        die("calloc");
    check(pthread_mutex_init(&mon.m, NULL));
    check(pthread_cond_init(&mon.changed, NULL));
    pthread_t delivery;
    check(pthread_create(&delivery, NULL, courier, NULL));
    for (int i = 0; i < mon.P; i++)
        check(pthread_create(&workers[i], NULL, cook, NULL));
    for (int i = 0; i < mon.P; i++)
        check(pthread_join(workers[i], NULL));
    check(pthread_join(delivery, NULL));
    printf("produced=%d delivered=%d\n", mon.produced, mon.delivered);
    pthread_cond_destroy(&mon.changed);
    pthread_mutex_destroy(&mon.m);
    free(workers);
    free(mon.boxes);
    free(mon.plates);
    return 0;
}
