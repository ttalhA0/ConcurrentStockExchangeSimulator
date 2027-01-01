#ifndef MY_TYPES_HEADER
#define MY_TYPES_HEADER

#define ARGUMENT_SYMBOLS "p:u:s:l:"
#include <time.h>

#define MAX_CLIENT 10
#define MAX_SYMBOL_SIZE 8
#define BROADCAST_PERIOD 5

typedef struct {
    int tcp_port;
    int udp_port;
    char *stocks_file;
    char *logfile;
} server_args;

typedef struct {
    char symbol[9];
    long long price; // The "long" type is used to avoid deviations in decimal numbers.
} stock_t;

typedef struct {
    stock_t* stock_ptr;
    int qty;
} portfolio_t;

typedef enum {TRADER = 0, ANALYST = 1, NO_TYPE = 2} client_type;
typedef enum {BUY, SELL, PORTFOLIO, PRICE, REPORT, LIST, QUIT, UNKNOWN_CMD} command_type;

typedef struct {
    int fd;
    char username[32];
    char line_buf[512];
    char type[16];
    client_type type_enum;

    portfolio_t* portfolio;
    int stock_count;
} client_t;



#endif