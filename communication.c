#include "communication.h"
#include <string.h>
#include <stdio.h>
#include <unistd.h>

int send_all(int fd, const char *buffer, size_t length) {
    size_t total_sent = 0;
    ssize_t bytes_sent;

    while (total_sent < length) {
        bytes_sent = write(fd, buffer + total_sent, length - total_sent);
        if (bytes_sent <= 0) {
            return -1; 
        }
        total_sent += bytes_sent;
    }
    return 0;
}

void write_err_join(int fd) {
    char *message = "ERR JOIN name_taken\n";
    send_all(fd, message, strlen(message)); 
}

void write_unknown_symbol(int fd) {
    char *message = "ERR UNKNOWN_SYMBOL\n";
    send_all(fd, message, strlen(message));
}

void write_insufficient_shares(int fd) {
    char *message = "ERR INSUFFICIENT_SHARES\n";
    send_all(fd, message, strlen(message));
}

void write_portfolio_empty(int fd) {
    char *message = "OK PORTFOLIO EMPTY\n";
    send_all(fd, message, strlen(message));
}

void write_unauthorized(int fd) {
    char *message = "ERR UNAUTHORIZED\n";
    send_all(fd, message, strlen(message));
}

void write_ok_join(int fd, char* username) {
    char message[32];

    snprintf(message, sizeof(message), "OK JOIN %s\n", username);
    send_all(fd, message, strlen(message));
}

void write_ok_buy(int fd, char* symbol, int qty, long long price) {
    char message[64];

    snprintf(message, sizeof(message), "OK BUY %s %d %.2lf\n", symbol, qty, price / 100.00);
    send_all(fd, message, strlen(message));
}

void write_ok_sell(int fd, char* symbol, int qty, long long price) {
    char message[64];

    snprintf(message, sizeof(message), "OK SELL %s %d %.2lf\n", symbol, qty, price / 100.00);
    send_all(fd, message, strlen(message));
}

void write_ok_portfolio(int fd, char* portfolio) {
    char message[512];
    snprintf(message, sizeof(message), "OK PORTFOLIO %s\n", portfolio);
    send_all(fd, message, strlen(message));
}

void write_ok_quit(int fd) {
    char *message = "OK QUIT\n";
    send_all(fd, message, strlen(message));
}

void write_ok_price(int fd, char* symbol, long long price) {
    char message[48];

    snprintf(message, sizeof(message), "OK PRICE %s %.2lf\n", symbol, price / 100.00);
    send_all(fd, message, strlen(message));
}

void write_ok_report(int fd, char* market) {
    char message[512];

    snprintf(message, sizeof(message), "OK REPORT %s\n", market);
    send_all(fd, message, strlen(message));
}

void write_ok_list(int fd, char* user_list) {
    char message[512];

    snprintf(message, sizeof(message), "OK LIST %s\n", user_list);
    send_all(fd, message, strlen(message));
}

void write_err_unknown(int fd, const char* command) {
    char message[128];
    snprintf(message, sizeof(message), "ERR UNKNOWN %s\n", command);
    send_all(fd, message, strlen(message));
}

void write_err_toolong(int fd) {
    char *message = "ERR TOOLONG\n";
    send_all(fd, message, strlen(message));
}

void write_err_not_joined(int fd) {
    char *message = "ERR NOT_JOINED\n";
    send_all(fd, message, strlen(message));
}

void write_server_shutdown(int fd) {
    char *message = "SERVER SHUTDOWN\n";
    send_all(fd, message, strlen(message));
}

// server broadcast
void broadcast(int udp_sock, char* broadcast_msg, struct sockaddr* sockaddr_ptr, size_t size_sockaddr_in) {
    sendto(udp_sock, broadcast_msg, strlen(broadcast_msg), 0, sockaddr_ptr, size_sockaddr_in);
}

// trader send

void write_join_trader(int fd, char* username) {
    char message[48];
    snprintf(message, sizeof(message), "JOIN TRADER %s\n", username);
    send_all(fd, message, strlen(message));
}

// analyst send

void write_join_analyst(int fd, char* username) {
    char message[48];
    snprintf(message, sizeof(message), "JOIN ANALYST %s\n", username);
    send_all(fd, message, strlen(message));
}