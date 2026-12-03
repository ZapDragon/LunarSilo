////////////////////////////////////////////////
//                                            //
//      LUA FACTORY - factory_table.c         //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Table get/set, arithmetic,               //
//   and related methods                      //
//                                            //
////////////////////////////////////////////////

#include "factory.h"

// =================================================================
// Get functions
// =================================================================

int f_gettable(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

#ifdef FACTORY_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_gettable(f->L, idx));
    return 1;
#else
    lua_gettable(f->L, idx);
    return 0;
#endif
}

int f_getfield(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    const char *k = luaL_checkstring(L, 3);

#ifdef FACTORY_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_getfield(f->L, idx, k));
    return 1;
#else
    lua_getfield(f->L, idx, k);
    return 0;
#endif
}

int f_rawget(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

#ifdef FACTORY_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_rawget(f->L, idx));
    return 1;
#else
    lua_rawget(f->L, idx);
    return 0;
#endif
}

int f_rawgeti(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_Integer n = luaL_checkinteger(L, 3);

#ifdef FACTORY_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_rawgeti(f->L, idx, n));
    return 1;
#else
    lua_rawgeti(f->L, idx, (int)n);
    return 0;
#endif
}

#ifdef FACTORY_HAS_GETI
int f_geti(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushinteger(L, lua_geti(f->L, (int)luaL_checkinteger(L, 2), luaL_checkinteger(L, 3)));

    return 1;
}
#endif

#ifdef FACTORY_HAS_RAWGETP
int f_rawgetp(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushinteger(L, lua_rawgetp(f->L, (int)luaL_checkinteger(L, 2), (const void *)(size_t)luaL_checkinteger(L, 3)));

    return 1;
}
#endif

int f_getglobal(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    const char *name = luaL_checkstring(L, 2);

#ifdef FACTORY_GETTERS_RETURN_TYPE
    lua_pushinteger(L, lua_getglobal(f->L, name));
    return 1;
#else
    lua_getglobal(f->L, name);
    return 0;
#endif
}

int f_createtable(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_createtable(f->L, (int)luaL_optinteger(L, 2, 0), (int)luaL_optinteger(L, 3, 0));

    return 0;
}

int f_newtable(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_newtable(f->L);

    return 0;
}

int f_getmetatable(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushboolean(L, lua_getmetatable(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

#ifdef FACTORY_HAS_FENV
int f_getfenv(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_getfenv(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}
#endif

#ifdef FACTORY_HAS_USERDATAUV
int f_getiuservalue(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushinteger(L, lua_getiuservalue(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3)));

    return 1;
}
#endif

// =================================================================
// Set functions
// =================================================================

int f_settable(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_settable(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}

int f_setfield(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_setfield(f->L, (int)luaL_checkinteger(L, 2), luaL_checkstring(L, 3));

    return 0;
}

int f_rawset(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_rawset(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}

int f_rawseti(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_Integer n = luaL_checkinteger(L, 3);

#ifdef FACTORY_HAS_GETI
    lua_rawseti(f->L, idx, n);
#else
    lua_rawseti(f->L, idx, (int)n);
#endif

    return 0;
}

#ifdef FACTORY_HAS_GETI
int f_seti(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_seti(f->L, (int)luaL_checkinteger(L, 2), luaL_checkinteger(L, 3));

    return 0;
}
#endif

#ifdef FACTORY_HAS_RAWGETP
int f_rawsetp(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_rawsetp(f->L, (int)luaL_checkinteger(L, 2), (const void *)(size_t)luaL_checkinteger(L, 3));

    return 0;
}
#endif

int f_setglobal(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_setglobal(f->L, luaL_checkstring(L, 2));

    return 0;
}

int f_setmetatable(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_setmetatable(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}

#ifdef FACTORY_HAS_FENV
int f_setfenv(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushboolean(L, lua_setfenv(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}
#endif

#ifdef FACTORY_HAS_USERDATAUV
int f_setiuservalue(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushboolean(L, lua_setiuservalue(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3)));

    return 1;
}
#endif

// =================================================================
// Arithmetic
// =================================================================

#ifdef FACTORY_HAS_ARITH
int f_arith(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_arith(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}
#endif
