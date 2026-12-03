#include "../common/io.h"
#include <string.h>
#define BUF_SIZE 8192
#define TOK_SIZE 128
#define MAX_COMMANDS 64
int main(void) {
    char *buf = NULL;
    size_t capacity = 0;
    int interactive = isatty(STDIN_FILENO);
    for (;;) {
        if (interactive) {
            printf("myshell$ ");
            fflush(stdout);
        }
        if (getline(&buf, &capacity, stdin) < 0)
            break;
        char *commands[MAX_COMMANDS][TOK_SIZE];
        int nc = 0, bad = 0;
        char *part = buf;
        for (;;) {
            char *bar = strchr(part, '|');
            if (bar)
                *bar = '\0';
            char *save = NULL;
            int na = 0;
            char *t = strtok_r(part, " \t\r\n", &save);
            if (!t) {
                if (nc || bar)
                    bad = 1;
                break;
            }
            if (nc == MAX_COMMANDS) {
                bad = 1;
                break;
            }
            while (t) {
                if (na == TOK_SIZE - 1) {
                    bad = 1;
                    break;
                }
                commands[nc][na++] = t;
                t = strtok_r(NULL, " \t\r\n", &save);
            }
            commands[nc][na] = NULL;
            nc++;
            if (bad || !bar)
                break;
            part = bar + 1;
        }
        if (bad) {
            fprintf(stderr, "Invalid or too long pipeline\n");
            continue;
        }
        if (!nc)
            continue;
        if (nc == 1 && !strcmp(commands[0][0], "myexit"))
            break;
        if (nc == 1 && !strcmp(commands[0][0], "cd")) {
            if (chdir(commands[0][1] ? commands[0][1] : getenv("HOME")))
                perror("cd");
            continue;
        }
        pid_t ids[MAX_COMMANDS];
        int made = 0, prev = -1;
        for (int i = 0; i < nc; i++) {
            int next[2] = {-1, -1};
            if (i + 1 < nc && pipe(next)) {
                perror("pipe");
                break;
            }
            pid_t pid = fork();
            if (pid < 0) {
                perror("fork");
                if (next[0] >= 0) {
                    close(next[0]);
                    close(next[1]);
                }
                break;
            }
            if (!pid) {
                if (prev >= 0 && dup2(prev, STDIN_FILENO) < 0)
                    _exit(1);
                if (next[1] >= 0 && dup2(next[1], STDOUT_FILENO) < 0)
                    _exit(1);
                if (prev >= 0)
                    close(prev);
                if (next[0] >= 0)
                    close(next[0]);
                if (next[1] >= 0)
                    close(next[1]);
                execvp(commands[i][0], commands[i]);
                perror("execvp");
                _exit(127);
            }
            ids[made++] = pid;
            if (prev >= 0)
                close(prev);
            if (next[1] >= 0)
                close(next[1]);
            prev = next[0];
        }
        if (prev >= 0)
            close(prev);
        if (made < nc)
            for (int i = 0; i < made; i++)
                kill(ids[i], SIGTERM);
        for (int i = 0; i < made; i++)
            wait_ok(ids[i]);
    }
    free(buf);
    return 0;
}
