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

    lua_Integer idx = luaL_checkinteger(L, 2);

    int top = lua_gettop(f->L);

    // Negative: relative to the top, -1 changes nothing
    if (idx < 0) { idx = top + 1 + idx; }

    if (idx < 0) { return luaL_error(L, "cannot settop below an empty satellite stack (stack has %d values)", top); }

    if (idx > top) { satellite_room(L, f, (idx - top > 1000000) ? -1 : (int)(idx - top)); }

    lua_settop(f->L, (int)idx);

    return 0;
}

int sat_pushvalue(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    satellite_room(L, f, 1);

    lua_pushvalue(f->L, idx);

    return 0;
}

int sat_remove(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_remove(f->L, satellite_slot(L, f, 2));

    return 0;
}

int sat_insert(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_insert(f->L, satellite_slot(L, f, 2));

    return 0;
}

int sat_replace(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_replace(f->L, satellite_slot(L, f, 2));

    return 0;
}

// lua_rotate: 5.3+
#ifdef SILO_HAS_ROTATE
int sat_rotate(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_slot(L, f, 2);

    lua_Integer n = luaL_checkinteger(L, 3);

    int count = lua_gettop(f->L) - idx + 1;

    if (n > count || n < -count) { return luaL_error(L, "cannot rotate %d values by %d", count, (int)n); }

    lua_rotate(f->L, idx, (int)n);

    return 0;
}
#endif

// lua_copy: 5.2+
#ifdef SILO_HAS_COPY
int sat_copy(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int fromidx = satellite_value(L, f, 2);

    lua_copy(f->L, fromidx, satellite_slot(L, f, 3));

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

    lua_Integer n = luaL_optinteger(L, 2, 1);

    int top = lua_gettop(f->L);

    if (n < 0 || n > top) { return luaL_error(L, "cannot pop %d values, satellite stack has %d", (int)n, top); }

    lua_pop(f->L, (int)n);

    return 0;
}
