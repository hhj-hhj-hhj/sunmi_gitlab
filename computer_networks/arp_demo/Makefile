CC := gcc
CFLAGS := -Wall -Wextra

TARGET := arp_demo
all: $(TARGET)

$(TARGET): arp_demo.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	$(RM) $(TARGET)