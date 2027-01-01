#ifndef MY_UTILITY_HEADER
#define MY_UTILITY_HEADER

#include "types.h"

int my_get_line(int fd, char* buffer, int max_len, int* is_there_remainder);
int get_file_lines_count(char* filename);
int str_to_stock(char* line, stock_t* stock);
client_type extract_type(char *message);
int extract_name(char* new_name, char* join_message, client_t* clients, int max_clients);
client_type type_from_command(char* full_message, command_type* com_type);
server_args get_arguments(int argc, char* argv[]);
void print_stock(stock_t* stock);
void test_print_list(stock_t* list, int list_count);
#endif