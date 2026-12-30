# Validación de robustez de protocolo/malla (frente 1).
# Simulador temporizado a 19200 baudios con la lógica portable real
# de esclavo y maestro + fuzzing del codec/parser/dedup.
CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2
INC = -I. -I../ch32v203-node -I../rp2354-master -I../common
SRC = tacmag_rsim.c ../ch32v203-node/tacmag_node.c \
      ../ch32v203-node/tacmag_idle.c \
      ../ch32v203-node/tacmag_light.c ../rp2354-master/tacmag_master.c \
      ../common/tacmag_protocol.c
HDR = tacmag_rsim.h ../ch32v203-node/tacmag_node.h \
      ../ch32v203-node/tacmag_idle.h \
      ../rp2354-master/tacmag_master.h ../common/tacmag_protocol.h

test_robustez: tests/test_robustez.c $(SRC) $(HDR)
	$(CC) $(CFLAGS) $(INC) tests/test_robustez.c $(SRC) -o $@

test_fuzz: tests/test_fuzz.c ../ch32v203-node/tacmag_light.c \
           ../common/tacmag_protocol.c $(HDR)
	$(CC) $(CFLAGS) $(INC) tests/test_fuzz.c \
	    ../ch32v203-node/tacmag_light.c ../common/tacmag_protocol.c -o $@

test: test_robustez test_fuzz
	./test_fuzz
	./test_robustez

# Mismos tests con sanitizers: entradas hostiles sin UB ni OOB.
test-asan:
	$(CC) $(CFLAGS) -g -O1 -fsanitize=address,undefined $(INC) \
	    tests/test_fuzz.c ../ch32v203-node/tacmag_light.c \
	    ../common/tacmag_protocol.c -o test_fuzz_asan
	./test_fuzz_asan
	$(CC) $(CFLAGS) -g -O1 -fsanitize=address,undefined $(INC) \
	    tests/test_robustez.c $(SRC) -o test_robustez_asan
	./test_robustez_asan

clean:
	rm -f test_robustez test_fuzz test_robustez_asan test_fuzz_asan

.PHONY: test test-asan clean
