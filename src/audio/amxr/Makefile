# Host build/tests for the portable amxr re-implementation.
CC      ?= cc
CFLAGS  ?= -O2 -g -Wall -Wextra -std=c99
LDLIBS  ?= -lm

OBJS = amxr.o test_amxr.o

all: test_amxr

test_amxr: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDLIBS)

test: test_amxr
	./test_amxr

clean:
	rm -f $(OBJS) test_amxr

.PHONY: all test clean
