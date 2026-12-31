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

$(LUA_DIR)/src/liblua.a:
	$(MAKE) -C $(LUA_DIR) generic

COMMON_SRC := tacmag_lua_host.c tacmag_app_store.c \
       ../rp2354-master/tacmag_master.c ../rp2354-master/tacmag_lua.c \
       ../rp2354-master/tacmag_app_package.c \
       ../host-sim/tacmag_mesh_sim.c \
       ../ch32v203-node/tacmag_node.c ../ch32v203-node/tacmag_light.c \
       ../common/tacmag_protocol.c

HEADERS := tacmag_lua_host.h tacmag_app_store.h \
       ../rp2354-master/tacmag_lua.h ../rp2354-master/tacmag_master.h \
       ../rp2354-master/tacmag_app_package.h ../host-sim/tacmag_mesh_sim.h

test_lua_host: tests/test_lua_host.c $(COMMON_SRC) $(HEADERS) \
               $(LUA_DIR)/src/liblua.a
	$(CC) $(CFLAGS) -DTACMAG_WITH_LUA $(INC) tests/test_lua_host.c \
	    $(COMMON_SRC) $(LUA_DIR)/src/liblua.a -lm -o $@

test_lua_sandbox: tests/test_lua_sandbox.c $(COMMON_SRC) $(HEADERS) \
                  $(LUA_DIR)/src/liblua.a
	$(CC) $(CFLAGS) -DTACMAG_WITH_LUA $(INC) tests/test_lua_sandbox.c \
	    $(COMMON_SRC) $(LUA_DIR)/src/liblua.a -lm -o $@

test_lua_apps: tests/test_lua_apps.c $(COMMON_SRC) $(HEADERS) \
               $(LUA_DIR)/src/liblua.a
	$(CC) $(CFLAGS) -DTACMAG_WITH_LUA $(INC) tests/test_lua_apps.c \
	    $(COMMON_SRC) $(LUA_DIR)/src/liblua.a -lm -o $@

test_usb_mesh: tests/test_usb_mesh.c ../rp2354-master/tacmag_files.c ../rp2354-master/tacmag_files.h $(COMMON_SRC) $(HEADERS) $(LUA_DIR)/src/liblua.a
	$(CC) $(CFLAGS) -DTACMAG_WITH_LUA $(INC) $< ../rp2354-master/tacmag_files.c $(COMMON_SRC) $(LUA_DIR)/src/liblua.a -lm -o $@

test: test_usb_mesh test_lua_host test_lua_sandbox test_lua_apps
	./test_lua_host
	./test_lua_sandbox
	./test_lua_apps
	./test_usb_mesh

clean:
	rm -f test_usb_mesh test_lua_host test_lua_sandbox test_lua_apps

.PHONY: test clean
