# Emulador de malla en PC: lógica portable real + enlaces virtuales.
CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2
INC = -I. -I../ch32v203-node -I../common
SRC = tacmag_mesh_sim.c ../ch32v203-node/tacmag_node.c \
      ../ch32v203-node/tacmag_light.c ../common/tacmag_protocol.c

test_mesh_sim: tests/test_mesh_sim.c $(SRC) tacmag_mesh_sim.h
	$(CC) $(CFLAGS) $(INC) tests/test_mesh_sim.c $(SRC) -o $@

demo: demo_mesh_sim.c $(SRC) tacmag_mesh_sim.h
	$(CC) $(CFLAGS) $(INC) demo_mesh_sim.c $(SRC) -o demo_mesh_sim
	./demo_mesh_sim

test: test_mesh_sim
	./test_mesh_sim

clean:
	rm -f test_mesh_sim demo_mesh_sim

.PHONY: test demo clean
