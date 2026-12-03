/*
** silo_access.c - Type checking and value access methods
*/

#include "lunarsilo.h"

// Comparisons can run metamethods, so they are called inside the satellite, protected.
// Arguments: operator, left, right

#ifdef SILO_HAS_EQUAL
static int op_equal(lua_State *C)
{
    lua_pushboolean(C, lua_equal(C, 2, 3));

    return 1;
}

static int op_lessthan(lua_State *C)
{
    lua_pushboolean(C, lua_lessthan(C, 2, 3));

    return 1;
}
#endif

#ifdef SILO_HAS_COMPARE
static int op_compare(lua_State *C)
{
    lua_pushboolean(C, lua_compare(C, 2, 3, (int)lua_tointeger(C, 1)));

    return 1;
}
#endif

static int satellite_compare(lua_State *L, Satellite *f, int a, int b, lua_CFunction fn, int op)
{
    int result;

    if (lua_isnone(f->L, a) || lua_isnone(f->L, b)) { lua_pushboolean(L, 0); return 1; }

    satellite_room(L, f, 4);

    lua_pushcfunction(f->L, fn);

    lua_pushinteger(f->L, op);

    lua_pushvalue(f->L, a);

    lua_pushvalue(f->L, b);

    satellite_pcall(L, f, 3, 1);

    result = lua_toboolean(f->L, -1);

    lua_pop(f->L, 1);

    lua_pushboolean(L, result);

    return 1;
}

int sat_isnumber(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isnumber(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_isstring(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isstring(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_iscfunction(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_iscfunction(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_isuserdata(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isuserdata(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_isfunction(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isfunction(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_istable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_istable(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_isnil(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isnil(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_isboolean(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isboolean(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_isthread(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isthread(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_islightuserdata(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_islightuserdata(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_isnone(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isnone(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_isnoneornil(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isnoneornil(f->L, satellite_index(L, f, 2)));

    return 1;
}

#ifdef SILO_HAS_ISINTEGER
int sat_isinteger(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_isinteger(f->L, satellite_index(L, f, 2)));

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

    lua_pushinteger(L, lua_type(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_typename(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_Integer tp = luaL_checkinteger(L, 2);

    if (tp < LUA_TNONE || tp > LUA_TTHREAD) { return luaL_error(L, "invalid type code %d", (int)tp); }

    lua_pushstring(L, lua_typename(f->L, (int)tp));

    return 1;
}

int sat_typenameof(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_index(L, f, 2);

    lua_pushstring(L, lua_typename(f->L, lua_type(f->L, idx)));

    return 1;
}

int sat_tonumber(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_index(L, f, 2);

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

    int idx = satellite_index(L, f, 2);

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

    lua_pushboolean(L, lua_toboolean(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_tostring(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    size_t len;

    const char *s = lua_tolstring(f->L, satellite_index(L, f, 2), &len);

    if (s) { lua_pushlstring(L, s, len); }
    else { lua_pushnil(L); }

    return 1;
}

int sat_tolstring(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    size_t len;

    const char *s = lua_tolstring(f->L, satellite_index(L, f, 2), &len);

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

    lua_pushinteger(L, (lua_Integer)lua_rawlen(f->L, satellite_index(L, f, 2)));

    return 1;
}

int sat_topointer(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const void *p = lua_topointer(f->L, satellite_index(L, f, 2));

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

    return satellite_compare(L, f, satellite_index(L, f, 2), satellite_index(L, f, 3), op_equal, 0);
}

int sat_lessthan(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    return satellite_compare(L, f, satellite_index(L, f, 2), satellite_index(L, f, 3), op_lessthan, 0);
}
#endif

int sat_rawequal(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_rawequal(f->L, satellite_index(L, f, 2), satellite_index(L, f, 3)));

    return 1;
}

#ifdef SILO_HAS_COMPARE
int sat_compare(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_Integer op = luaL_checkinteger(L, 4);

    if (op < LUA_OPEQ || op > LUA_OPLE) { return luaL_error(L, "invalid comparison operator %d", (int)op); }

    return satellite_compare(L, f, satellite_index(L, f, 2), satellite_index(L, f, 3), op_compare, (int)op);
}
#endif
