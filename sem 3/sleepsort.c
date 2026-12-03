#include "../common/io.h"
int main(int argc, char **argv) {
    if (argc < 2 || argc > 129) {
        fprintf(stderr, "Usage: %s NUMBERS (0..60)\n", argv[0]);
        return 1;
    }
    unsigned values[128];
    pid_t ids[128];
    for (int i = 1; i < argc; i++)
        values[i - 1] = (unsigned)number(argv[i], 0, 60);
    int made = 0, rc = 0;
    for (int i = 1; i < argc; i++) {
        pid_t p = fork();
        if (p < 0) {
            perror("fork");
            rc = 1;
            break;
        }
        if (!p) {
            unsigned left = values[i - 1];
            while (left)
                left = sleep(left);
            dprintf(1, "%u\n", values[i - 1]);
            _exit(0);
        }
        ids[made++] = p;
    }
    for (int i = 0; i < made; i++)
        rc |= wait_ok(ids[i]);
    return rc;
}
