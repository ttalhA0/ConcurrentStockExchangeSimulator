#ifndef MY_LOG_HEADER
#define MY_LOG_HEADER

#include "types.h"

// server log
void log_server_started(int fd, int tcp_port, int udp_port, int stocks);
void log_client_connected(int fd, int client_fd, const char* ip);
void log_join(int fd, char* username, client_type c_type, int client_fd);
void log_buy(int fd, char*  trader, char* symbol, int qty, long long old_price, long long new_price);
void log_sell(int fd, char* trader, char* symbol, int qty, long long old_price, long long new_price);
void log_price_broadcast(int fd, char* trigger);
void log_client_disconnected(int fd, char* username, const char* reason);
void log_shutdown(int fd);
void log_cleanup_done(int fd);
void log_broadcast(int fd, char* trigger);


#endif