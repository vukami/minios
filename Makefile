CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -pthread -O2 -g -Isrc
LDLIBS  = -lm
TARGET  = minios
SRCS    = $(wildcard src/*.c src/*/*.c)
OBJS    = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

test: $(TARGET)
	@sh tests/run_tests.sh

clean:
	rm -f $(TARGET) $(OBJS)

.PHONY: all clean test
