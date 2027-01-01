CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -I. -Ierror -Imemory_manager
LDFLAGS = -lm

EXECS = ServerTrd trader analyst ticker

SHARED_OBJS = communication.o error/my_error.o log.o memory_manager/memory_manager.o utility.o

all: $(EXECS)

ServerTrd: ServerTrd.o $(SHARED_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

trader: trader.o $(SHARED_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

analyst: analyst.o $(SHARED_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

ticker: ticker.o $(SHARED_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(EXECS) *.o error/*.o memory_manager/*.o