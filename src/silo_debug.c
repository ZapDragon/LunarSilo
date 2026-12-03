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

int sat_getupvalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const char *name = lua_getupvalue(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3));

    if (name) { lua_pushstring(L, name); }
    else { lua_pushnil(L); }

    return 1;
}

int sat_setupvalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const char *name = lua_setupvalue(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3));

    if (name) { lua_pushstring(L, name); }
    else { lua_pushnil(L); }

    return 1;
}

#ifdef SILO_HAS_UPVALUEID
int sat_upvalueid(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    void *id = lua_upvalueid(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3));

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

    lua_upvaluejoin(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3), (int)luaL_checkinteger(L, 4), (int)luaL_checkinteger(L, 5));

    return 0;
}
#endif

int sat_ref(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushinteger(L, luaL_ref(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_unref(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    luaL_unref(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3));

    return 0;
}

int sat_newmetatable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, luaL_newmetatable(f->L, luaL_checkstring(L, 2)));

    return 1;
}

int sat_getmetafield(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, luaL_getmetafield(f->L, (int)luaL_checkinteger(L, 2), luaL_checkstring(L, 3)));

    return 1;
}

int sat_callmeta(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, luaL_callmeta(f->L, (int)luaL_checkinteger(L, 2), luaL_checkstring(L, 3)));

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
