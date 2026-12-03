////////////////////////////////////////////////
//                                            //
//      LUNARSILO - silo_api.c                //
//                                            //
//   Description:                             //
//   Everyday satellite methods that have     //
//   no Lua C API counterpart                 //
//                                            //
////////////////////////////////////////////////

#include "lunarsilo.h"

// These can run metamethods or raise errors, so they are called inside the satellite, protected.

static void push_globals(lua_State *C)
{
#if defined(LUA_GLOBALSINDEX)
    lua_pushvalue(C, LUA_GLOBALSINDEX);
#else
    lua_pushglobaltable(C);
#endif
}

// Arguments: path ("package.path"), value. Missing tables along the path are created.
static int op_setpath(lua_State *C)
{
    const char *path = lua_tostring(C, 1);

    const char *dot;

    push_globals(C);

    while ((dot = strchr(path, '.')) != NULL)
    {
        lua_pushlstring(C, path, (size_t)(dot - path));

        lua_gettable(C, -2);

        if (lua_isnil(C, -1))
        {
            lua_pop(C, 1);

            lua_newtable(C);

            lua_pushlstring(C, path, (size_t)(dot - path));

            lua_pushvalue(C, -2);

            lua_settable(C, -4);
        }
        else if (!lua_istable(C, -1) && !lua_isuserdata(C, -1))
        {
            lua_pushlstring(C, lua_tostring(C, 1), (size_t)(dot - lua_tostring(C, 1)));

            return luaL_error(C, "cannot set '%s': '%s' is a %s value", lua_tostring(C, 1), lua_tostring(C, -1), luaL_typename(C, -2));
        }

        lua_remove(C, -2);

        path = dot + 1;
    }

    lua_pushstring(C, path);

    lua_pushvalue(C, 2);

    lua_settable(C, -3);

    return 0;
}

// Argument: path. Returns nil if any part of it is missing.
static int op_getpath(lua_State *C)
{
    const char *path = lua_tostring(C, 1);

    push_globals(C);

    for (;;)
    {
        const char *dot = strchr(path, '.');

        size_t len = dot ? (size_t)(dot - path) : strlen(path);

        if (!lua_istable(C, -1) && !lua_isuserdata(C, -1)) { lua_pushnil(C); return 1; }

        lua_pushlstring(C, path, len);

        lua_gettable(C, -2);

        if (!dot) { return 1; }

        path = dot + 1;
    }
}

static int is_transferable(int tp)
{
    return tp == LUA_TNIL || tp == LUA_TBOOLEAN || tp == LUA_TNUMBER || tp == LUA_TSTRING || tp == LUA_TTABLE;
}

// sat:set(path, value) - sets a global or a field in the satellite. Tables are copied. Returns the satellite
int sat_set(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const char *path = luaL_checkstring(L, 2);

    int seen;

    luaL_checkany(L, 3);

    if (!is_transferable(lua_type(L, 3))) { return luaL_error(L, "satellite:set() cannot transfer %s values", luaL_typename(L, 3)); }

    luaL_checkstack(L, SILO_MAX_TABLE_DEPTH * 3 + 10, "table nested too deeply");

    satellite_room(L, f, SILO_MAX_TABLE_DEPTH * 5 + 10);

    lua_pushcfunction(f->L, op_setpath);

    lua_pushstring(f->L, path);

    lua_newtable(f->L);

    seen = lua_gettop(f->L);

    silo_pull_value(f->L, L, 3, 0, seen);

    lua_remove(f->L, seen);

    satellite_pcall(L, f, 2, 0);

    lua_settop(L, 1);

    return 1;
}

// sat:get(path) - copy of a global or a field in the satellite, or nil
int sat_get(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const char *path = luaL_checkstring(L, 2);

    int tp;

    luaL_checkstack(L, SILO_MAX_TABLE_DEPTH * 5 + 10, "table nested too deeply");

    satellite_room(L, f, SILO_MAX_TABLE_DEPTH * 3 + 10);

    lua_pushcfunction(f->L, op_getpath);

    lua_pushstring(f->L, path);

    satellite_pcall(L, f, 1, 1);

    tp = lua_type(f->L, -1);

    if (!is_transferable(tp))
    {
        lua_pop(f->L, 1);

        return luaL_error(L, "satellite:get() cannot transfer %s values", lua_typename(L, tp));
    }

    lua_newtable(L);

    silo_pull_value(L, f->L, lua_gettop(f->L), 0, lua_gettop(L));

    lua_pop(f->L, 1);

    return 1;
}

// sat:retire() - closes a satellite that has nothing running
int sat_retire(lua_State *L)
{
    Satellite *f = satellite_get(L, 1);

    int running;

    if (f->closed) { return 0; }

    silo_mutex_lock(&f->mutex);

    running = (silo_load(&f->thread_state) == SILO_THREAD_RUNNING);

    silo_mutex_unlock(&f->mutex);

    if (running) { return luaL_error(L, "cannot retire a satellite while its thread is running; join() it first, or detonate() it"); }

    return sat_close(L);
}
