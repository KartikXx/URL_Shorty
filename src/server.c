#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "server.h"

#define REQ_BUF 8192

typedef struct {
    int client_fd;
    Shortener* shortener;
} ClientContext;

static void send_response(int fd, const char* status, const char* headers, const char* body) {
    char response[REQ_BUF];
    int body_len = body ? (int)strlen(body) : 0;
    int written = snprintf(
        response,
        sizeof(response),
        "HTTP/1.1 %s\r\n"
        "%s"
        "Content-Length: %d\r\n"
        "Connection: close\r\n\r\n"
        "%s",
        status,
        headers ? headers : "",
        body_len,
        body ? body : ""
    );
    if (written > 0) {
        send(fd, response, (size_t)written, 0);
    }
}

static int parse_request(char* req, char* method, size_t method_sz, char* path, size_t path_sz, char** body) {
    char* line_end = strstr(req, "\r\n");
    if (!line_end) {
        return 1;
    }
    *line_end = '\0';

    if (sscanf(req, "%15s %1023s", method, path) != 2) {
        return 1;
    }

    char* body_start = strstr(line_end + 2, "\r\n\r\n");
    if (body_start) {
        *body = body_start + 4;
    } else {
        *body = NULL;
    }
    (void)method_sz;
    (void)path_sz;
    return 0;
}

static const char* get_query_url(const char* path) {
    const char* q = strchr(path, '?');
    if (!q) {
        return NULL;
    }
    q++;
    if (strncmp(q, "url=", 4) == 0) {
        return q + 4;
    }
    return NULL;
}

static void* handle_client(void* arg) {
    ClientContext* ctx = (ClientContext*)arg;
    int fd = ctx->client_fd;
    Shortener* shortener = ctx->shortener;

    char req[REQ_BUF];
    ssize_t n = recv(fd, req, sizeof(req) - 1, 0);
    if (n <= 0) {
        close(fd);
        free(ctx);
        return NULL;
    }
    req[n] = '\0';

    char method[16] = {0};
    char path[1024] = {0};
    char* body = NULL;

    if (parse_request(req, method, sizeof(method), path, sizeof(path), &body) != 0) {
        send_response(fd, "400 Bad Request", "Content-Type: text/plain\r\n", "Bad request\n");
        close(fd);
        free(ctx);
        return NULL;
    }

    if (strcmp(path, "/health") == 0) {
        send_response(fd, "200 OK", "Content-Type: text/plain\r\n", "ok\n");
    } else if (strncmp(path, "/shorten", 8) == 0 && (strcmp(method, "POST") == 0 || strcmp(method, "GET") == 0)) {
        const char* url = NULL;
        if (strcmp(method, "GET") == 0) {
            url = get_query_url(path);
        } else {
            url = body;
        }

        if (!url || strlen(url) == 0) {
            send_response(fd, "400 Bad Request", "Content-Type: text/plain\r\n", "Missing URL\n");
        } else {
            char* code = shortener_create(shortener, url);
            if (!code) {
                send_response(fd, "500 Internal Server Error", "Content-Type: text/plain\r\n", "Could not shorten URL\n");
            } else {
                char out[64];
                snprintf(out, sizeof(out), "%s\n", code);
                send_response(fd, "200 OK", "Content-Type: text/plain\r\n", out);
                free(code);
            }
        }
    } else if (strcmp(method, "GET") == 0 && strlen(path) > 1) {
        const char* code = path + 1;
        char code_buf[64] = {0};
        size_t i = 0;
        while (code[i] && code[i] != '?' && i < sizeof(code_buf) - 1) {
            code_buf[i] = code[i];
            i++;
        }
        code_buf[i] = '\0';

        char* url = shortener_expand(shortener, code_buf);
        if (!url) {
            send_response(fd, "404 Not Found", "Content-Type: text/plain\r\n", "Code not found\n");
        } else {
            char headers[2300];
            snprintf(headers, sizeof(headers), "Location: %s\r\n", url);
            send_response(fd, "302 Found", headers, "");
            free(url);
        }
    } else {
        send_response(fd, "404 Not Found", "Content-Type: text/plain\r\n", "Not found\n");
    }

    close(fd);
    free(ctx);
    return NULL;
}

int server_run(const char* host, int port, Shortener* shortener) {
    (void)host;
    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(listen_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(listen_fd);
        return 1;
    }

    if (listen(listen_fd, 64) < 0) {
        perror("listen");
        close(listen_fd);
        return 1;
    }

    printf("URL shortener HTTP server listening on %s:%d\n", host ? host : "0.0.0.0", port);
    printf("Endpoints: POST /shorten (body=url), GET /shorten?url=..., GET /{code}, GET /health\n");

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t len = sizeof(client_addr);
        int client_fd = accept(listen_fd, (struct sockaddr*)&client_addr, &len);
        if (client_fd < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("accept");
            continue;
        }

        ClientContext* ctx = (ClientContext*)malloc(sizeof(ClientContext));
        if (!ctx) {
            close(client_fd);
            continue;
        }

        ctx->client_fd = client_fd;
        ctx->shortener = shortener;

        pthread_t tid;
        if (pthread_create(&tid, NULL, handle_client, ctx) != 0) {
            close(client_fd);
            free(ctx);
            continue;
        }
        pthread_detach(tid);
    }

    close(listen_fd);
    return 0;
}