////////////////////////////////////////////////
//                                            //
//   Factory compat header - Lua 5.1          //
//                                            //
//   Targets: 5.1.1 through 5.1.5            //
//                                            //
//   Feature flags and shims for Lua 5.1      //
//                                            //
////////////////////////////////////////////////

#ifndef FACTORY_COMPAT_LUA51_H
#define FACTORY_COMPAT_LUA51_H

// =========================================================
// Feature manifest: what Lua 5.1 HAS
// =========================================================

#define FACTORY_HAS_FENV
#define FACTORY_HAS_EQUAL
#define FACTORY_HAS_CPCALL

// =========================================================
// Feature manifest: what Lua 5.1 does NOT have
//
// Everything below was introduced in later versions.
// The .c files check FACTORY_HAS_* and these simply
// won't be defined.
// =========================================================

// (no FACTORY_HAS_ROTATE)       -- lua_rotate: 5.3+
// (no FACTORY_HAS_COPY)         -- lua_copy: 5.2+
// (no FACTORY_HAS_ARITH)        -- lua_arith: 5.2+
// (no FACTORY_HAS_COMPARE)      -- lua_compare: 5.2+
// (no FACTORY_HAS_ISINTEGER)    -- lua_isinteger: 5.3+
// (no FACTORY_HAS_ISYIELDABLE)  -- lua_isyieldable: 5.3+
// (no FACTORY_HAS_GETI)         -- lua_geti/lua_seti: 5.3+
// (no FACTORY_HAS_RAWGETP)      -- lua_rawgetp/lua_rawsetp: 5.3+
// (no FACTORY_HAS_LEN)          -- lua_len: 5.2+
// (no FACTORY_HAS_STRINGTONUMBER) -- lua_stringtonumber: 5.3+
// (no FACTORY_HAS_TOCLOSE)      -- lua_toclose: 5.4+
// (no FACTORY_HAS_CLOSESLOT)    -- lua_closeslot: 5.4.3+
// (no FACTORY_HAS_CLOSETHREAD)  -- lua_closethread: 5.4.6+
// (no FACTORY_HAS_WARNING)      -- lua_warning/lua_setwarnf: 5.4+
// (no FACTORY_HAS_USERDATAUV)   -- lua_newuserdatauv etc: 5.4+
// (no FACTORY_HAS_VERSION)      -- lua_version: 5.2+
// (no FACTORY_HAS_UPVALUEID)    -- lua_upvalueid/join: 5.2+
// (no FACTORY_HAS_TRACEBACK)    -- luaL_traceback: 5.2+
// (no FACTORY_GC_VARIADIC)      -- lua_gc variadic: 5.4+

// =========================================================
// Return type flags
// =========================================================

// 5.1: gettable/getfield/rawget/rawgeti/getglobal return void
// 5.3+: they return int (the type)
// (no FACTORY_GETTERS_RETURN_TYPE)

// 5.1: luaL_loadbuffer (no mode param)
// 5.2+: luaL_loadbufferx (with mode param)
// (no FACTORY_HAS_LOADBUFFERX)

// 5.1: luaL_register for module registration
// 5.2+: luaL_newlib
#define FACTORY_USE_REGISTER

// =========================================================
// Shims: provide missing functions for 5.1
// =========================================================

// luaL_setfuncs doesn't exist in 5.1
static void luaL_setfuncs_compat(lua_State *L, const luaL_Reg *l, int nup)
{
    for (; l->name != NULL; l++)
    {
        int i;

        for (i = 0; i < nup; i++) { lua_pushvalue(L, -nup); }

        lua_pushcclosure(L, l->func, nup);

        lua_setfield(L, -(nup + 2), l->name);
    }

    lua_pop(L, nup);
}
#define luaL_setfuncs luaL_setfuncs_compat

#define luaL_newlibtable(L, l) \
    lua_createtable(L, 0, sizeof(l)/sizeof((l)[0]) - 1)

#define luaL_newlib(L, l) \
    (luaL_newlibtable(L, l), luaL_setfuncs(L, l, 0))

// luaL_setmetatable doesn't exist in 5.1
static void luaL_setmetatable_compat(lua_State *L, const char *tname)
{
    lua_getfield(L, LUA_REGISTRYINDEX, tname);

    lua_setmetatable(L, -2);
}
#define luaL_setmetatable luaL_setmetatable_compat

// lua_rawlen doesn't exist in 5.1 (called lua_objlen)
#define lua_rawlen lua_objlen

// lua_absindex doesn't exist in 5.1
static int lua_absindex_compat(lua_State *L, int idx)
{
    if (idx > 0 || idx <= LUA_REGISTRYINDEX) { return idx; }

    return lua_gettop(L) + idx + 1;
}
#define lua_absindex lua_absindex_compat

// luaL_requiref doesn't exist in 5.1
static void factory_requiref(lua_State *L, const char *modname, lua_CFunction openf, int glb)
{
    openf(L);

    if (glb)
    {
        lua_pushvalue(L, -1);

        lua_setglobal(L, modname);
    }
}

#endif // FACTORY_COMPAT_LUA51_H
