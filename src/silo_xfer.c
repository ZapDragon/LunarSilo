//
//  silo_xfer.c - Cross-state data transfer (push, pull, pullpop, pulltable, xmove)
//

#include "lunarsilo.h"

int sat_push(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);
    
    int nargs = lua_gettop(L);
    
    int i;
    
    for (i = 2; i <= nargs; i++)
    {
        int tp = lua_type(L, i);
        
        switch (tp)
        {
            case LUA_TNIL: { lua_pushnil(f->L); break; }
            
            case LUA_TBOOLEAN: { lua_pushboolean(f->L, lua_toboolean(L, i)); break; }
            
            case LUA_TNUMBER:
#ifdef SILO_HAS_ISINTEGER
                if (lua_isinteger(L, i)) { lua_pushinteger(f->L, lua_tointeger(L, i)); }
                
                else
#endif
                    lua_pushnumber(f->L, lua_tonumber(L, i));
                break;
            case LUA_TSTRING:
            {
                size_t len;
                
                const char *s = lua_tolstring(L, i, &len);
                
                lua_pushlstring(f->L, s, len);
                
                break;
            }
            default: { luaL_error(L, "satellite:push() cannot transfer %s values", lua_typename(L, tp)); break; }
        }
    }
    return 0;
}

int sat_pull(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);
    
    int idx = (int)luaL_checkinteger(L, 2);
    
    int tp = lua_type(f->L, idx);
    
    switch (tp)
    {
        case LUA_TNIL:
        case LUA_TNONE:     { lua_pushnil(L); break; }
        
        case LUA_TBOOLEAN:  { lua_pushboolean(L, lua_toboolean(f->L, idx)); break; }
        
        case LUA_TNUMBER:
#ifdef SILO_HAS_ISINTEGER
            if (lua_isinteger(f->L, idx)) { lua_pushinteger(L, lua_tointeger(f->L, idx)); }
            
            else
#endif
                lua_pushnumber(L, lua_tonumber(f->L, idx));
            break;
            
        case LUA_TSTRING:
        {
            size_t len;
            
            const char *s = lua_tolstring(f->L, idx, &len);
            
            lua_pushlstring(L, s, len);
            
            break;
        }
        default: { lua_pushfstring(L, "<%s: %p>", lua_typename(f->L, tp), lua_topointer(f->L, idx)); break; }
    }
    return 1;
}

int sat_pullpop(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);
    
    int idx = (int)luaL_optinteger(L, 2, -1);
    
    int absidx;
    
    int tp;

    if (lua_gettop(f->L) == 0)
    {
        lua_pushnil(L);
        
        return 1;
    }

    absidx = lua_absindex(f->L, idx);
    
    tp = lua_type(f->L, absidx);
    
    switch (tp)
    {
        case LUA_TNIL:
        case LUA_TNONE: { lua_pushnil(L); break; }
        
        case LUA_TBOOLEAN: { lua_pushboolean(L, lua_toboolean(f->L, absidx)); break; }
        
        case LUA_TNUMBER:
#ifdef SILO_HAS_ISINTEGER
            if (lua_isinteger(f->L, absidx)) { lua_pushinteger(L, lua_tointeger(f->L, absidx)); }
            else
#endif
                lua_pushnumber(L, lua_tonumber(f->L, absidx));
            break;
            
        case LUA_TSTRING:
        {
            size_t len;
            
            const char *s = lua_tolstring(f->L, absidx, &len);
            
            lua_pushlstring(L, s, len);
            
            break;
        }
        default: { lua_pushfstring(L, "<%s: %p>", lua_typename(f->L, tp), lua_topointer(f->L, absidx)); break; }
    }
    if (tp != LUA_TNONE) { lua_remove(f->L, absidx); }
    
    return 1;
}

int sat_pulltable(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);
    
    int idx = (int)luaL_checkinteger(L, 2);
    
    if (!lua_istable(f->L, idx)) { return luaL_error(L, "satellite:pulltable() expected table at index %d, got %s", idx, lua_typename(f->L, lua_type(f->L, idx))); }
    
    // Room for nested tables, which are copied recursively
    if (!lua_checkstack(f->L, SILO_MAX_TABLE_DEPTH * 3 + 10) || !lua_checkstack(L, SILO_MAX_TABLE_DEPTH * 3 + 10)) { return luaL_error(L, "satellite:pulltable() stack overflow"); }

    silo_pull_value(L, f->L, idx, 0);
    
    return 1;
}

int sat_xmove(lua_State *L)
{
    Satellite *f1 = satellite_check(L, 1);
    
    Satellite *f2 = (Satellite *)luaL_checkudata(L, 2, SATELLITE_METATABLE);
    
    int n;
    
    int top;
    
    int i;
    
    if (f2->closed) { luaL_error(L, "attempt to xmove to a closed satellite"); }
    
    if (f2->thread_state == SILO_THREAD_RUNNING) { luaL_error(L, "cannot xmove to a satellite with a running thread"); }
    
    if (f2->thread_state == SILO_THREAD_DEAD) { luaL_error(L, "cannot xmove to a satellite with a dead thread"); }
    
    n = (int)luaL_checkinteger(L, 3);
    
    // Every satellite is its own lua_State with its own memory, so lua_xmove() must never be used here.
    // It hands over raw pointers, which dangle as soon as the source state frees or closes. Copy instead.
    if (f1 == f2) { return 0; }
    
    top = lua_gettop(f1->L);
    
    if (n < 0 || n > top) { return luaL_error(L, "satellite:xmove() cannot move %d values, stack has %d", n, top); }
    
    // Check every value first, so a rejected one leaves both stacks untouched
    for (i = top - n + 1; i <= top; i++)
    {
        int tp = lua_type(f1->L, i);
        
        if (tp == LUA_TFUNCTION || tp == LUA_TUSERDATA || tp == LUA_TLIGHTUSERDATA || tp == LUA_TTHREAD) { return luaL_error(L, "satellite:xmove() cannot transfer %s values", lua_typename(L, tp)); }
    }
    
    // Room for nested tables, which are copied recursively
    if (!lua_checkstack(f1->L, SILO_MAX_TABLE_DEPTH * 3 + 10) || !lua_checkstack(f2->L, n + SILO_MAX_TABLE_DEPTH * 3 + 10)) { return luaL_error(L, "satellite:xmove() stack overflow"); }
    
    for (i = top - n + 1; i <= top; i++) { silo_pull_value(f2->L, f1->L, i, 0); }
    
    lua_pop(f1->L, n);
    
    return 0;
}

int sat_newuserdata(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);
    
    size_t sz = (size_t)luaL_checkinteger(L, 2);
    
#ifdef SILO_HAS_USERDATAUV
    lua_newuserdatauv(f->L, sz, (int)luaL_optinteger(L, 3, 1));
#else
    (void)lua_newuserdata(f->L, sz);
#endif

    return 0;
}
