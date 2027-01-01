#define _POSIX_C_SOURCE 200809L
#include "utility.h"
#include "types.h"
#include "error/my_error.h"

#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

server_args get_arguments(int argc, char* argv[]) {
    server_args args = {-1, -1,NULL, NULL};
    int opt;
    char* last;
    struct stat buffer;


    while ((opt = getopt(argc, argv, ARGUMENT_SYMBOLS)) != -1) {
        switch (opt) {
            case 'p':
                args.tcp_port = (int)strtol(optarg, &last, 10);
                if (errno != 0 || optarg == last || *last != '\0') {
                    terminate_with_error(errno, "[-p] Invalid argument of tcp port.");
                }
                break;

            case 'u':
                args.udp_port = (int)strtol(optarg, &last, 10);
                if (errno != 0 || optarg == last || *last != '\0') {
                    terminate_with_error(errno, "[-u] Invalid argument of udp port.");
                }
                break;
            
            case 's':
                args.stocks_file = optarg;
                if (lstat(args.stocks_file, &buffer) != 0) {
                    terminate_with_error(errno, "The stocks file cannot be accessed");
                }
                break;
            
            case 'l':
                args.logfile = optarg;
                break;

            default:
                terminate_with_error(0, "Invalid argument. Usage: ./ServerTrd -p <tcp_port> -u <udp_port> -s <stocks.txt> -l <log_file>");
                break;
        }
    }

    if (args.tcp_port < 1024 && args.tcp_port != -1) {
        terminate_with_error(0, "The tcp port cannot be less than 1024");
    }
    else if (args.udp_port < 1024 && args.udp_port != -1) {
        terminate_with_error(0, "The udp port cannot be less than 1024");
    }
    else if (args.stocks_file == NULL) {
        terminate_with_error(0, "The stocks file must be exist");
    }
    else if (args.logfile == NULL) {
        terminate_with_error(0, "The log file must be exist");
    }

    return args;
}

int my_get_line(int fd, char* buffer, int max_len, int* is_there_remainder) {
    int i = 0;
    char ch = 0;
    ssize_t n = 0;

    *is_there_remainder = 0;
    
    while (i < max_len - 1 && (n = read(fd, &ch, 1)) > 0) {
        if (ch == '\n')
            break;
        buffer[i++] = ch;
    }
    buffer[i] = '\0';

    if (ch != '\n' && n > 0) {
        while (ch != EOF && ch != '\n') {
            read(fd, &ch, 1);
            if (ch != ' ' && ch != '\0' && ch != EOF)
                *is_there_remainder = 1;
        }
    }
    
    if (n == 0 && i == 0) {
        return 0; 
    }
    
    return 1;
}

int get_file_lines_count(char* filename) {
    int fd = open(filename, O_RDONLY);
    char buffer[128];
    int line_count = 0;
    int remainder;

    if (fd == -1)
        return -1;

    // Count lines of the file
    line_count = 0;
    while (my_get_line(fd, buffer, sizeof(buffer), &remainder)) {
        if (buffer[0] == '\0' || buffer[0] == '\n' || buffer[0] == '\r')
            continue; 
        line_count++;
    }
    close(fd);
    return line_count;
}

int str_to_stock(char* line, stock_t* stock) {
    char symbol[MAX_SYMBOL_SIZE + 1];
    double price;
    char temp;

    int format = sscanf(line, "%8s %lf %c", symbol, &price, &temp);
    if (format == 2) {
        strcpy(stock->symbol, symbol);
        stock->price = (long long)round(price * 100.00);
        return 1;
    }
    return 0;
}

void test_print_list(stock_t* list, int list_count) {
    int i;

    for (i = 0; i < list_count; i++) {
        print_stock(&list[i]);
    }
}

void print_stock(stock_t* stock) {
    printf("%s %.2f\n", stock->symbol, stock->price / 100.00);
}

client_type extract_type(char *message) {
    if (strncmp(message, "JOIN TRADER", 11) == 0)
        return TRADER;
    else if (strncmp(message, "JOIN ANALYST", 12) == 0)
        return ANALYST;

    return NO_TYPE;
}

int extract_name(char* new_name, char* join_message, client_t* clients, int max_clients) {
    // returns that there is same name
    char temp[16];
    sscanf(join_message, "JOIN %15s %31s", temp, new_name);
    int j;
    for (j = 0; j < max_clients; j++) {
        if (clients[j].fd > 0 && strcmp(new_name, clients[j].username) == 0) {
            return 1;
        }
    }
    return 0;
}

client_type type_from_command(char* full_message, command_type* com_type) {
    if (strncmp(full_message, "BUY", 3) == 0) {
        *com_type = BUY;
        return TRADER;
    }
    else if (strncmp(full_message, "SELL", 4) == 0) {
        *com_type = SELL;
        return TRADER;
    }
    else if (strncmp(full_message, "PORTFOLIO", 9) == 0) {
        *com_type = PORTFOLIO;
        return TRADER;
    }
    else if (strncmp(full_message, "PRICE", 5) == 0) {
        *com_type = PRICE;
        return ANALYST;
    }
    else if (strncmp(full_message, "REPORT", 6) == 0) {
        *com_type = REPORT;
        return ANALYST;
    }
    else if (strncmp(full_message, "LIST", 4) == 0) {
        *com_type = LIST;
        return ANALYST;
    }
    else if (strncmp(full_message, "QUIT", 4) == 0) {
        *com_type = QUIT;
        return NO_TYPE;
    }
    *com_type = UNKNOWN_CMD;
    return NO_TYPE;
}