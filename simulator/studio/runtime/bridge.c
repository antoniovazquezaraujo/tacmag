/* Browser bridge: actual host Lua binding, master and slave firmware.
 * One virtual mesh per WebAssembly module, no hardware I/O. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "tacmag_lua_host.h"
#include "tacmag_light.h"

#define SIDE 8
static tacmag_lua_host_t host;
static tacmag_light_t master_led;
static bool initialized;
static bool running;
static uint32_t last_virtual_limit_ms;
static char error[256];
static uint8_t package[TACMAG_APP_MAX_PACKAGE];
static size_t package_len;
static void (*local_light_original)(void *, uint8_t, const uint8_t *, uint8_t);

static void local_light(void *ctx, uint8_t type, const uint8_t *p, uint8_t len)
{
    if (local_light_original) local_light_original(ctx, type, p, len);
    switch (type) {
    case TACMAG_MSG_LIGHT:
        if (len >= 4) tacmag_light_fixed(&master_led,p[0],p[1],p[2],p[3]);
        break;
    case TACMAG_MSG_BLINK: case TACMAG_MSG_BREATHE:
        if (len >= 8) tacmag_light_timed(&master_led,type == TACMAG_MSG_BREATHE,
            p[0],p[1],p[2],p[3],(uint16_t)(p[4]|p[5]<<8),(uint16_t)(p[6]|p[7]<<8),host.sim.now_ms);
        break;
    case TACMAG_MSG_PATTERN:
        if (len >= 2) tacmag_light_pattern(&master_led,p[0],p[1],host.sim.now_ms);
        break;
    case TACMAG_MSG_OFF: tacmag_light_off(&master_led); break;
    default: break;
    }
}

/* Board storage uses a stable ID for each cell. Reachability is just
 * ideal binary power, not a model of real current. */
static uint32_t cell_id(int x,int y) { return (uint32_t)(1+y*SIDE+x); }
static bool inside(int x,int y) { return x>=0 && x<SIDE && y>=0 && y<SIDE; }
static void update_power(void)
{
    bool seen[SIDE*SIDE+1]={false};
    uint32_t queue[SIDE*SIDE]; int read=0,write=0;
    if (host.master_placed) {
        queue[write++]=host.master_id; seen[host.master_id]=true;
    }
    while (read<write) {
        uint32_t id=queue[read++];
        int x=(int)((id-1)%SIDE), y=(int)((id-1)/SIDE);
        const int dx[]={-1,1,0,0},dy[]={0,0,-1,1};
        for (int i=0;i<4;i++) {
            int nx=x+dx[i],ny=y+dy[i];
            if (!inside(nx,ny)) continue;
            uint32_t next=cell_id(nx,ny);
            tacmag_sim_node_t *node=tacmag_sim_find(&host.sim,next);
            if (!seen[next] && node && node->present) {
                seen[next]=true; queue[write++]=next;
            }
        }
    }
    for (int i=0;i<host.sim.node_count;i++) {
        tacmag_sim_node_t *n=&host.sim.nodes[i];
        if (!n->is_master) tacmag_sim_set_power(&host.sim,n->id,n->present && seen[n->id]);
    }
}

void studio_reset(void)
{
    if (initialized) tacmag_lua_host_destroy(&host);
    tacmag_lua_host_init(&host);
    tacmag_light_init(&master_led);
    initialized=true; running=false; package_len=0; error[0]=0;
    last_virtual_limit_ms=0;
    local_light_original=NULL;
}
int studio_add(int x,int y,int master)
{
    if (!initialized || !inside(x,y) || (master && host.master_placed)) return 0;
    uint32_t id=cell_id(x,y);
    tacmag_sim_node_t *n=tacmag_sim_find(&host.sim,id);
    bool ok;
    if (n) {
        if (master || n->present || n->is_master) return 0;
        tacmag_sim_place(&host.sim,id);
        ok=true;
    } else if (master) {
        ok=tacmag_lua_host_add_master(&host,x,y,id);
        if (ok) {
            local_light_original=host.master.hal.local_light;
            host.master.hal.local_light=local_light;
        }
    } else {
        if (!host.master_placed) return 0;
        ok=tacmag_lua_host_add_slave(&host,x,y,id);
    }
    if (ok) update_power();
    return ok;
}
int studio_remove(int x,int y)
{
    if (!inside(x,y)) return 0;
    tacmag_sim_node_t *n=tacmag_sim_find(&host.sim,cell_id(x,y));
    if (!n || !n->present || n->is_master) return 0;
    tacmag_lua_host_remove(&host,n->id); update_power(); return 1;
}
void studio_step(int ms)
{
    if (!initialized || ms<=0 || ms>1000) return;
    /* Studio models an ideal, adequately powered mesh. The host bench sets
     * the master's local supply to 255 but leaves slave limits at their
     * conservative boot value unless a limit is advertised. Send the real
     * protocol announcement periodically in this virtual-only bridge, also
     * after connecting a new slave. Never modify production power logic. */
    if (host.master_placed && host.sim.now_ms-last_virtual_limit_ms>=1000u) {
        tacmag_master_broadcast_brightness_limit(&host.master);
        last_virtual_limit_ms=host.sim.now_ms;
    }
    tacmag_lua_host_step(&host,(uint32_t)ms);
}
int studio_touch(int x,int y,int down)
{
    if (!running || !inside(x,y)) return 0;
    tacmag_sim_node_t *n=tacmag_sim_find(&host.sim,cell_id(x,y));
    if (!n || !n->present || (!n->is_master && n->node.state != TACMAG_NODE_ACTIVE)) return 0;
    if (down) tacmag_lua_host_touch(&host,n->id);
    else tacmag_lua_host_release(&host,n->id);
    return 1;
}
int studio_led(int x,int y)
{
    if (!inside(x,y)) return -1;
    tacmag_sim_node_t *n=tacmag_sim_find(&host.sim,cell_id(x,y));
    if (!n || !n->present) return -1;
    uint8_t r,g,b;
    if (n->is_master) {
        master_led.brightness_limit=host.master.brightness_limit;
        tacmag_light_render(&master_led,host.sim.now_ms,&r,&g,&b);
    } else if (n->node.state != TACMAG_NODE_ACTIVE) return 0;
    else tacmag_lua_host_led(&host,n->id,&r,&g,&b);
    return (r<<16)|(g<<8)|b;
}
int studio_shape_count(void)
{
    tacmag_shape_t s;
    if (!host.master_placed) return 0;
    tacmag_lua_host_shape(&host,&s); return s.count;
}
const char *studio_log(void) { return host.log_history; }
const char *studio_error(void) { return error; }
const uint8_t *studio_package_ptr(void) { return package; }
int studio_package_size(void) { return (int)package_len; }

/* The exact package we test is the output to the real installer.
 * Capabilities 0 in this first studio: no battery, radio or sound hardware. */
int studio_run(const char *id,const char *name,int major,int minor,int patch,
               const char *code,int length)
{
    error[0]=0; package_len=0; running=false;
    if (!host.master_placed || !id || !name || !code || length<1 ||
        length>(int)TACMAG_APP_MAX_PAYLOAD || strlen(id)>TACMAG_APP_ID_MAX ||
        strlen(name)>TACMAG_APP_NAME_MAX || major<0 || major>9999 ||
        minor<0 || minor>9999 || patch<0 || patch>9999) {
        snprintf(error,sizeof(error),"Maestro, metadatos o código inválidos."); return 0;
    }
    tacmag_app_manifest_t m={0};
    snprintf(m.id,sizeof(m.id),"%s",id); snprintf(m.name,sizeof(m.name),"%s",name);
    snprintf(m.entry,sizeof(m.entry),"main.lua");
    m.api=TACMAG_APP_API_VERSION; m.version[0]=(uint16_t)major;
    m.version[1]=(uint16_t)minor; m.version[2]=(uint16_t)patch;
    tacmag_pkg_status_t s=tacmag_app_package_build(&m,code,(size_t)length,package,sizeof(package),&package_len);
    if (s!=TACMAG_PKG_OK) {
        snprintf(error,sizeof(error),"Paquete: %s",tacmag_pkg_status_name(s)); package_len=0; return 0;
    }
    if (!tacmag_lua_host_load_package(&host,package,package_len,error,sizeof(error))) {
        package_len=0; return 0;
    }
    running=true; return 1;
}
