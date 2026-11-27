CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -g
TARGET  = minios
SRCS    = main.c

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f $(TARGET) *.o

.PHONY: all clean
