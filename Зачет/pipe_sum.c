#include <stdio.h>
#include <stdlib.h>       // malloc, free, rand, srand
#include <time.h>        // time
#include <sys/types.h>  // pid_t
#include <unistd.h>    // fork, pipe, read, write, close
#include <errno.h>
#include <sys/wait.h>

int write_all(int fd, const void *buffer, size_t size);
ssize_t read_full(int fd, void *buffer, size_t size);

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        printf("Напишите одно значение M\n");
        return 1;
    }

    char *end;
    long M = strtol(argv[1], &end, 10);
    // end укажет на первый символ, который не удалось преобразовать.
    if (end == argv[1]) // число вообще не прочитано
    {
        perror("число вообще не прочитано\n");
        return 1;
    }
    if (*end != '\0')
    {
        perror("После числа есть посторонние символы");
        return 1;
    }
    if (M <= 0)
    {
        perror("Давай по новой, Миша, все фигня\n");
        return 1;
    }

    int *array = malloc(M * sizeof(*array));
    if (array == NULL)
    {
        perror("ошибка выделения памяти\n");
        return 1;
    }

    srand((unsigned int)time(NULL));
    for (long i = 0; i < M; i++)
    {
        array[i] = rand() % 1000;
    }

    int to_child[2][2];
    int to_parent[2][2];
    pid_t pids[2];
    for (int i = 0; i < 2; i++)
    {
        if (pipe(to_child[i]) == -1)
        {
            perror("child pipe Error\n");
            for (int j = 0; j < i; j++)
            {
                close(to_child[j][0]);
                close(to_child[j][1]);
                close(to_parent[j][0]);
                close(to_parent[j][1]);
            }
            free(array);
            return 1;
        }
        if (pipe(to_parent[i]) == -1)
        {
            perror("Parent pipe Error\n");
            close(to_child[i][0]);
            close(to_child[i][1]);
            for (int j = 0; j < i; j++)
            {
                close(to_child[j][0]);
                close(to_child[j][1]);
                close(to_parent[j][0]);
                close(to_parent[j][1]);
            }
            free(array);
            return 1;
        }
    }

    for (int i = 0; i < 2; i++)
    {
        pids[i] = fork();
        if (pids[i] == -1)
        {
            perror("fork() error\n");
            for (int j = 0; j < 2; j++)
            {
                close(to_child[j][0]);
                close(to_child[j][1]);
                close(to_parent[j][0]);
                close(to_parent[j][1]);
            }
            for (int j = 0; j < i; j++)
            {
                while (waitpid(pids[j], NULL, 0) == -1 && errno == EINTR) {}
            }
            free(array);
            return 1;
        }

        if (pids[i] == 0) //ребенок
        {
            for (int j = 0; j < 2; j++)
            {
                close(to_child[j][1]);
                close(to_parent[j][0]);
                if (j != i)
                {
                    close(to_child[j][0]);
                    close(to_parent[j][1]);
                }
            }

            long long child_sum = 0;
            int value;

            while(1)
            {
                ssize_t n = read_full(to_child[i][0], &value, sizeof(value));

                if (n == (ssize_t)sizeof(value))
                {
                    child_sum += value;
                    continue;
                }
                else if (n == 0) // нормальный EOF между числами
                {
                    break;
                }
                else if (n > 0 && n < (ssize_t)sizeof(value)) // EOF посреди числа
                {
                    fprintf(stderr, "EOF посреди числа\n");
                    close(to_child[i][0]);
                    close(to_parent[i][1]);
                    free(array);
                    return 1;
                }
                else if (n == -1)
                {
                    perror("Ошибка чтения\n");
                    close(to_child[i][0]);
                    close(to_parent[i][1]);
                    free(array);
                    return 1;
                }
            }

            close(to_child[i][0]);
            int m = write_all(to_parent[i][1], &child_sum, sizeof(child_sum));
            if (m == -1)
            {
                perror("Ошибка записи\n");
            }
            close(to_parent[i][1]);
            free(array);
            return m == -1 ? 1 : 0;
        }
    }

    //родитель
    for (int i = 0; i < 2; i++)
    {
        close(to_child[i][0]);
        close(to_parent[i][1]);
    }

    int error = 0;
    for (int i = 0; i < 2; i++)
    {
        int w = write_all(to_child[i][1], array, M * sizeof(*array));
        if (w == -1)
        {
            perror("Ошибка записи\n");
            error = 1;
        }
        close(to_child[i][1]);
    }

    long long sums[2];
    for (int i = 0; i < 2; i++)
    {
        ssize_t n = read_full(to_parent[i][0], &sums[i], sizeof(sums[i]));
        if (n == -1)
        {
            perror("Ошибка чтения суммы\n");
            error = 1;
        }
        else if (n != (ssize_t)sizeof(sums[i]))
        {
            fprintf(stderr, "Неполная сумма от ребенка %d\n", i);
            error = 1;
        }
        close(to_parent[i][0]);
    }

    for (int i = 0; i < 2; i++)
    {
        int status = 0;
        pid_t waited;
        do
        {
            waited = waitpid(pids[i], &status, 0);
        } while (waited == -1 && errno == EINTR);

        if (waited == -1)
        {
            perror("waitpid\n");
            error = 1;
        }
        else if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        {
            fprintf(stderr, "Ребенок %d завершился с ошибкой\n", i);
            error = 1;
        }
    }

    if (!error)
    {
        printf("Суммы: %lld и %lld\n", sums[0], sums[1]);
        if (sums[0] == sums[1])
        {
            printf("Суммы совпадают\n");
        }
        else
        {
            printf("Суммы не совпадают\n");
            error = 1;
        }
    }
    free(array);
    return error;
}

int write_all(int fd, const void *buffer, size_t size)
{
    const char *p = buffer;
    size_t sent = 0;
    while (sent < size)
    {
        ssize_t n = write(fd, p + sent, size - sent);
        if (n > 0)
        {
            sent += n;
        }
        else if (n == -1 && errno == EINTR)
        {
            continue;
        }
        else
        {
            return -1;
        }
    }
    return 0;
}

ssize_t read_full(int fd, void *buffer, size_t size)
{
    char *p = buffer;
    size_t received = 0;
    while (received < size)
    {
        ssize_t n = read(fd, p+ received, size - received);
        if (n > 0)
        {
            received += n;
        }
        else if (n == 0)
        {
            return received;
        }
        else if (n == -1 && errno == EINTR)
        {
            continue;
        }
        else
        {
            return -1;
        }
    }
    return received;
}
