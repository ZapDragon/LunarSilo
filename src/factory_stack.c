////////////////////////////////////////////////
//                                            //
//      LUA FACTORY - factory_stack.c         //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Stack manipulation methods               //
//                                            //
////////////////////////////////////////////////

#include "factory.h"

int f_gettop(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushinteger(L, lua_gettop(f->L));

    return 1;
}

int f_settop(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_settop(f->L, idx);

    return 0;
}

int f_pushvalue(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_pushvalue(f->L, idx);

    return 0;
}

int f_remove(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_remove(f->L, idx);

    return 0;
}

int f_insert(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_insert(f->L, idx);

    return 0;
}

int f_replace(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_replace(f->L, idx);

    return 0;
}

// lua_rotate: 5.3+
#ifdef FACTORY_HAS_ROTATE
int f_rotate(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    int n = (int)luaL_checkinteger(L, 3);

    lua_rotate(f->L, idx, n);

    return 0;
}
#endif

// lua_copy: 5.2+
#ifdef FACTORY_HAS_COPY
int f_copy(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int fromidx = (int)luaL_checkinteger(L, 2);

    int toidx = (int)luaL_checkinteger(L, 3);

    lua_copy(f->L, fromidx, toidx);

    return 0;
}
#endif

int f_checkstack(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int sz = (int)luaL_checkinteger(L, 2);

    lua_pushboolean(L, lua_checkstack(f->L, sz));

    return 1;
}

int f_absindex(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_pushinteger(L, lua_absindex(f->L, idx));

    return 1;
}

int f_pop(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int n = (int)luaL_optinteger(L, 2, 1);

    lua_pop(f->L, n);

    return 0;
}
