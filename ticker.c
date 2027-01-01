#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <errno.h>
#include <signal.h>

#include "error/my_error.h"

volatile sig_atomic_t shutdown_flag = 0;

void sigint_handler(int sig) {
    (void)sig;
    shutdown_flag = 1;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <udp_port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int udp_port = atoi(argv[1]);
    int udp_sock;
    struct sockaddr_in listen_addr;
    char buffer[1024];

    // Setup signal handler
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);

    // Open UDP socket
    if ((udp_sock = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        terminate_with_error(errno, "UDP socket cannot be opened");
    }

    int reuse = 1;
    if (setsockopt(udp_sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        perror("Failed to set SO_REUSEADDR");
    }

    memset(&listen_addr, 0, sizeof(listen_addr));
    listen_addr.sin_family = AF_INET;
    listen_addr.sin_port = htons(udp_port);
    listen_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    // Bind
    if (bind(udp_sock, (struct sockaddr *)&listen_addr, sizeof(listen_addr)) < 0) {
        close(udp_sock);
        terminate_with_error(errno, "Bind process was failed");
    }

    printf("[TICKER] LISTENING udp_port=%d\n", udp_port);

    // Main loop
    while (!shutdown_flag) {
        memset(buffer, 0, sizeof(buffer));
        
        // Get message
        ssize_t recv_len = recvfrom(udp_sock, buffer, sizeof(buffer) - 1, 0, NULL, NULL);
        
        if (recv_len > 0) {
            buffer[recv_len] = '\0';
            
            buffer[strcspn(buffer, "\r\n")] = 0; 
            
            printf("[TICKER] RECEIVED %s\n", buffer);
        }
    }

    close(udp_sock);
    return 0;
}