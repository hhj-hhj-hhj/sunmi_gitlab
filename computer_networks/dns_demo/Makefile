CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -O2

TARGET := dns_client

all: $(TARGET)

$(TARGET): dns_client.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	$(RM) $(TARGET)

.PHONY: all clean