# Tests de escritorio de la lógica portable (sin toolchain WCH).
# Compilar para el CH32V203 requiere MounRiver/gcc RISC-V + WCH-LinkE;
# ver README.md.
CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2

test_node: tests/test_node.c tacmag_node.c tacmag_light.c \
           ../common/tacmag_protocol.c tacmag_node.h tacmag_light.h \
           tacmag_hal.h ../common/tacmag_protocol.h
	$(CC) $(CFLAGS) -I. -I../common tests/test_node.c tacmag_node.c \
		tacmag_light.c ../common/tacmag_protocol.c -o $@

test: test_node
	./test_node

clean:
	rm -f test_node

.PHONY: test clean
