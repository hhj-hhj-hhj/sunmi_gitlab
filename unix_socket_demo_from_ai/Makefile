CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic
LDLIBS := -pthread

.PHONY: all clean

all: client server

client: client.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

server: server.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f client server tmp/unix_socket.sock