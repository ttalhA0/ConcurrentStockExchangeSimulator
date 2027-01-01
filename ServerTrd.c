#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <time.h>
#include <signal.h>

#include "types.h"
#include "error/my_error.h"
#include "utility.h"
#include "communication.h"
#include "log.h"
#include "memory_manager/memory_manager.h"

volatile sig_atomic_t shutdown_flag = 0;

void sigint_handler(int sig) {
    (void)sig;
    shutdown_flag = 1;
}

int setup_server_udp(int udp_port, struct sockaddr_in* broadcast_addr);
void initiate_client(client_t* client, int new_fd, int max_stock_count);
void cleanup_client(client_t* client);
int exec_trader_command(client_t* trader, char* command, command_type com_type, stock_t* stock_list, int stock_count, int log_fd);
int buy_func(char* symbol, int quantity, client_t* client, stock_t* stock_list, int stock_count, int log_fd);
int sell_func(char* symbol, int quantity, client_t* client, stock_t* stock_list, int stock_count, int log_fd);
void exec_analyst_command(client_t* analyst, char* command, command_type com_type, client_t* clients, int max_client, stock_t* stock_list, int stock_count);
void price_func(client_t* client, char* symbol, stock_t* stock_list, int stock_count);
void create_broadcast_msg(char* broadcast_msg, stock_t* market, int stock_count);

int main(int argc, char* argv[]) {
    atexit(global_cleanup);
    server_args args;
    stock_t* stock_list;
    int stock_count;
    char buffer[32];
    int fd;
    int i;
    int remainder;
    client_t* clients;


    // Setup signal handler
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);

    // Extract Arguments
    args = get_arguments(argc, argv);

    stock_count = get_file_lines_count(args.stocks_file);
    stock_list = (stock_t*)safe_malloc(stock_count * sizeof(stock_t));
    fd = open(args.stocks_file, O_RDONLY);
    for (i = 0; i < stock_count && my_get_line(fd, buffer, sizeof(buffer), &remainder); i++) {
        stock_t tmp;
        if (str_to_stock(buffer, &tmp)) {
            stock_list[i] = tmp;
        }
    }
    close(fd);

    // Opens log file
    int log_fd = open(args.logfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);

    // Opens UDP socket and create time variables for broadcast
    struct sockaddr_in broadcast_addr;
    int udp_sock = setup_server_udp(args.udp_port, &broadcast_addr);
    time_t last_broadcast_time = time(NULL);

    // Opens TCP socket
    int server_fd;
    struct sockaddr_in server_addr;

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        terminate_with_error(errno, "The socket cannot be created");
    }

    int opt_val = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt_val, sizeof(opt_val));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(args.tcp_port);

    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        terminate_with_error(0, "Bind operation was failed");
    }

    listen(server_fd, MAX_CLIENT);

    clients = (client_t*)safe_malloc(MAX_CLIENT * sizeof(client_t));
    memset(clients, 0, MAX_CLIENT * sizeof(client_t));
    fd_set readfds;
    int max_sd, sd, activity, new_socket, valread;

    log_server_started(log_fd, args.tcp_port, args.udp_port, stock_count);


    // Main loop
    while (!shutdown_flag) {
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);
        max_sd = server_fd;
        
        for (i = 0; i < MAX_CLIENT; i++) {
            sd = clients[i].fd;
            if (sd > 0)
                FD_SET(sd, &readfds);

            if (sd > max_sd)
                max_sd = sd;
        }

        time_t current_time = time(NULL);
        int elapsed = current_time - last_broadcast_time;
        int remaining = BROADCAST_PERIOD - elapsed;
        if (remaining < 0)
            remaining = 0;

        struct timeval timeout;
        timeout.tv_sec = remaining;
        timeout.tv_usec = 0;

        activity = select(max_sd + 1, &readfds, NULL, NULL, &timeout);
        if (activity < 0) {
            if (errno == EINTR) {
                if (shutdown_flag) break;
                continue;
            }
            terminate_with_error(errno, "Select was failed");
        }

        // Broadcast time
        if (activity == 0) {
            char broadcast_msg[512];

            create_broadcast_msg(broadcast_msg, stock_list, stock_count);

            broadcast(udp_sock, broadcast_msg, (struct sockaddr*) &broadcast_addr, sizeof(broadcast_addr));
            log_broadcast(log_fd, "PERIODIC");

            last_broadcast_time = time(NULL);
        }

        if (shutdown_flag) break;

        if (FD_ISSET(server_fd, &readfds)) {
            struct sockaddr_in client_addr;
            socklen_t client_len = sizeof(client_addr);
            new_socket = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);

            char ip_str[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &(client_addr.sin_addr), ip_str, INET_ADDRSTRLEN);

            int added = 0;

            for (i = 0; i < MAX_CLIENT; i++) {
                if (clients[i].fd == 0) {
                    clients[i].fd = new_socket;
                    initiate_client(&(clients[i]), new_socket, stock_count);
                    added = 1;

                    log_client_connected(log_fd, new_socket, ip_str);
                    break;
                }
            }

            if (added == 0) {
                close(new_socket);
            }
        }

        for (i = 0; i < MAX_CLIENT; i++) {
            sd = clients[i].fd;

            if (sd > 0 && FD_ISSET(sd, &readfds)) {
                char temp_buf[512];
                valread = read(sd, temp_buf, sizeof(temp_buf) - 1);
            
                if (valread <= 0) {
                    // Client disconnect (hangup)
                    log_client_disconnected(log_fd, clients[i].username, "hangup");
                    close(clients[i].fd);
                    cleanup_client(&clients[i]);
                }
                else if (valread > 0) {
                    temp_buf[valread] = '\0';

                    // Buffer overflow protection
                    if (strlen(clients[i].line_buf) + (size_t)valread >= sizeof(clients[i].line_buf)) {
                        write_err_toolong(sd);
                        clients[i].line_buf[0] = '\0';
                        continue;
                    }

                    strcat(clients[i].line_buf, temp_buf);

                    char* n_ptr;

                    while ((n_ptr = strchr(clients[i].line_buf, '\n')) != NULL) {
                        // extracting the first message
                        int len = n_ptr - clients[i].line_buf;

                        char full_message[512];
                        strncpy(full_message, clients[i].line_buf, len);
                        full_message[len] = '\0';

                        int remaining_len = strlen(n_ptr + 1);
                        memmove(clients[i].line_buf, n_ptr + 1, remaining_len);
                        clients[i].line_buf[remaining_len] = '\0';

                        // executing message from client
                        if (clients[i].type_enum == NO_TYPE) {
                            clients[i].type_enum = extract_type(full_message);
                            if (clients[i].type_enum != NO_TYPE) {
                                char new_name[16];
                                int is_same;

                                is_same = extract_name(new_name, full_message, clients, MAX_CLIENT);

                                if (!is_same) {
                                    strcpy(clients[i].username, new_name);
                                    write_ok_join(sd, new_name);
                                    log_join(log_fd, clients[i].username, clients[i].type_enum, sd);
                                }
                                else {
                                    write_err_join(sd);
                                    close(sd);
                                    cleanup_client(&(clients[i]));
                                    break;
                                }
                            }
                            else {
                                // Not joined yet, check if QUIT
                                if (strcmp(full_message, "QUIT") == 0) {
                                    close(sd);
                                    cleanup_client(&(clients[i]));
                                    break;
                                }
                                write_err_not_joined(sd);
                            }
                        }
                        else {
                            command_type com_type;
                            client_type ctype = type_from_command(full_message, &com_type);

                            // QUIT - both types can use
                            if (com_type == QUIT) {
                                write_ok_quit(sd);
                                log_client_disconnected(log_fd, clients[i].username, "QUIT");
                                close(sd);
                                cleanup_client(&clients[i]);
                                break;
                            }
                            // Unknown command
                            else if (com_type == UNKNOWN_CMD) {
                                write_err_unknown(sd, full_message);
                            }
                            // Authorized command
                            else if (clients[i].type_enum == ctype) {
                                if (ctype == TRADER) {
                                    int successful_trade;
                                    successful_trade = exec_trader_command(&(clients[i]), full_message, com_type, stock_list, stock_count, log_fd);
                                    
                                    // Broadcast after trading
                                    if ((com_type == BUY || com_type == SELL) && successful_trade) {
                                        char broadcast_msg[1024];
                                        create_broadcast_msg(broadcast_msg, stock_list, stock_count);
                                        broadcast(udp_sock, broadcast_msg, (struct sockaddr*) &broadcast_addr, sizeof(broadcast_addr));
                                        log_broadcast(log_fd, "TRADE");
                                        last_broadcast_time = time(NULL);
                                    }
                                }
                                else if (ctype == ANALYST) {
                                    exec_analyst_command(&(clients[i]), full_message, com_type, clients, MAX_CLIENT, stock_list, stock_count);
                                }
                            }
                            else {
                                // Unauthorized command
                                write_unauthorized(sd);
                            }
                        }
                    }
                }
            }
        }
    }

    // Shutdown sequence: send SERVER SHUTDOWN to all connected clients
    for (i = 0; i < MAX_CLIENT; i++) {
        if (clients[i].fd > 0) {
            write_server_shutdown(clients[i].fd);
            close(clients[i].fd);
        }
    }

    log_shutdown(log_fd);
    log_cleanup_done(log_fd);
    
    close(server_fd);
    if (log_fd != -1) {
        close(log_fd);
    }
    close(udp_sock);
}

int setup_server_udp(int udp_port, struct sockaddr_in* broadcast_addr) {
    int udp_sock;
    int broadcast_enable = 1;

    if ((udp_sock = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        terminate_with_error(errno, "UDP socket could not be created");
    }

    if (setsockopt(udp_sock, SOL_SOCKET, SO_BROADCAST, &broadcast_enable, sizeof(broadcast_enable)) < 0) {
        close(udp_sock);
        terminate_with_error(errno, "SO_BROADCAST could not be set up");
    }

    memset(broadcast_addr, 0, sizeof(*broadcast_addr));
    broadcast_addr->sin_family = AF_INET;
    broadcast_addr->sin_port = htons(udp_port);
    broadcast_addr->sin_addr.s_addr = inet_addr("255.255.255.255");

    return udp_sock;
}

void initiate_client(client_t* client, int new_fd, int max_stock_count) {
    client->fd = new_fd;
    client->line_buf[0] = '\0';
    safe_free(client->portfolio);
    client->portfolio = (portfolio_t*)safe_malloc(max_stock_count * sizeof(portfolio_t));
    int i;
    for (i = 0; i < max_stock_count; i++) {
        client->portfolio[i].stock_ptr = NULL;
        client->portfolio[i].qty = 0;
    }
    client->stock_count = 0;
    client->username[0] = '\0';
    client->type_enum = NO_TYPE;
    client->type[0] = '\0';
}

void cleanup_client(client_t* client) {
    if (client->portfolio) {
        safe_free(client->portfolio);
        client->portfolio = NULL;
    }
    client->type[0] = '\0';
    client->type_enum = NO_TYPE;
    client->username[0] = '\0';
    client->line_buf[0] = '\0';
    client->fd = 0;
    client->stock_count = 0;
}

int exec_trader_command(client_t* trader, char* command, command_type com_type, stock_t* stock_list, int stock_count, int log_fd) {
    int successful_trade = 1;
    if (com_type == BUY) {
        char symbol[MAX_SYMBOL_SIZE];
        int qty;

        sscanf(command, "BUY %s %d", symbol, &qty);

        successful_trade = buy_func(symbol, qty, trader, stock_list, stock_count, log_fd);
    }
    else if (com_type == SELL) {
        char symbol[MAX_SYMBOL_SIZE];
        int qty;

        sscanf(command, "SELL %s %d", symbol, &qty);

        successful_trade = sell_func(symbol, qty, trader, stock_list, stock_count, log_fd);
    }
    else if (com_type == PORTFOLIO) {
        if (trader->stock_count == 0) {
            write_portfolio_empty(trader->fd);
        }
        else {
            char portfolio_list[512];
            int i;

            portfolio_list[0] = '\0';
            for (i = 0; i < stock_count; i++) {
                if (trader->portfolio[i].qty > 0 && trader->portfolio[i].stock_ptr != NULL) {
                    char temp[32];
                    snprintf(temp, sizeof(temp), "%s:%d,", trader->portfolio[i].stock_ptr->symbol, trader->portfolio[i].qty);
                    strcat(portfolio_list, temp);
                }
            }
            int len = strlen(portfolio_list);
            if (len > 0) {
                portfolio_list[len - 1] = '\0';
            }
            write_ok_portfolio(trader->fd, portfolio_list);
        }
    }
    return successful_trade;
}

int buy_func(char* symbol, int quantity, client_t* client, stock_t* stock_list, int stock_count, int log_fd) {
    int i;
    for (i = 0; i < stock_count; i++) {
        if (strcmp(symbol, stock_list[i].symbol) == 0) {
            
            if (client->portfolio[i].stock_ptr == NULL) {
                client->portfolio[i].stock_ptr = &(stock_list[i]);
                client->stock_count += 1;
            }
            long long old_price = stock_list[i].price;
            stock_list[i].price += (long long)quantity; // UPDATES GLOBAL STOCK PRICE
            client->portfolio[i].qty += quantity;
            log_buy(log_fd, client->username, symbol, quantity, old_price, stock_list[i].price);
            write_ok_buy(client->fd, symbol, quantity, client->portfolio[i].stock_ptr->price);
            return 1;
        }
    }
    write_unknown_symbol(client->fd);
    return 0;
}

int sell_func(char* symbol, int quantity, client_t* client, stock_t* stock_list, int stock_count, int log_fd) {
    int i;
    int successful = 0;
    for (i = 0; i < stock_count; i++) {
        if (strcmp(symbol, stock_list[i].symbol) == 0) {
            if (client->portfolio[i].stock_ptr != NULL && client->portfolio[i].qty >= quantity) {
                long long old_price = stock_list[i].price;
                stock_list[i].price -= (long long) quantity;
                if (stock_list[i].price <= 0)
                    stock_list[i].price = (long long) 1;

                client->portfolio[i].qty -= quantity;
                if (client->portfolio[i].qty == 0) {
                    client->portfolio[i].stock_ptr = NULL;
                    client->stock_count -= 1;
                }
                log_sell(log_fd, client->username, symbol, quantity, old_price, stock_list[i].price);
                write_ok_sell(client->fd, symbol, quantity, client->portfolio[i].stock_ptr->price);
                successful = 1;
            }
            else {
                write_insufficient_shares(client->fd);
            }
            return successful;
        }
    }
    write_unknown_symbol(client->fd);
    return successful;
}
void exec_analyst_command(client_t* analyst, char* command, command_type com_type, client_t* clients, int max_client, stock_t* stock_list, int stock_count) {
    if (com_type == PRICE) {
        char symbol[MAX_SYMBOL_SIZE];
        sscanf(command, "PRICE %s", symbol);
        price_func(analyst, symbol, stock_list, stock_count);
    }
    else if (com_type == REPORT) {
        char stocks[1024];
        int i;
        stocks[0] = '\0';

        for (i = 0; i < stock_count; i++) {
            char temp[32];
            snprintf(temp, sizeof(temp), "%s:%.2lf,", stock_list[i].symbol, stock_list[i].price / 100.00);
            strcat(stocks, temp);
        }
        int len = strlen(stocks);
        if (len > 0) {
            stocks[len - 1] = '\0';
        }
        write_ok_report(analyst->fd, stocks);
    }
    else if (com_type == LIST) {
        char user_list[512];
        int i;
        int total_clients = 0;
        user_list[0] = '\0';

        for (i = 0; i < max_client; i++) {
            if (clients[i].fd > 0 && clients[i].username[0] != '\0') {
                if (total_clients > 0)
                    strcat(user_list, ",");
                strcat(user_list, clients[i].username);
                total_clients++;
            }
        }
        write_ok_list(analyst->fd, user_list);
    }
}

void price_func(client_t* client, char* symbol, stock_t* stock_list, int stock_count) {
    int i;
    for (i = 0; i < stock_count; i++) {
        if (strcmp(stock_list[i].symbol, symbol) == 0) {
            write_ok_price(client->fd, stock_list[i].symbol, stock_list[i].price);
            return;
        }
    }
    write_unknown_symbol(client->fd);
}

void create_broadcast_msg(char* broadcast_msg, stock_t* market, int stock_count) {
    int i;
    strcpy(broadcast_msg, "PRICE_UPDATE ");

    for (i = 0; i < stock_count; i++) {
        char temp[16];
        snprintf(temp, sizeof(temp), "%s:%.2lf ", market[i].symbol, market[i].price / 100.00);
        strcat(broadcast_msg, temp);
    }
}