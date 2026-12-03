#include "../common/io.h"
#include <fcntl.h>
int main(int argc, char **argv) {
    int rc = 0;
    if (argc == 1) {
        if (copy_fd(0, 1)) {
            perror("copy");
            return 1;
        }
        return 0;
    }
    for (int i = 1; i < argc; i++) {
        int fd = open(argv[i], O_RDONLY);
        if (fd < 0) {
            perror(argv[i]);
            rc = 1;
            continue;
        }
        if (copy_fd(fd, 1)) {
            perror("copy");
            rc = 1;
        }
        if (close(fd))
            rc = 1;
    }
    return rc;
}
