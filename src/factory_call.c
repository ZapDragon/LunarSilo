////////////////////////////////////////////////
//                                            //
//      LUA FACTORY - factory_call.c          //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Load, call, GC                           //
//   miscellaneous functions                  //
//                                            //
////////////////////////////////////////////////

#include "factory.h"

int f_call(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_call(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3));

    return 0;
}

int f_pcall(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int status = lua_pcall(f->L, (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3), (int)luaL_optinteger(L, 4, 0));

    lua_pushinteger(L, status);

    return 1;
}

int f_loadstring(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    size_t len;

    const char *s = luaL_checklstring(L, 2, &len);

    const char *chunkname = luaL_optstring(L, 3, s);

    int status;

#ifdef FACTORY_HAS_LOADBUFFERX
    status = luaL_loadbufferx(f->L, s, len, chunkname, NULL);
#else
    status = luaL_loadbuffer(f->L, s, len, chunkname);
#endif

    lua_pushinteger(L, status);

    if (status != 0)
    {
        size_t elen;

        const char *err = lua_tolstring(f->L, -1, &elen);

        if (err) { lua_pushlstring(L, err, elen); }
        else { lua_pushnil(L); }

        return 2;
    }

    return 1;
}

int f_loadfile(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    const char *filename = luaL_optstring(L, 2, NULL);

    int status;

#ifdef FACTORY_HAS_LOADBUFFERX
    status = luaL_loadfilex(f->L, filename, luaL_optstring(L, 3, NULL));
#else
    status = luaL_loadfile(f->L, filename);
#endif

    lua_pushinteger(L, status);

    if (status != 0)
    {
        size_t elen;

        const char *err = lua_tolstring(f->L, -1, &elen);

        if (err) { lua_pushlstring(L, err, elen); }
        else { lua_pushnil(L); }

        return 2;
    }

    return 1;
}

int f_dostring(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    size_t len;

    const char *s = luaL_checklstring(L, 2, &len);

    const char *chunkname = luaL_optstring(L, 3, s);

    int status;

#ifdef FACTORY_HAS_LOADBUFFERX
    status = luaL_loadbufferx(f->L, s, len, chunkname, NULL);
#else
    status = luaL_loadbuffer(f->L, s, len, chunkname);
#endif

    if (status == 0) { status = lua_pcall(f->L, 0, LUA_MULTRET, 0); }

    lua_pushinteger(L, status);

    if (status != 0)
    {
        size_t elen;

        const char *err = lua_tolstring(f->L, -1, &elen);

        if (err) { lua_pushlstring(L, err, elen); }
        else { lua_pushnil(L); }

        return 2;
    }

    return 1;
}

int f_dofile(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    const char *filename = luaL_optstring(L, 2, NULL);

    int status;

#ifdef FACTORY_HAS_LOADBUFFERX
    status = luaL_loadfilex(f->L, filename, NULL);
#else
    status = luaL_loadfile(f->L, filename);
#endif

    if (status == 0) { status = lua_pcall(f->L, 0, LUA_MULTRET, 0); }

    lua_pushinteger(L, status);

    if (status != 0)
    {
        size_t elen;

        const char *err = lua_tolstring(f->L, -1, &elen);

        if (err) { lua_pushlstring(L, err, elen); }
        else { lua_pushnil(L); }

        return 2;
    }

    return 1;
}

int f_status(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushinteger(L, lua_status(f->L));

    return 1;
}

int f_gc(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    int what = (int)luaL_checkinteger(L, 2);

    int data = (int)luaL_optinteger(L, 3, 0);

#ifdef FACTORY_GC_VARIADIC
    int res = lua_gc(f->L, what, data, (int)luaL_optinteger(L, 4, 0), (int)luaL_optinteger(L, 5, 0));
#else
    int res = lua_gc(f->L, what, data);
#endif

    lua_pushinteger(L, res);

    return 1;
}

int f_error(lua_State *L)
{
    (void)factory_check(L, 1);

    luaL_error(L, "factory:error() cannot be called directly; use factory:pcall() to handle errors in the child state");

    return 0;
}

int f_next(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushboolean(L, lua_next(f->L, (int)luaL_checkinteger(L, 2)));

    return 1;
}

int f_concat(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_concat(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}

#ifdef FACTORY_HAS_LEN
int f_len(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_len(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}
#endif

#ifdef FACTORY_HAS_STRINGTONUMBER
int f_stringtonumber(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_pushinteger(L, (lua_Integer)lua_stringtonumber(f->L, luaL_checkstring(L, 2)));

    return 1;
}
#endif

#ifdef FACTORY_HAS_TOCLOSE
int f_toclose(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_toclose(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}
#endif

#ifdef FACTORY_HAS_CLOSESLOT
int f_closeslot(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    lua_closeslot(f->L, (int)luaL_checkinteger(L, 2));

    return 0;
}
#endif
