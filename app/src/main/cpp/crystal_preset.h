#ifndef CRYSTAL_PRESET_H
#define CRYSTAL_PRESET_H
#include "crystal_growth.h"
#include "raylib.h"
#include "lua.h"
#include "lauxlib.h"
#include <math.h>

/* Lua chooses the material, instance options and appearance. Keep the
 * actual plane weights and validation with the simulation in C. */
typedef struct {
    GrowthLaw law;
    Color color;
    float spin;
} CrystalPreset;
static const char *const crystal_recipe[] = {
    "return 'halite',  1,false, 184,224,255, .10",
    "return 'quartz',  1,false, 209,184,245, .08",
    "return 'bismuth', 1,true,  224,140, 76, .06",
    "return 'pyrite',  1,false, 221,184, 86, .07"
};

static inline bool crystal_preset(GrowthMaterial expected,const char *script,CrystalPreset *out) {
    static const char *const names[]={"halite","quartz","bismuth","pyrite",NULL};
    if(!out || !script || expected<GROWTH_HALITE || expected>GROWTH_PYRITE) return false;
    lua_State *vm=luaL_newstate();
    if(!vm) return false;
    bool ok=false;
    if(luaL_dostring(vm,script)==LUA_OK && lua_gettop(vm)==7 &&
       lua_type(vm,1)==LUA_TSTRING && lua_isinteger(vm,2) && lua_isboolean(vm,3) &&
       lua_isinteger(vm,4) && lua_isinteger(vm,5) && lua_isinteger(vm,6) &&
       lua_type(vm,7)==LUA_TNUMBER) {
        int kind=0;
        for(;names[kind];kind++) {
            lua_pushstring(vm,names[kind]);
            bool match=lua_rawequal(vm,1,-1);
            lua_pop(vm,1);
            if(match) break;
        }
        lua_Integer hand=lua_tointeger(vm,2);
        bool hopper=lua_toboolean(vm,3);
        lua_Integer r=lua_tointeger(vm,4),g=lua_tointeger(vm,5),b=lua_tointeger(vm,6);
        double spin=lua_tonumber(vm,7);
        if(kind==(int)expected && (hand==1 || (hand==-1 && kind==GROWTH_QUARTZ)) &&
           (!hopper || kind==GROWTH_BISMUTH) && r>=0 && r<=255 && g>=0 && g<=255 &&
           b>=0 && b<=255 && isfinite(spin) && fabs(spin)<=1) {
            GrowthLaw law=growth_default_law((GrowthMaterial)kind);
            law.handedness=(int)hand;
            law.hopper=hopper;
            *out=(CrystalPreset){law,{(unsigned char)r,(unsigned char)g,(unsigned char)b,255},(float)spin};
            ok=true;
        }
    }
    lua_close(vm);
    return ok;
}
#endif
