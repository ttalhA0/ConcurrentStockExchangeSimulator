#include "my_error.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

void terminate_with_error(int err_num, const char* msg) {
    fprintf(stderr, "%s", msg);

    if (err_num != 0) {
        fprintf(stderr, ": %s (errno: %d)", strerror(err_num), err_num);
    }

    fprintf(stderr, "\n");


    exit(EXIT_FAILURE);
}