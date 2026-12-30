# Tests de escritorio de la lógica portable (sin toolchain WCH).
# Compilar para el CH32V203: make -C ch32 (SDK en tools/, ver ch32/README.md).
CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2

TESTS := test_node test_touch_sim test_light_phase test_power test_idle

test_node: tests/test_node.c tacmag_node.c tacmag_light.c tacmag_idle.c \
           ../common/tacmag_protocol.c tacmag_node.h tacmag_light.h \
           tacmag_idle.h tacmag_hal.h ../common/tacmag_protocol.h
	$(CC) $(CFLAGS) -I. -I../common tests/test_node.c tacmag_node.c \
		tacmag_light.c tacmag_idle.c ../common/tacmag_protocol.c -o $@

test_touch_sim: tests/test_touch_sim.c tacmag_touch.c tacmag_touch.h
	$(CC) $(CFLAGS) -I. tests/test_touch_sim.c tacmag_touch.c -o $@ -lm

test_light_phase: tests/test_light_phase.c tacmag_light.c \
                  tacmag_light.h ../common/tacmag_protocol.h
	$(CC) $(CFLAGS) -I. -I../common tests/test_light_phase.c \
		tacmag_light.c -o $@

test_power: tests/test_power.c tacmag_power.c tacmag_power.h
	$(CC) $(CFLAGS) -I. tests/test_power.c tacmag_power.c -o $@

test_idle: tests/test_idle.c tacmag_idle.c tacmag_idle.h
	$(CC) $(CFLAGS) -I. tests/test_idle.c tacmag_idle.c -o $@

test: $(TESTS)
	./test_node
	./test_touch_sim
	./test_light_phase
	./test_power
	./test_idle

clean:
	rm -f $(TESTS)

.PHONY: test clean
