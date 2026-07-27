CC := gcc
CFLAGS := -std=c11 -Wall
TARGET := main

.PHONY: all run clean 32

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) $< -o $@

run: $(TARGET)
	./$(TARGET)

32: main.c
	$(CC) $(CFLAGS) -m32 $< -o main32

run32: main32
	./main32

clean:
	$(RM) $(TARGET) main32
