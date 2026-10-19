CC      = gcc
CFLAGS  = -std=c11 -D_POSIX_C_SOURCE=200809L -O2 -Wall -Wextra -Wpedantic -Iinclude
LDFLAGS = -pthread

TARGET  = array_sum
SRCS    = src/main.c src/array_sum.c src/bench.c src/utils.c
OBJS    = $(SRCS:src/%.c=build/%.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

build/%.o: src/%.c include/*.h | build
	$(CC) $(CFLAGS) -pthread -c $< -o $@

build:
	mkdir -p build

clean:
	rm -rf build $(TARGET)
