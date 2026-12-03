/*
** silo_access.c - Type checking and value access methods
*/

#include "lunarsilo.h"

int sat_isnumber(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isnumber(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_isstring(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isstring(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_iscfunction(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_iscfunction(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_isuserdata(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isuserdata(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_isfunction(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isfunction(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_istable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_istable(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_isnil(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isnil(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_isboolean(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isboolean(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_isthread(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isthread(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_islightuserdata(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_islightuserdata(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_isnone(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isnone(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_isnoneornil(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isnoneornil(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

#ifdef SILO_HAS_ISINTEGER
int sat_isinteger(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isinteger(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}
#endif

#ifdef SILO_HAS_ISYIELDABLE
int sat_isyieldable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isyieldable(f->L));

    return 1;
}
#endif

int sat_type(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushinteger(L, lua_type(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_typename(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushstring(L, lua_typename(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_typenameof(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_pushstring(L, lua_typename(f->L, lua_type(f->L, idx)));

    return 1;
}

int sat_tonumber(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

#ifdef SILO_HAS_LOADBUFFERX
    int isnum;

    lua_Number n = lua_tonumberx(f->L, idx, &isnum);

    if (isnum) lua_pushnumber(L, n);

    else lua_pushnil(L);

#else
    lua_pushnumber(L, lua_tonumber(f->L, idx));

#endif
    return 1;
}

int sat_tointeger(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

#ifdef SILO_HAS_LOADBUFFERX
    int isnum;

    lua_Integer n = lua_tointegerx(f->L, idx, &isnum);

    if (isnum) { lua_pushinteger(L, n); }
    else { lua_pushnil(L); }

#else
    lua_pushinteger(L, lua_tointeger(f->L, idx));
#endif

    return 1;
}

int sat_toboolean(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_toboolean(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_tostring(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    size_t len;

    const char *s = lua_tolstring(f->L, (int)luaL_checkinteger(L, 2), &len);

    if (s) { lua_pushlstring(L, s, len); }
    else { lua_pushnil(L); }

    return 1;
}

int sat_tolstring(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    size_t len;

    const char *s = lua_tolstring(f->L, (int)luaL_checkinteger(L, 2), &len);

    if (s)
    {
        lua_pushlstring(L, s, len);

        lua_pushinteger(L, (lua_Integer)len);

        return 2;
    }
    lua_pushnil(L);

    return 1;
}

int sat_rawlen(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushinteger(L, (lua_Integer)lua_rawlen(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int sat_topointer(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const void *p = lua_topointer(f->L, (int)luaL_checkinteger(L, 2));

    if (p)
    {
        char buf[32];

        sprintf(buf, "%p", p);

        lua_pushstring(L, buf);

    }
    else
    {
        lua_pushnil(L);
    }
    return 1;
}

#ifdef SILO_HAS_EQUAL
int sat_equal(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_equal(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3)));

    return 1;
}

int sat_lessthan(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_lessthan(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3)));

    return 1;
}
#endif

int sat_rawequal(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_rawequal(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3)));

    return 1;
}

#ifdef SILO_HAS_COMPARE
int sat_compare(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_compare(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3), (int)luaL_checkinteger(L, 4)));

    return 1;
}
#endif
