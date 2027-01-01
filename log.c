#include "log.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>


void log_server_started(int fd, int tcp_port, int udp_port, int stocks) {
    char message[128];

    snprintf(message, sizeof(message), "[SERVER] SERVER_START tcp_port=%d udp_port=%d stocks=%d\n",
                                    tcp_port, udp_port, stocks);

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}

void log_client_connected(int fd, int client_fd, const char* ip) {
    char message[128];
    
    snprintf(message, sizeof(message), "[SERVER] CLIENT_CONNECTED fd=%d ip=%s\n", client_fd, ip);

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}

void log_join(int fd, char* username, client_type c_type, int client_fd) {
    char message[128];
    char type_str[16];

    if (c_type == TRADER)
        snprintf(type_str, sizeof(type_str), "TRADER");
    else if (c_type == ANALYST)
        snprintf(type_str, sizeof(type_str), "ANALYST");

    snprintf(message, sizeof(message), "[SERVER] JOIN username=%s type=%s fd=%d\n", username, type_str, client_fd);

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}

void log_buy(int fd, char* trader, char* symbol, int qty, long long old_price, long long new_price) {
    char message[128];
    
    snprintf(message, sizeof(message), "[SERVER] BUY trader=%s symbol=%s qty=%d old_price=%.2lf new_price=%.2lf\n",
                                        trader, symbol, qty, old_price / 100.00, new_price / 100.00);

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}

void log_sell(int fd, char* trader, char* symbol, int qty, long long old_price, long long new_price) {
    char message[128];
    
    snprintf(message, sizeof(message), "[SERVER] SELL trader=%s symbol=%s qty=%d old_price=%.2lf new_price=%.2lf\n",
                                        trader, symbol, qty, old_price / 100.00, new_price / 100.00);

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}

void log_price_broadcast(int fd, char* trigger) {
    char message[128];
    
    snprintf(message, sizeof(message), "[SERVER] PRICE_BROADCAST trigger=%s\n", trigger);

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}

void log_client_disconnected(int fd, char* username, const char* reason) {
    char message[128];
    
    snprintf(message, sizeof(message), "[SERVER] CLIENT_DISCONNECTED username=%s reason=%s\n",
                                        username, reason);

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}

void log_shutdown(int fd) {
    char message[128];
    
    snprintf(message, sizeof(message), "[SERVER] SHUTDOWN signal=SIGINT\n");

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}

void log_cleanup_done(int fd) {
    char message[128];
    
    snprintf(message, sizeof(message), "[SERVER] CLEANUP_DONE clients=0\n");

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}

void log_broadcast(int fd, char* trigger) {
    char message[128];

    snprintf(message, sizeof(message), "[SERVER] PRICE_BROADCAST trigger=%s\n", trigger);

    write(STDOUT_FILENO, message, strlen(message));
    write(fd, message, strlen(message));
}