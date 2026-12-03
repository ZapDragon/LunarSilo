////////////////////////////////////////////////
//                                            //
//      LUNARSILO - silo_call.c               //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Load, call, GC                           //
//   miscellaneous functions                  //
//                                            //
////////////////////////////////////////////////

#include "lunarsilo.h"

// Most results a call may ask for. Lua keeps the number in a small field, and larger ones corrupt its stack.
#define SILO_MAX_RESULTS 250

// These can run metamethods or raise errors, so they are called inside the satellite, protected.

static int op_next(lua_State *C) { return lua_next(C, 1) ? 2 : 0; }

static int op_concat(lua_State *C) { lua_concat(C, lua_gettop(C)); return 1; }

#ifdef SILO_HAS_LEN
static int op_len(lua_State *C) { lua_len(C, 1); return 1; }
#endif

int sat_call(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int nargs = (int)luaL_checkinteger(L, 2);

    int nresults = (int)luaL_checkinteger(L, 3);

    if (nargs < 0 || nresults < LUA_MULTRET || nresults > SILO_MAX_RESULTS) { return luaL_error(L, "invalid number of arguments or results"); }

    satellite_need(L, f, (long long)nargs + 1);

    satellite_room(L, f, (nresults > 0) ? nresults : 0);

    // An error in the satellite is raised here, in the calling state
    satellite_pcall(L, f, nargs, nresults);

    return 0;
}

int sat_pcall(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int nargs = (int)luaL_checkinteger(L, 2);

    int nresults = (int)luaL_checkinteger(L, 3);

    int errfunc = 0;

    if (nargs < 0 || nresults < LUA_MULTRET || nresults > SILO_MAX_RESULTS) { return luaL_error(L, "invalid number of arguments or results"); }

    satellite_need(L, f, (long long)nargs + 1);

    if (luaL_optinteger(L, 4, 0) != 0)
    {
        errfunc = satellite_slot(L, f, 4);

        if (errfunc >= lua_gettop(f->L) - nargs) { return luaL_error(L, "the error handler must be below the called function"); }
    }

    satellite_room(L, f, (nresults > 0) ? nresults : 0);

    lua_pushinteger(L, lua_pcall(f->L, nargs, nresults, errfunc));

    return 1;
}

int sat_loadstring(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    satellite_room(L, f, 1);

    size_t len;

    const char *s = luaL_checklstring(L, 2, &len);

    const char *chunkname = luaL_optstring(L, 3, s);

    int status;

#ifdef SILO_HAS_LOADBUFFERX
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

int sat_loadfile(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    satellite_room(L, f, 1);

    const char *filename = luaL_optstring(L, 2, NULL);

    int status;

#ifdef SILO_HAS_LOADBUFFERX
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

int sat_dostring(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    satellite_room(L, f, 1);

    size_t len;

    const char *s = luaL_checklstring(L, 2, &len);

    const char *chunkname = luaL_optstring(L, 3, s);

    int status;

#ifdef SILO_HAS_LOADBUFFERX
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

int sat_dofile(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    satellite_room(L, f, 1);

    const char *filename = luaL_optstring(L, 2, NULL);

    int status;

#ifdef SILO_HAS_LOADBUFFERX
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

int sat_status(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_pushinteger(L, lua_status(f->L));

    return 1;
}

int sat_gc(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int what = (int)luaL_checkinteger(L, 2);

    int data = (int)luaL_optinteger(L, 3, 0);

#ifdef SILO_GC_VARIADIC
    int res = lua_gc(f->L, what, data, (int)luaL_optinteger(L, 4, 0), (int)luaL_optinteger(L, 5, 0));
#else
    int res = lua_gc(f->L, what, data);
#endif

    lua_pushinteger(L, res);

    return 1;
}

int sat_error(lua_State *L)
{
    (void)satellite_check(L, 1);

    luaL_error(L, "satellite:error() cannot be called directly; use satellite:pcall() to handle errors in the child state");

    return 0;
}

int sat_next(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_table(L, f, 2);

    int key = lua_gettop(f->L);

    satellite_need(L, f, 1);

    satellite_room(L, f, 3);

    lua_pushcfunction(f->L, op_next);

    lua_pushvalue(f->L, idx);

    lua_pushvalue(f->L, key);

    satellite_pcall(L, f, 2, LUA_MULTRET);

    // The key is replaced by the next key and value, or by nothing at the end
    lua_pushboolean(L, lua_gettop(f->L) > key);

    lua_remove(f->L, key);

    return 1;
}

int sat_concat(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int n = (int)luaL_checkinteger(L, 2);

    satellite_need(L, f, n);

    satellite_room(L, f, 1);

    lua_pushcfunction(f->L, op_concat);

    lua_insert(f->L, lua_gettop(f->L) - n);

    satellite_pcall(L, f, n, 1);

    return 0;
}

#ifdef SILO_HAS_LEN
int sat_len(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_value(L, f, 2);

    satellite_room(L, f, 2);

    lua_pushcfunction(f->L, op_len);

    lua_pushvalue(f->L, idx);

    satellite_pcall(L, f, 1, 1);

    return 0;
}
#endif

#ifdef SILO_HAS_STRINGTONUMBER
int sat_stringtonumber(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    const char *s = luaL_checkstring(L, 2);

    satellite_room(L, f, 1);

    lua_pushinteger(L, (lua_Integer)lua_stringtonumber(f->L, s));

    return 1;
}
#endif

#ifdef SILO_HAS_TOCLOSE
int sat_toclose(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    int idx = satellite_slot(L, f, 2);

    // Only values with a __close metamethod, nil and false can be marked
    if (lua_toboolean(f->L, idx))
    {
        satellite_room(L, f, 2);

        if (!luaL_getmetafield(f->L, idx, "__close")) { return luaL_error(L, "satellite value cannot be closed (no __close metamethod)"); }

        lua_pop(f->L, 1);
    }

    lua_toclose(f->L, idx);

    return 0;
}
#endif

#ifdef SILO_HAS_CLOSESLOT
int sat_closeslot(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    lua_closeslot(f->L, satellite_slot(L, f, 2));

    return 0;
}
#endif
