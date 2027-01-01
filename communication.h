#ifndef COMMUNICATION_HEADER
#define COMMUNICATION_HEADER

#include <stdlib.h>
#include <sys/socket.h>

int send_all(int fd, const char *buffer, size_t length);

// server send
void write_err_join(int fd);
void write_unknown_symbol(int fd);
void write_insufficient_shares(int fd);
void write_portfolio_empty(int fd);
void write_unauthorized(int fd);
void write_ok_join(int fd, char* username);
void write_ok_buy(int fd, char* symbol, int qty, long long price);
void write_ok_sell(int fd, char* symbol, int qty, long long price);
void write_ok_portfolio(int fd, char* portfolio);
void write_ok_quit(int fd);
void write_ok_price(int fd, char* symbol, long long price);
void write_ok_report(int fd, char* market);
void write_ok_list(int fd,  char* user_list);
void write_err_toolong(int fd);
void write_err_not_joined(int fd);
void write_server_shutdown(int fd);
void write_err_unknown(int fd, const char* command);

// server broadcast
void broadcast(int udp_sock, char* broadcast_msg, struct sockaddr* sockaddr_ptr, size_t size_sockaddr_in);

// trader send
void write_join_trader(int fd, char* username);

// analyst send
void write_join_analyst(int fd, char* username);

#endif