////////////////////////////////////////////////
//                                            //
//      LUNARSILO - silo_debug.c              //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Debug API, auxiliary functions           //
//   ref, metatable, traceback, etc.          //
//                                            //
////////////////////////////////////////////////

#include "lunarsilo.h"

// Can run a metamethod, so it is called inside the satellite, protected. Arguments: value, event name
static int op_callmeta(lua_State *C) { return luaL_callmeta(C, 1, lua_tostring(C, 2)) ? 1 : 0; }

#ifdef SILO_HAS_UPVALUEID
// Index of the function given as argument `arg`, if it has the upvalue given as the next argument. Otherwise 0.
static int satellite_upvalue(lua_State *L, Satellite *f, int arg, int lua_only)
{
    int idx = satellite_value(L, f, arg);

    int n = (int)luaL_checkinteger(L, arg + 1);

    if (!lua_isfunction(f->L, idx) || (lua_only && lua_iscfunction(f->L, idx))) { return 0; }

    satellite_room(L, f, 1);

    if (!lua_getupvalue(f->L, idx, n)) { return 0; }

    lua_pop(f->L, 1);

    return idx;
}
#endif

int sat_getupvalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    int n = (int)luaL_checkinteger(L, 3);

    const char *name;

    satellite_room(L, f, 1);

    name = lua_getupvalue(f->L, idx, n);

    if (name) { lua_pushstring(L, name); }

    else { lua_pushnil(L); }

    return 1;
}

int sat_setupvalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    int n = (int)luaL_checkinteger(L, 3);

    const char *name;

    satellite_need(L, f, 1);

    name = lua_setupvalue(f->L, idx, n);

    if (name) { lua_pushstring(L, name); }

    else { lua_pushnil(L); }

    return 1;
}

#ifdef SILO_HAS_UPVALUEID
int sat_upvalueid(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_upvalue(L, f, 2, 0);

    void *id = idx ? lua_upvalueid(f->L, idx, (int)luaL_checkinteger(L, 3)) : NULL;

    if (id)
    {
        char buf[32];

        sprintf(buf, "%p", id);

        lua_pushstring(L, buf);
    }
    else
    {
        lua_pushnil(L);
    }

    return 1;
}

int sat_upvaluejoin(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int f1 = satellite_upvalue(L, f, 2, 1);

    int f2 = satellite_upvalue(L, f, 4, 1);

    if (!f1 || !f2) { return luaL_error(L, "invalid upvalue index"); }

    lua_upvaluejoin(f->L, f1, (int)luaL_checkinteger(L, 3), f2, (int)luaL_checkinteger(L, 5));

    return 0;
}
#endif

int sat_ref(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_table(L, f, 2);

    satellite_need(L, f, 1);

    satellite_room(L, f, 2);

    lua_pushinteger(L, luaL_ref(f->L, idx));

    return 1;
}

int sat_unref(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_table(L, f, 2);

    int ref = (int)luaL_checkinteger(L, 3);

    satellite_room(L, f, 2);

    luaL_unref(f->L, idx, ref);

    return 0;
}

int sat_newmetatable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const char *name = luaL_checkstring(L, 2);

    satellite_room(L, f, 3);

    lua_pushboolean(L, luaL_newmetatable(f->L, name));

    return 1;
}

int sat_getmetafield(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    const char *event = luaL_checkstring(L, 3);

    satellite_room(L, f, 2);

    lua_pushboolean(L, luaL_getmetafield(f->L, idx, event));

    return 1;
}

int sat_callmeta(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    const char *event = luaL_checkstring(L, 3);

    int top = lua_gettop(f->L);

    satellite_room(L, f, 3);

    lua_pushcfunction(f->L, op_callmeta);

    lua_pushvalue(f->L, idx);

    lua_pushstring(f->L, event);

    satellite_pcall(L, f, 2, LUA_MULTRET);

    lua_pushboolean(L, lua_gettop(f->L) > top);

    return 1;
}

#ifdef SILO_HAS_TRACEBACK
int sat_traceback(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    size_t len;

    const char *s;

    luaL_traceback(f->L, f->L, luaL_optstring(L, 2, NULL), (int)luaL_optinteger(L, 3, 1));

    s = lua_tolstring(f->L, -1, &len);

    if (s) { lua_pushlstring(L, s, len); }
    else { lua_pushnil(L); }

    lua_pop(f->L, 1);

    return 1;
}
#endif

#ifdef SILO_HAS_VERSION
int sat_version(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    // 5.2-5.3: lua_version returns const lua_Number* (pointer)
    // 5.4+: lua_version returns lua_Number (value)
#ifdef SILO_VERSION_RETURNS_VALUE
    lua_pushnumber(L, lua_version(f->L));
#else
    lua_pushnumber(L, *lua_version(f->L));
#endif

    return 1;
}
#endif

#ifdef SILO_HAS_WARNING
int sat_warning(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_warning(f->L, luaL_checkstring(L, 2), lua_toboolean(L, 3));

    return 0;
}
#endif
