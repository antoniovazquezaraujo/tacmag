# Arnés host Lua + maestro + emulador de malla.
# Lua 5.4 se compila en local en ../../tools/lua (fuente oficial
# lua.org, sin instalar nada en el sistema). Si falta:
#   cd ../../tools && curl -LO https://www.lua.org/ftp/lua-5.4.7.tar.gz
#   tar xzf lua-5.4.7.tar.gz && mv lua-5.4.7 lua
CC ?= gcc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O1
LUA_DIR := ../../tools/lua
INC := -I. -I../rp2354-master -I../host-sim -I../ch32v203-node \
       -I../common -I$(LUA_DIR)/src
SRC := tests/test_lua_host.c tacmag_lua_host.c \
       ../rp2354-master/tacmag_master.c ../rp2354-master/tacmag_lua.c \
       ../host-sim/tacmag_mesh_sim.c \
       ../ch32v203-node/tacmag_node.c ../ch32v203-node/tacmag_light.c \
       ../common/tacmag_protocol.c

$(LUA_DIR)/src/liblua.a:
	$(MAKE) -C $(LUA_DIR) generic

test_lua_host: $(SRC) tacmag_lua_host.h $(LUA_DIR)/src/liblua.a
	$(CC) $(CFLAGS) -DTACMAG_WITH_LUA $(INC) $(SRC) \
	    $(LUA_DIR)/src/liblua.a -lm -o $@

test: test_lua_host
	./test_lua_host

clean:
	rm -f test_lua_host

.PHONY: test clean
