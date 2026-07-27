CC := gcc
CFLAGS := -std=c11 -Wall
TARGET := test

.PHONY: all run clean

all: $(TARGET)

$(TARGET): test.c
	$(CC) $(CFLAGS) $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	$(RM) $(TARGET)
