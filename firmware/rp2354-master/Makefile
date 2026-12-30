# Tests de escritorio del maestro portable (sin toolchain del chip).
# El binding Lua solo se compila si hay Lua 5.4 de desarrollo:
#   make test LUA_CFLAGS="-DTACMAG_WITH_LUA $(pkg-config --cflags lua5.4)" \
#             LUA_LIBS="$(pkg-config --libs lua5.4)"
CC ?= gcc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O1
INCLUDES := -I. -I../common
LUA_CFLAGS ?=
LUA_LIBS ?=

test_master: tests/test_master.c tacmag_master.c ../common/tacmag_protocol.c
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

# tacmag_lua.c sin TACMAG_WITH_LUA compila vacío; con él, exige lua.h.
lua_binding.o: tacmag_lua.c
	$(CC) $(CFLAGS) $(INCLUDES) $(LUA_CFLAGS) -c -o $@ $<

test: test_master lua_binding.o
	./test_master

clean:
	rm -f test_master lua_binding.o

.PHONY: test clean
