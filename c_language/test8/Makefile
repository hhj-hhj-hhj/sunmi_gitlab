CC := gcc
CFLAGS := -std=c11 -Wall
TARGET := test copy_file

.PHONY: all run clean

all: $(TARGET)

$(TARGET): test.o copy_file.o
	$(CC) $(CFLAGS) $^ -o $@

%.o: %.c copy_file.h
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	$(RM) $(TARGET) *.o
