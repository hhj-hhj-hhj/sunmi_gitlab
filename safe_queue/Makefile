CC := gcc
CFLAGS := -std=c11 -Wall -lpthread
TARGET := main
SRCS := safe_queue.c main.c safe_queue.h

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $^ -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	$(RM) $(TARGET) 
