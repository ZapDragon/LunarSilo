////////////////////////////////////////////////
//                                            //
//      LUNARSILO - silo_table.c              //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Table get/set, arithmetic,               //
//   and related methods                      //
//                                            //
////////////////////////////////////////////////

#include "lunarsilo.h"

// These can run metamethods or raise errors, so they are called inside the satellite, protected.

static int op_gettable(lua_State *C) { lua_gettable(C, 1); return 1; }

static int op_settable(lua_State *C) { lua_settable(C, 1); return 0; }

static int op_rawset(lua_State *C) { lua_rawset(C, 1); return 0; }

static int op_getglobal(lua_State *C) { lua_getglobal(C, lua_tostring(C, 1)); return 1; }

static int op_setglobal(lua_State *C) { lua_setglobal(C, lua_tostring(C, 1)); return 0; }

#ifdef SILO_HAS_ARITH
// Arguments: operator, then one or two operands
static int op_arith(lua_State *C)
{
    int op = (int)lua_tointeger(C, 1);

    lua_remove(C, 1);

    lua_arith(C, op);

    return 1;
}
#endif

// What the get functions return: the type of the value they pushed, on versions where Lua does too
static int satellite_got(lua_State *L, Satellite *f)
{
#ifdef SILO_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_type(f->L, -1));

    return 1;
#else
    (void)L;

    (void)f;

    return 0;
#endif
}

// =================================================================
// Get functions
// =================================================================

int sat_gettable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    int key = lua_gettop(f->L);

    satellite_need(L, f, 1);

    satellite_room(L, f, 3);

    lua_pushcfunction(f->L, op_gettable);

    lua_pushvalue(f->L, idx);

    lua_pushvalue(f->L, key);

    satellite_pcall(L, f, 2, 1);

    // The result takes the place of the key
    lua_replace(f->L, key);

    return satellite_got(L, f);
}

int sat_getfield(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    const char *k = luaL_checkstring(L, 3);

    satellite_room(L, f, 3);

    lua_pushcfunction(f->L, op_gettable);

    lua_pushvalue(f->L, idx);

    lua_pushstring(f->L, k);

    satellite_pcall(L, f, 2, 1);

    return satellite_got(L, f);
}

int sat_rawget(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_table(L, f, 2);

    satellite_need(L, f, 1);

    lua_rawget(f->L, idx);

    return satellite_got(L, f);
}

int sat_rawgeti(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_table(L, f, 2);

    lua_Integer n = luaL_checkinteger(L, 3);

    satellite_room(L, f, 1);

#ifdef SILO_HAS_GETI
    lua_rawgeti(f->L, idx, n);
#else
    lua_rawgeti(f->L, idx, (int)n);
#endif

    return satellite_got(L, f);
}

#ifdef SILO_HAS_GETI
int sat_geti(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    lua_Integer n = luaL_checkinteger(L, 3);

    satellite_room(L, f, 3);

    lua_pushcfunction(f->L, op_gettable);

    lua_pushvalue(f->L, idx);

    lua_pushinteger(f->L, n);

    satellite_pcall(L, f, 2, 1);

    return satellite_got(L, f);
}
#endif

#ifdef SILO_HAS_RAWGETP
int sat_rawgetp(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_table(L, f, 2);

    const void *p = (const void *)(size_t)luaL_checkinteger(L, 3);

    satellite_room(L, f, 2);

    lua_rawgetp(f->L, idx, p);

    return satellite_got(L, f);
}
#endif

int sat_getglobal(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const char *name = luaL_checkstring(L, 2);

    satellite_room(L, f, 2);

    lua_pushcfunction(f->L, op_getglobal);

    lua_pushstring(f->L, name);

    satellite_pcall(L, f, 1, 1);

    return satellite_got(L, f);
}

int sat_createtable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_Integer narr = luaL_optinteger(L, 2, 0);

    lua_Integer nrec = luaL_optinteger(L, 3, 0);

    if (narr < 0 || nrec < 0 || narr > 100000000 || nrec > 100000000) { return luaL_error(L, "invalid table size"); }

    satellite_room(L, f, 1);

    lua_createtable(f->L, (int)narr, (int)nrec);

    return 0;
}

int sat_newtable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    satellite_room(L, f, 1);

    lua_newtable(f->L);

    return 0;
}

int sat_getmetatable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    satellite_room(L, f, 1);

    lua_pushboolean(L, lua_getmetatable(f->L, idx));

    return 1;
}

#ifdef SILO_HAS_FENV
int sat_getfenv(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    satellite_room(L, f, 1);

    lua_getfenv(f->L, idx);

    return 0;
}
#endif

#ifdef SILO_HAS_USERDATAUV
int sat_getiuservalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    int n = (int)luaL_checkinteger(L, 3);

    if (lua_type(f->L, idx) != LUA_TUSERDATA) { return luaL_error(L, "userdata expected in satellite, got %s", luaL_typename(f->L, idx)); }

    satellite_room(L, f, 1);

    lua_pushinteger(L, lua_getiuservalue(f->L, idx, n));

    return 1;
}
#endif

// =================================================================
// Set functions
// =================================================================

int sat_settable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    int top = lua_gettop(f->L);

    satellite_need(L, f, 2);

    satellite_room(L, f, 4);

    lua_pushcfunction(f->L, op_settable);

    lua_pushvalue(f->L, idx);

    lua_pushvalue(f->L, top - 1);

    lua_pushvalue(f->L, top);

    satellite_pcall(L, f, 3, 0);

    lua_settop(f->L, top - 2);

    return 0;
}

int sat_setfield(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    const char *k = luaL_checkstring(L, 3);

    int top = lua_gettop(f->L);

    satellite_need(L, f, 1);

    satellite_room(L, f, 4);

    lua_pushcfunction(f->L, op_settable);

    lua_pushvalue(f->L, idx);

    lua_pushstring(f->L, k);

    lua_pushvalue(f->L, top);

    satellite_pcall(L, f, 3, 0);

    lua_settop(f->L, top - 1);

    return 0;
}

int sat_rawset(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_table(L, f, 2);

    int top = lua_gettop(f->L);

    satellite_need(L, f, 2);

    satellite_room(L, f, 4);

    // Protected: a nil or NaN key is an error
    lua_pushcfunction(f->L, op_rawset);

    lua_pushvalue(f->L, idx);

    lua_pushvalue(f->L, top - 1);

    lua_pushvalue(f->L, top);

    satellite_pcall(L, f, 3, 0);

    lua_settop(f->L, top - 2);

    return 0;
}

int sat_rawseti(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_table(L, f, 2);

    lua_Integer n = luaL_checkinteger(L, 3);

    satellite_need(L, f, 1);

#ifdef SILO_HAS_GETI
    lua_rawseti(f->L, idx, n);
#else
    lua_rawseti(f->L, idx, (int)n);
#endif

    return 0;
}

#ifdef SILO_HAS_GETI
int sat_seti(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    lua_Integer n = luaL_checkinteger(L, 3);

    int top = lua_gettop(f->L);

    satellite_need(L, f, 1);

    satellite_room(L, f, 4);

    lua_pushcfunction(f->L, op_settable);

    lua_pushvalue(f->L, idx);

    lua_pushinteger(f->L, n);

    lua_pushvalue(f->L, top);

    satellite_pcall(L, f, 3, 0);

    lua_settop(f->L, top - 1);

    return 0;
}
#endif

#ifdef SILO_HAS_RAWGETP
int sat_rawsetp(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_table(L, f, 2);

    const void *p = (const void *)(size_t)luaL_checkinteger(L, 3);

    satellite_need(L, f, 1);

    satellite_room(L, f, 1);

    lua_rawsetp(f->L, idx, p);

    return 0;
}
#endif

int sat_setglobal(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const char *name = luaL_checkstring(L, 2);

    int top = lua_gettop(f->L);

    satellite_need(L, f, 1);

    satellite_room(L, f, 3);

    lua_pushcfunction(f->L, op_setglobal);

    lua_pushstring(f->L, name);

    lua_pushvalue(f->L, top);

    satellite_pcall(L, f, 2, 0);

    lua_settop(f->L, top - 1);

    return 0;
}

int sat_setmetatable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    satellite_need(L, f, 1);

    if (!lua_isnil(f->L, -1) && !lua_istable(f->L, -1)) { return luaL_error(L, "metatable must be a table or nil, got %s", luaL_typename(f->L, -1)); }

    lua_setmetatable(f->L, idx);

    return 0;
}

#ifdef SILO_HAS_FENV
int sat_setfenv(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    satellite_need(L, f, 1);

    if (!lua_istable(f->L, -1)) { return luaL_error(L, "environment must be a table, got %s", luaL_typename(f->L, -1)); }

    lua_pushboolean(L, lua_setfenv(f->L, idx));

    return 1;
}
#endif

#ifdef SILO_HAS_USERDATAUV
int sat_setiuservalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    int n = (int)luaL_checkinteger(L, 3);

    satellite_need(L, f, 1);

    if (lua_type(f->L, idx) != LUA_TUSERDATA) { return luaL_error(L, "userdata expected in satellite, got %s", luaL_typename(f->L, idx)); }

    lua_pushboolean(L, lua_setiuservalue(f->L, idx, n));

    return 1;
}
#endif

// =================================================================
// Arithmetic
// =================================================================

#ifdef SILO_HAS_ARITH
int sat_arith(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_Integer op = luaL_checkinteger(L, 2);

    int top = lua_gettop(f->L);

    int operands = 2;

    int last = LUA_OPUNM;

#ifdef LUA_OPBNOT
    last = LUA_OPBNOT;

    if (op == LUA_OPBNOT) { operands = 1; }
#endif

    if (op == LUA_OPUNM) { operands = 1; }

    if (op < LUA_OPADD || op > last) { return luaL_error(L, "invalid arithmetic operator %d", (int)op); }

    satellite_need(L, f, operands);

    satellite_room(L, f, 4);

    lua_pushcfunction(f->L, op_arith);

    lua_pushinteger(f->L, op);

    if (operands == 2) { lua_pushvalue(f->L, top - 1); }

    lua_pushvalue(f->L, top);

    satellite_pcall(L, f, 1 + operands, 1);

    // The result takes the place of the operands
    lua_replace(f->L, top - operands + 1);

    lua_settop(f->L, top - operands + 1);

    return 0;
}
#endif
