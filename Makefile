CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -pthread -O2 -g -Isrc $(EXTRA)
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

# Sanitizer builds. Each one rebuilds everything with the extra flags.
asan:
	$(MAKE) clean
	$(MAKE) all EXTRA="-fsanitize=address,undefined -fno-omit-frame-pointer"
	@sh tests/run_tests.sh

# ThreadSanitizer on every thread command in its safe modes. setarch -R turns
# off address randomisation for this one run (no sudo): newer kernels use more
# random bits than TSan expects, which makes it stop with "unexpected memory mapping".
tsan:
	$(MAKE) clean
	$(MAKE) all EXTRA="-fsanitize=thread"
	@sh tests/tsan.sh

clean:
	rm -f $(TARGET) $(OBJS)

.PHONY: all clean test asan tsan
