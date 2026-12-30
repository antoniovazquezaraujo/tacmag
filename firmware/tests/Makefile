CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2

test_protocol: test_protocol.c ../common/tacmag_protocol.c ../common/tacmag_protocol.h
	$(CC) $(CFLAGS) -I../common test_protocol.c ../common/tacmag_protocol.c -o $@

test: test_protocol
	./test_protocol

clean:
	rm -f test_protocol

.PHONY: test clean
