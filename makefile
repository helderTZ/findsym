CC=gcc
CCFLAGS=-Wall -Wextra -g
LDFLAGS=-ldl

all: example

example: example.c makefile findsym.h
	$(CC) -o example example.c $(CCFLAGS) $(LDFLAGS)

.PHONY: clean

clean:
	if [ -f example ]; then rm example; fi
