CC      ?= cc
CFLAGS  ?= -O2 -g -Wall -Wextra -std=c99
all: test_esw
test_esw: esw_regs.o test_esw.o
	$(CC) $(CFLAGS) -o $@ $^
test: test_esw
	./test_esw
clean:
	rm -f *.o test_esw
.PHONY: all test clean
