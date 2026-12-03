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

// =================================================================
// Get functions
// =================================================================

int sat_gettable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

#ifdef SILO_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_gettable(f->L, idx));
    return 1;
#else
    lua_gettable(f->L, idx);
    return 0;
#endif
}

int sat_getfield(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    const char *k = luaL_checkstring(L, 3);

#ifdef SILO_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_getfield(f->L, idx, k));
    return 1;
#else
    lua_getfield(f->L, idx, k);
    return 0;
#endif
}

int sat_rawget(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

#ifdef SILO_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_rawget(f->L, idx));
    return 1;
#else
    lua_rawget(f->L, idx);
    return 0;
#endif
}

int sat_rawgeti(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_Integer n = luaL_checkinteger(L, 3);

#ifdef SILO_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_rawgeti(f->L, idx, n));
    return 1;
#else
    lua_rawgeti(f->L, idx, (int)n);
    return 0;
#endif
}

#ifdef SILO_HAS_GETI
int sat_geti(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushinteger(L, lua_geti(f->L, (int)luaL_checkinteger(L, 2), luaL_checkinteger(L, 3)));

    return 1;
}
#endif

#ifdef SILO_HAS_RAWGETP
int sat_rawgetp(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushinteger(L, lua_rawgetp(f->L, (int)luaL_checkinteger(L, 2), (const void *)(size_t)luaL_checkinteger(L, 3)));

    return 1;
}
#endif

int sat_getglobal(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const char *name = luaL_checkstring(L, 2);

#ifdef SILO_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_getglobal(f->L, name));
    return 1;
#else
    lua_getglobal(f->L, name);
    return 0;
#endif
}

int sat_createtable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_createtable(f->L, (int)luaL_optinteger(L, 2, 0), (int)luaL_optinteger(L, 3, 0));

    return 0;
}

int sat_newtable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_newtable(f->L);

    return 0;
}

int sat_getmetatable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_getmetatable(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

#ifdef SILO_HAS_FENV
int sat_getfenv(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_getfenv(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}
#endif

#ifdef SILO_HAS_USERDATAUV
int sat_getiuservalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushinteger(L, lua_getiuservalue(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3)));

    return 1;
}
#endif

// =================================================================
// Set functions
// =================================================================

int sat_settable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_settable(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}

int sat_setfield(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_setfield(f->L, (int)luaL_checkinteger(L, 2), luaL_checkstring(L, 3));

    return 0;
}

int sat_rawset(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_rawset(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}

int sat_rawseti(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_Integer n = luaL_checkinteger(L, 3);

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

    lua_seti(f->L, (int)luaL_checkinteger(L, 2), luaL_checkinteger(L, 3));

    return 0;
}
#endif

#ifdef SILO_HAS_RAWGETP
int sat_rawsetp(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_rawsetp(f->L, (int)luaL_checkinteger(L, 2), (const void *)(size_t)luaL_checkinteger(L, 3));

    return 0;
}
#endif

int sat_setglobal(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_setglobal(f->L, luaL_checkstring(L, 2));

    return 0;
}

int sat_setmetatable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_setmetatable(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}

#ifdef SILO_HAS_FENV
int sat_setfenv(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_setfenv(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}
#endif

#ifdef SILO_HAS_USERDATAUV
int sat_setiuservalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushboolean(L, lua_setiuservalue(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3)));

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

    lua_arith(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}
#endif
