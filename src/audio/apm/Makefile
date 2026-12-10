CC      ?= cc
CFLAGS  ?= -O2 -g -Wall -Wextra -std=c99
all: test_apm
test_apm: apm_regs.o test_apm.o
	$(CC) $(CFLAGS) -o $@ $^
test: test_apm
	./test_apm
clean:
	rm -f *.o test_apm
.PHONY: all test clean
