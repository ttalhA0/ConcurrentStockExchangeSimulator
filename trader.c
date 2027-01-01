#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <limits.h>
#include <errno.h>
#include <sys/select.h>
#include <signal.h>

#include "error/my_error.h"
#include "communication.h"


int main(int argc, char *argv[]) {
    int quit_flag = 0;

    if (argc != 4) {
        fprintf(stderr, "Usage: %s <server_ip> <tcp_port> <username>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    char *server_ip = argv[1];
    char *endptr;
        
    long port_val = strtol(argv[2], &endptr, 10);
    
    if (*endptr != '\0' || port_val < 1 || port_val > 65535) {
        fprintf(stderr, "Invalid port: '%s'.\n", argv[2]);
        exit(EXIT_FAILURE);
    }
    int tcp_port = (int)port_val;
    char *username = argv[3];

    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        terminate_with_error(errno, "Socket cannot be created");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(tcp_port);

    if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) <= 0) {
        fprintf(stderr, "Invalid IP address: %s\n", server_ip);
        close(sock_fd);
        exit(EXIT_FAILURE);
    }

    if (connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        terminate_with_error(errno, "Cannot connect to server");
        close(sock_fd);
        exit(EXIT_FAILURE);
    }

    printf("[TRADER %s] CONNECTED server=%s:%d\n", username, server_ip, tcp_port);
    fflush(stdout);

    write_join_trader(sock_fd, username);

    fd_set read_fds;
    int max_fd = sock_fd;

    char send_buf[512];
    char recv_buf[1024];
    ssize_t read_bytes;

    printf("> ");
    fflush(stdout);

    while (!quit_flag) {
        FD_ZERO(&read_fds);
        FD_SET(sock_fd, &read_fds);
        FD_SET(0, &read_fds);

        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);

        if (activity < 0) {
            if (errno == EINTR) {
                if (quit_flag) break;
                continue;
            }
            terminate_with_error(errno, "Select error");
            break;
        }

        if (quit_flag) break;

        if (FD_ISSET(0, &read_fds)) {
            memset(send_buf, 0, sizeof(send_buf));
            if (fgets(send_buf, sizeof(send_buf), stdin) != NULL) {
                send_buf[strcspn(send_buf, "\r\n")] = '\0';

                if (strlen(send_buf) > 0) {
                    printf("[TRADER %s] SENT %s\n", username, send_buf);
                    fflush(stdout);

                    char protocol_msg[515];
                    snprintf(protocol_msg, sizeof(protocol_msg), "%s\n", send_buf);
                    send_all(sock_fd, protocol_msg, strlen(protocol_msg));
                } else {
                    printf("> ");
                    fflush(stdout);
                }
            }
            else {
                // CTRL-D SIGNAL
                quit_flag = 1;
            }
        }

        if (FD_ISSET(sock_fd, &read_fds)) {
            memset(recv_buf, 0, 512);
            read_bytes = read(sock_fd, recv_buf, 511);

            if (read_bytes < 0) {
                perror("Read was failed");
                break;
            } 
            else if (read_bytes == 0) {
                printf("[TRADER %s] DISCONNECTED reason=shutdown\n", username);
                fflush(stdout);
                break;
            }

            recv_buf[read_bytes] = '\0';
            recv_buf[strcspn(recv_buf, "\r\n")] = 0;

            printf("[TRADER %s] RECEIVED %s\n", username, recv_buf);
            fflush(stdout);

            if (strcmp(recv_buf, "OK QUIT") == 0) {
                printf("[TRADER %s] DISCONNECTED reason=QUIT\n", username);
                fflush(stdout);
                break;
            }
            else if (strcmp(recv_buf, "SERVER SHUTDOWN") == 0) {
                printf("[TRADER %s] DISCONNECTED reason=shutdown\n", username);
                fflush(stdout);
                break;
            }

            printf("> ");
            fflush(stdout);
        }
    }

    // On EOF (Ctrl+D): send QUIT before exiting
    if (quit_flag) {
        char *quit_msg = "QUIT\n";
        send_all(sock_fd, quit_msg, strlen(quit_msg));
        printf("\n[TRADER %s] SENT QUIT\n", username);
        fflush(stdout);

        // Wait briefly for OK QUIT response
        struct timeval wait_tv;
        wait_tv.tv_sec = 2;
        wait_tv.tv_usec = 0;
        fd_set wait_fds;
        FD_ZERO(&wait_fds);
        FD_SET(sock_fd, &wait_fds);
        if (select(sock_fd + 1, &wait_fds, NULL, NULL, &wait_tv) > 0) {
            read_bytes = read(sock_fd, recv_buf, 511);
            if (read_bytes > 0) {
                recv_buf[read_bytes] = '\0';
                recv_buf[strcspn(recv_buf, "\r\n")] = 0;
                printf("[TRADER %s] RECEIVED %s\n", username, recv_buf);
                fflush(stdout);
            }
        }
        printf("[TRADER %s] DISCONNECTED reason=QUIT\n", username);
        fflush(stdout);
    }

    close(sock_fd);
    return 0;
}