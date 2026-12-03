////////////////////////////////////////////////
//                                            //
//      LUA FACTORY - factory_push.c          //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Push functions (host values -> child)    //
//                                            //
////////////////////////////////////////////////

#include "factory.h"

int f_pushnil(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushnil(f->L);

    return 0;
}

int f_pushnumber(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushnumber(f->L, luaL_checknumber(L, 2));

    return 0;
}

int f_pushinteger(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushinteger(f->L, luaL_checkinteger(L, 2));

    return 0;
}

int f_pushstring(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    size_t len;

    const char *s = luaL_checklstring(L, 2, &len);

    lua_pushlstring(f->L, s, len);

    return 0;
}

int f_pushboolean(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushboolean(f->L, lua_toboolean(L, 2));

    return 0;
}

int f_pushthread(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushboolean(L, lua_pushthread(f->L));

    return 1;
}
