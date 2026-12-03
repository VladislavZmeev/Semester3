#include <stdio.h>
static int copy(FILE *f) {
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        size_t off = 0;
        while (off < n) {
            size_t w = fwrite(buf + off, 1, n - off, stdout);
            if (!w)
                return 1;
            off += w;
        }
    }
    return ferror(f) != 0;
}
int main(int argc, char **argv) {
    int rc = 0;
    if (argc == 1)
        rc = copy(stdin);
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        if (!f) {
            perror(argv[i]);
            rc = 1;
            continue;
        }
        rc |= copy(f);
        if (fclose(f))
            rc = 1;
    }
    if (fflush(stdout))
        rc = 1;
    if (rc)
        fprintf(stderr, "cat: I/O error\n");
    return rc;
}
