CC := gcc
CFLAGS := -std=c11 -Wall
TARGET := main

.PHONY: all run clean

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) $< -o $@

run: $(TARGET)
	./$(TARGET)

test: test.c
	$(CC) $(CFLAGS) $< -o test

run_test: test
	./test

clean:
	$(RM) $(TARGET) test
