#include "../common/io.h"
#include <semaphore.h>
#include <sys/mman.h>
struct shared {
    sem_t mutex;
    long long count;
};
int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s N [iterations]\n", argv[0]);
        return 1;
    }
    int n = (int)number(argv[1], 1, 128);
    long loops = argc == 3 ? number(argv[2], 1, 10000000) : 1000000;
    struct shared *s =
        mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (s == MAP_FAILED)
        die("mmap");
    if (sem_init(&s->mutex, 1, 1))
        die("sem_init");
    s->count = 0;
    pid_t ids[128];
    int made = 0, rc = 0;
    for (int i = 0; i < n; i++) {
        pid_t p = fork();
        if (p < 0) {
            perror("fork");
            rc = 1;
            break;
        }
        if (!p) {
            for (long j = 0; j < loops; j++) {
                while (sem_wait(&s->mutex)) {
                    if (errno != EINTR)
                        _exit(1);
                }
                s->count++;
                if (sem_post(&s->mutex))
                    _exit(1);
            }
            munmap(s, sizeof *s);
            _exit(0);
        }
        ids[made++] = p;
    }
    for (int i = 0; i < made; i++)
        rc |= wait_ok(ids[i]);
    printf("count=%lld expected=%lld\n", s->count, (long long)n * loops);
    rc |= s->count != (long long)n * loops;
    sem_destroy(&s->mutex);
    munmap(s, sizeof *s);
    return rc;
}
