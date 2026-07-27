CC := gcc
CFLAGS := -std=c11 -Wall -g
TARGETS := test crash

.PHONY: all run debug clean

all: $(TARGETS)

test: sort.o test.o
	$(CC) $(CFLAGS) $^ -o $@

crash: sort.o crash.o
	$(CC) $(CFLAGS) $^ -o $@

%.o: %.c sort.h
	$(CC) $(CFLAGS) -c $< -o $@

run: test
	./test

clean:
	$(RM) $(TARGETS) *.o core.*
