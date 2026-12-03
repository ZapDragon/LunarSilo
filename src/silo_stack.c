////////////////////////////////////////////////
//                                            //
//      LUNARSILO - silo_stack.c              //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Stack manipulation methods               //
//                                            //
////////////////////////////////////////////////

#include "lunarsilo.h"

int sat_gettop(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushinteger(L, lua_gettop(f->L));

    return 1;
}

int sat_settop(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_settop(f->L, idx);

    return 0;
}

int sat_pushvalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_pushvalue(f->L, idx);

    return 0;
}

int sat_remove(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_remove(f->L, idx);

    return 0;
}

int sat_insert(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_insert(f->L, idx);

    return 0;
}

int sat_replace(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_replace(f->L, idx);

    return 0;
}

// lua_rotate: 5.3+
#ifdef SILO_HAS_ROTATE
int sat_rotate(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    int n = (int)luaL_checkinteger(L, 3);

    lua_rotate(f->L, idx, n);

    return 0;
}
#endif

// lua_copy: 5.2+
#ifdef SILO_HAS_COPY
int sat_copy(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int fromidx = (int)luaL_checkinteger(L, 2);

    int toidx = (int)luaL_checkinteger(L, 3);

    lua_copy(f->L, fromidx, toidx);

    return 0;
}
#endif

int sat_checkstack(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int sz = (int)luaL_checkinteger(L, 2);

    lua_pushboolean(L, lua_checkstack(f->L, sz));

    return 1;
}

int sat_absindex(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = (int)luaL_checkinteger(L, 2);

    lua_pushinteger(L, lua_absindex(f->L, idx));

    return 1;
}

int sat_pop(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int n = (int)luaL_optinteger(L, 2, 1);

    lua_pop(f->L, n);

    return 0;
}
