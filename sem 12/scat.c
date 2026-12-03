#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/sendfile.h>
#include <errno.h>

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        fprintf(stderr, "argc != 2\n");
        return 1;
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd == -1)
    {
        perror("Error: open file");
        return 1;
    }

    while(1)
    {
        ssize_t sf = sendfile(STDOUT_FILENO, fd, NULL, 65536);
        if (sf < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            else
            {
                perror("Error: sendfile");
                close(fd);
                return 1;
            }
        }
        if (sf == 0)
        {
            break;
        }
    }
    close(fd);
}
