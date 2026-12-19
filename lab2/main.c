#define _GNU_SOURCE

#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 5267
#define BACKLOG 13
#define BUFFER_SIZE 4096
#define EMPTY -1

static volatile sig_atomic_t sighup_received;
static volatile sig_atomic_t shutdown_requested;

static void handle_signal(int signal_number) {
    if (signal_number == SIGHUP)
        sighup_received = 1;
    else if (signal_number == SIGTERM)
        shutdown_requested = 1;
}

static int configure_server(int listen_fd) {
    int opt = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        return -1;
    }

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_port = htons(PORT)
    };

    if (bind(listen_fd, (struct sockaddr*)&address, sizeof(address)) == -1) {
        perror("bind");
        return -1;
    }
    if (listen(listen_fd, BACKLOG) == -1) {
        perror("listen");
        return -1;
    }
    return 0;
}

static void read_client_data(int* client_fd) {
    char buffer[BUFFER_SIZE];
    ssize_t n = read(*client_fd, buffer, sizeof(buffer));
    if (n > 0) {
        printf("%zd bytes were received through client connection (fd = %d)\n", n, *client_fd);
        return;
    }
    if (n == -1) {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
            return;
        perror("read");
    }
    close(*client_fd);
    printf("client connection (fd = %d) closed\n", *client_fd);
    *client_fd = EMPTY;
}

static int accept_client(int listen_fd, int* client_fd) {
    int fd = accept4(listen_fd, NULL, NULL, SOCK_NONBLOCK);
    if (fd == -1) {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ||
            errno == ECONNABORTED || errno == EPROTO ||
            errno == ENETDOWN || errno == ENOPROTOOPT || errno == EHOSTDOWN ||
            errno == ENONET || errno == EHOSTUNREACH || errno == EOPNOTSUPP ||
            errno == ENETUNREACH)
            return 0;
        perror("accept4");
        return -1;
    }

    if (*client_fd != EMPTY) {
        close(fd);
        printf("new client connection (fd = %d) closed, client %d already connected\n", fd, *client_fd);
    } else if (fd >= FD_SETSIZE) {
        close(fd);
        fprintf(stderr, "new client connection (fd = %d) closed, fd exceeds select limit\n", fd);
    } else {
        *client_fd = fd;
        printf("new client connection accepted (fd = %d)\n", fd);
    }
    return 0;
}

int main(void) {
    sigset_t block_mask, old_mask;
    sigemptyset(&block_mask);
    sigaddset(&block_mask, SIGHUP);
    sigaddset(&block_mask, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &block_mask, &old_mask) == -1) {
        perror("sigprocmask");
        return EXIT_FAILURE;
    }

    int status = EXIT_FAILURE;
    int listen_fd = EMPTY;
    int client_fd = EMPTY;
    sigset_t wait_mask = old_mask;
    sigdelset(&wait_mask, SIGHUP);
    sigdelset(&wait_mask, SIGTERM);

    struct sigaction action = {0};
    action.sa_handler = handle_signal;
    action.sa_mask = block_mask;
    if (sigaction(SIGHUP, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1) {
        perror("sigaction");
        goto cleanup;
    }

    listen_fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (listen_fd == -1) {
        perror("socket");
        goto cleanup;
    }
    if (listen_fd >= FD_SETSIZE) {
        fprintf(stderr, "server fd exceeds select limit\n");
        goto cleanup;
    }
    if (configure_server(listen_fd) == -1)
        goto cleanup;

    printf("[server initiated]: port = %d | pid = %d\n", PORT, getpid());

    for (;;) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(listen_fd, &read_fds);
        int max_fd = listen_fd;
        if (client_fd != EMPTY) {
            FD_SET(client_fd, &read_fds);
            if (max_fd < client_fd)
                max_fd = client_fd;
        }

        int ready_count = pselect(max_fd + 1, &read_fds, NULL, NULL, NULL, &wait_mask);
        if (ready_count == -1 && errno != EINTR) {
            perror("pselect");
            break;
        }

        if (sighup_received) {
            sighup_received = 0;
            printf("# SIGHUP signal was received\n");
        }
        if (shutdown_requested) {
            printf("# SIGTERM signal was received - finishing main loop...\n");
            status = EXIT_SUCCESS;
            break;
        }
        if (ready_count <= 0)
            continue;

        if (client_fd != EMPTY && FD_ISSET(client_fd, &read_fds))
            read_client_data(&client_fd);
        if (FD_ISSET(listen_fd, &read_fds) && accept_client(listen_fd, &client_fd) == -1)
            break;
    }

cleanup:
    if (client_fd != EMPTY)
        close(client_fd);
    if (listen_fd != EMPTY)
        close(listen_fd);
    if (sigprocmask(SIG_SETMASK, &old_mask, NULL) == -1) {
        perror("sigprocmask");
        return EXIT_FAILURE;
    }
    if (status == EXIT_SUCCESS)
        printf("done.\n");
    return status;
}
