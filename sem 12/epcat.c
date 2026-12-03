#include "../common/io.h"
#include <fcntl.h>
#include <uv.h>
struct route {
    uv_pipe_t in, out;
    uv_write_t request;
    uv_buf_t pending;
};
static int failed;
static void close_route(struct route *r) {
    if (!uv_is_closing((uv_handle_t *)&r->in))
        uv_close((uv_handle_t *)&r->in, NULL);
    if (!uv_is_closing((uv_handle_t *)&r->out))
        uv_close((uv_handle_t *)&r->out, NULL);
}
static void alloc_buffer(uv_handle_t *h, size_t size, uv_buf_t *buf) {
    (void)h;
    (void)size;
    buf->base = malloc(65536);
    buf->len = buf->base ? 65536 : 0;
}
static void on_read(uv_stream_t *, ssize_t, const uv_buf_t *);
static void on_write(uv_write_t *req, int status) {
    struct route *r = req->data;
    free(r->pending.base);
    r->pending.base = NULL;
    if (status < 0) {
        fprintf(stderr, "write: %s\n", uv_strerror(status));
        failed = 1;
        close_route(r);
        return;
    }
    int e = uv_read_start((uv_stream_t *)&r->in, alloc_buffer, on_read);
    if (e < 0) {
        fprintf(stderr, "read_start: %s\n", uv_strerror(e));
        failed = 1;
        close_route(r);
    }
}
static void on_read(uv_stream_t *stream, ssize_t n, const uv_buf_t *buf) {
    struct route *r = stream->data;
    if (n > 0) {
        uv_read_stop(stream);
        r->pending = uv_buf_init(buf->base, (unsigned int)n);
        r->request.data = r;
        int e = uv_write(&r->request, (uv_stream_t *)&r->out, &r->pending, 1, on_write);
        if (e < 0) {
            free(buf->base);
            r->pending.base = NULL;
            failed = 1;
            close_route(r);
        }
        return;
    }
    free(buf->base);
    if (n == 0)
        return;
    if (n != UV_EOF) {
        fprintf(stderr, "read: %s\n", uv_strerror((int)n));
        failed = 1;
    }
    close_route(r);
}
static void close_handle(uv_handle_t *h, void *arg) {
    (void)arg;
    if (!uv_is_closing(h))
        uv_close(h, NULL);
}
int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s N [FILE]\n", argv[0]);
        return 1;
    }
    int n = (int)number(argv[1], 1, 128), k = n - 1;
    signal(SIGPIPE, SIG_IGN);
    int a[127][2], b[127][2];
    for (int i = 0; i < k; i++) {
        a[i][0] = a[i][1] = b[i][0] = b[i][1] = -1;
    }
    int setup = 0;
    for (int i = 0; i < k; i++)
        if (pipe(a[i]) || pipe(b[i])) {
            perror("pipe");
            setup = 1;
            break;
        }
    pid_t ids[128];
    int made = 0;
    if (!setup)
        for (int i = 0; i < n; i++) {
            pid_t pid = fork();
            if (pid < 0) {
                perror("fork");
                setup = 1;
                break;
            }
            if (!pid) {
                int src = i ? b[i - 1][0] : STDIN_FILENO,
                    dst = i == n - 1 ? STDOUT_FILENO : a[i][1];
                for (int j = 0; j < k; j++)
                    for (int x = 0; x < 2; x++) {
                        if (a[j][x] != src && a[j][x] != dst)
                            close(a[j][x]);
                        if (b[j][x] != src && b[j][x] != dst)
                            close(b[j][x]);
                    }
                if (i == 0 && argc == 3) {
                    src = open(argv[2], O_RDONLY);
                    if (src < 0) {
                        perror("open");
                        _exit(1);
                    }
                }
                int rc = copy_fd(src, dst);
                if (rc)
                    perror("worker copy");
                if (src != STDIN_FILENO)
                    close(src);
                if (dst != STDOUT_FILENO)
                    close(dst);
                _exit(rc ? 1 : 0);
            }
            ids[made++] = pid;
        }
    uv_loop_t loop;
    int loop_ready = 0;
    struct route *routes = NULL;
    if (!setup) {
        int e = uv_loop_init(&loop);
        if (e < 0)
            setup = 1;
        else
            loop_ready = 1;
    }
    if (!setup && k) {
        routes = calloc((size_t)k, sizeof *routes);
        if (!routes)
            setup = 1;
    }
    if (!setup)
        for (int i = 0; i < k; i++) {
            close(a[i][1]);
            a[i][1] = -1;
            close(b[i][0]);
            b[i][0] = -1;
            struct route *r = &routes[i];
            int e = uv_pipe_init(&loop, &r->in, 0);
            if (e < 0) {
                setup = 1;
                break;
            }
            e = uv_pipe_init(&loop, &r->out, 0);
            if (e < 0) {
                setup = 1;
                break;
            }
            e = uv_pipe_open(&r->in, a[i][0]);
            if (e < 0) {
                setup = 1;
                break;
            }
            a[i][0] = -1;
            e = uv_pipe_open(&r->out, b[i][1]);
            if (e < 0) {
                setup = 1;
                break;
            }
            b[i][1] = -1;
            r->in.data = r;
            e = uv_read_start((uv_stream_t *)&r->in, alloc_buffer, on_read);
            if (e < 0) {
                setup = 1;
                break;
            }
        }
    if (setup) {
        for (int i = 0; i < made; i++)
            kill(ids[i], SIGTERM);
        if (loop_ready)
            uv_walk(&loop, close_handle, NULL);
    }
    for (int i = 0; i < k; i++)
        for (int x = 0; x < 2; x++) {
            if (a[i][x] >= 0)
                close(a[i][x]);
            if (b[i][x] >= 0)
                close(b[i][x]);
        }
    if (loop_ready) {
        uv_run(&loop, UV_RUN_DEFAULT);
        if (uv_loop_close(&loop))
            failed = 1;
    }
    for (int i = 0; i < made; i++)
        failed |= wait_ok(ids[i]);
    free(routes);
    return failed || setup;
}
