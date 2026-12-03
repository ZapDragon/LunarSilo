////////////////////////////////////////////////
//                                            //
//      LUA FACTORY - factory_core.c          //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Module entry point, lifecycle,           //
//   constants, method table                  //
//                                            //
////////////////////////////////////////////////

#include "factory.h"

// =================================================================
// Lifecycle: close, __gc, __tostring
// =================================================================

int f_close(lua_State *L)
{
    Factory *f = factory_get(L, 1);

    if (!f->closed && f->L)
    {
        // Kill thread if running
        if (f->thread_state == FACTORY_THREAD_RUNNING && f->thread_created)
        {
            f->kill_flag = 1;
            factory_thread_join(f->thread);
            f->thread_created = 0;
        }
        else if (f->thread_created)
        {
            factory_thread_join(f->thread);
            f->thread_created = 0;
        }

        f->thread_state = FACTORY_THREAD_IDLE;

        if (f->thread_code)
        {
            free(f->thread_code);
            f->thread_code = NULL;
        }

        lua_close(f->L);

        f->L = NULL;

        f->closed = 1;

        errlog_free(&f->errors);

        iobuf_free(&f->io_buf);

        factory_mutex_destroy(&f->mutex);

        factory_mutex_destroy(&f->io_mutex);

        if (f->ref > 0)
        {
            lua_getglobal(L, "factory");

            if (lua_istable(L, -1))
            {
                lua_getfield(L, -1, "open");

                if (lua_istable(L, -1))
                {
                    lua_pushnil(L);
#ifdef FACTORY_HAS_GETI
                    lua_seti(L, -2, f->ref);
#else
                    lua_rawseti(L, -2, f->ref);
#endif
                }

                lua_pop(L, 1);
            }

            lua_pop(L, 1);

            f->ref = 0;
        }
    }

    return 0;
}

int f__gc(lua_State *L) { return f_close(L); }

int f__tostring(lua_State *L)
{
    Factory *f = factory_get(L, 1);

    if (f->closed)
    {
        lua_pushstring(L, "Factory (closed)");
    }
    else
    {
        const char *tstate;

        switch (f->thread_state)
        {
            case FACTORY_THREAD_RUNNING: { tstate = " thread:running"; break; }
            case FACTORY_THREAD_DEAD:    { tstate = " thread:dead"; break; }
            default:                     { tstate = ""; break; }
        }

        lua_pushfstring(L, "Factory (%p) [stack: %d%s]", (void *)f->L, lua_gettop(f->L), tstate);
    }

    return 1;
}

// 
// Constant accessors
// 

int f_registryindex(lua_State *L)
{
    (void)factory_check(L, 1);

    lua_pushinteger(L, LUA_REGISTRYINDEX);

    return 1;
}

#ifdef FACTORY_HAS_FENV
int f_globalsindex(lua_State *L)
{
    (void)factory_check(L, 1);

    lua_pushinteger(L, LUA_GLOBALSINDEX);

    return 1;
}

int f_environindex(lua_State *L)
{
    (void)factory_check(L, 1);

    lua_pushinteger(L, LUA_ENVIRONINDEX);

    return 1;
}
#endif

int f_multret(lua_State *L)
{
    (void)factory_check(L, 1);

    lua_pushinteger(L, LUA_MULTRET);

    return 1;
}

// 
// Constants table
// 

static void factory_push_constants(lua_State *L)
{
    lua_newtable(L);

    // Type constants
    lua_pushinteger(L, LUA_TNONE);          lua_setfield(L, -2, "TNONE");
    lua_pushinteger(L, LUA_TNIL);           lua_setfield(L, -2, "TNIL");
    lua_pushinteger(L, LUA_TBOOLEAN);       lua_setfield(L, -2, "TBOOLEAN");
    lua_pushinteger(L, LUA_TLIGHTUSERDATA); lua_setfield(L, -2, "TLIGHTUSERDATA");
    lua_pushinteger(L, LUA_TNUMBER);        lua_setfield(L, -2, "TNUMBER");
    lua_pushinteger(L, LUA_TSTRING);        lua_setfield(L, -2, "TSTRING");
    lua_pushinteger(L, LUA_TTABLE);         lua_setfield(L, -2, "TTABLE");
    lua_pushinteger(L, LUA_TFUNCTION);      lua_setfield(L, -2, "TFUNCTION");
    lua_pushinteger(L, LUA_TUSERDATA);      lua_setfield(L, -2, "TUSERDATA");
    lua_pushinteger(L, LUA_TTHREAD);        lua_setfield(L, -2, "TTHREAD");

    // Status constants
    lua_pushinteger(L, 0);                  lua_setfield(L, -2, "OK");
    lua_pushinteger(L, LUA_YIELD);          lua_setfield(L, -2, "YIELD");
    lua_pushinteger(L, LUA_ERRRUN);         lua_setfield(L, -2, "ERRRUN");
    lua_pushinteger(L, LUA_ERRSYNTAX);      lua_setfield(L, -2, "ERRSYNTAX");
    lua_pushinteger(L, LUA_ERRMEM);         lua_setfield(L, -2, "ERRMEM");
    lua_pushinteger(L, LUA_ERRERR);         lua_setfield(L, -2, "ERRERR");

    // GC constants
    lua_pushinteger(L, LUA_GCSTOP);         lua_setfield(L, -2, "GCSTOP");
    lua_pushinteger(L, LUA_GCRESTART);      lua_setfield(L, -2, "GCRESTART");
    lua_pushinteger(L, LUA_GCCOLLECT);      lua_setfield(L, -2, "GCCOLLECT");
    lua_pushinteger(L, LUA_GCCOUNT);        lua_setfield(L, -2, "GCCOUNT");
    lua_pushinteger(L, LUA_GCCOUNTB);       lua_setfield(L, -2, "GCCOUNTB");
    lua_pushinteger(L, LUA_GCSTEP);         lua_setfield(L, -2, "GCSTEP");

    // Pseudo-indices
    lua_pushinteger(L, LUA_REGISTRYINDEX);  lua_setfield(L, -2, "REGISTRYINDEX");
#ifdef FACTORY_HAS_FENV
    lua_pushinteger(L, LUA_GLOBALSINDEX);   lua_setfield(L, -2, "GLOBALSINDEX");
    lua_pushinteger(L, LUA_ENVIRONINDEX);   lua_setfield(L, -2, "ENVIRONINDEX");
#endif
    lua_pushinteger(L, LUA_MULTRET);        lua_setfield(L, -2, "MULTRET");

    // Ref constants
    lua_pushinteger(L, LUA_NOREF);          lua_setfield(L, -2, "NOREF");
    lua_pushinteger(L, LUA_REFNIL);         lua_setfield(L, -2, "REFNIL");

#ifdef FACTORY_HAS_ARITH
    // Arithmetic ops
    lua_pushinteger(L, LUA_OPADD);          lua_setfield(L, -2, "OPADD");
    lua_pushinteger(L, LUA_OPSUB);          lua_setfield(L, -2, "OPSUB");
    lua_pushinteger(L, LUA_OPMUL);          lua_setfield(L, -2, "OPMUL");
    lua_pushinteger(L, LUA_OPMOD);          lua_setfield(L, -2, "OPMOD");
    lua_pushinteger(L, LUA_OPPOW);          lua_setfield(L, -2, "OPPOW");
    lua_pushinteger(L, LUA_OPDIV);          lua_setfield(L, -2, "OPDIV");
    lua_pushinteger(L, LUA_OPUNM);          lua_setfield(L, -2, "OPUNM");
#endif

#ifdef FACTORY_HAS_COMPARE
    // Compare ops
    lua_pushinteger(L, LUA_OPEQ);           lua_setfield(L, -2, "OPEQ");
    lua_pushinteger(L, LUA_OPLT);           lua_setfield(L, -2, "OPLT");
    lua_pushinteger(L, LUA_OPLE);           lua_setfield(L, -2, "OPLE");
#endif

#ifdef FACTORY_HAS_RIDX_GLOBALS
    // Registry indices
    lua_pushinteger(L, LUA_RIDX_MAINTHREAD); lua_setfield(L, -2, "RIDX_MAINTHREAD");
    lua_pushinteger(L, LUA_RIDX_GLOBALS);    lua_setfield(L, -2, "RIDX_GLOBALS");
#endif

    // Version info
    lua_pushinteger(L, LUA_VERSION_NUM);    lua_setfield(L, -2, "VERSION_NUM");
    lua_pushstring(L, LUA_VERSION);         lua_setfield(L, -2, "VERSION");
    lua_pushstring(L, LUA_RELEASE);         lua_setfield(L, -2, "RELEASE");
}

// 
// Method registration table
// 

static const luaL_Reg factory_methods[] = {

    // stack
    {"gettop",        f_gettop},
    {"settop",        f_settop},
    {"pushvalue",     f_pushvalue},
    {"remove",        f_remove},
    {"insert",        f_insert},
    {"replace",       f_replace},
#ifdef FACTORY_HAS_ROTATE
    {"rotate",        f_rotate},
#endif
#ifdef FACTORY_HAS_COPY
    {"copy",          f_copy},
#endif
    {"checkstack",    f_checkstack},
    {"absindex",      f_absindex},
    {"pop",           f_pop},

    // type checking
    {"isnumber",      f_isnumber},
    {"isstring",      f_isstring},
    {"iscfunction",   f_iscfunction},
    {"isuserdata",    f_isuserdata},
    {"isfunction",    f_isfunction},
    {"istable",       f_istable},
    {"isnil",         f_isnil},
    {"isboolean",     f_isboolean},
    {"isthread",      f_isthread},
    {"islightuserdata", f_islightuserdata},
    {"isnone",        f_isnone},
    {"isnoneornil",   f_isnoneornil},
#ifdef FACTORY_HAS_ISINTEGER
    {"isinteger",     f_isinteger},
#endif
#ifdef FACTORY_HAS_ISYIELDABLE
    {"isyieldable",   f_isyieldable},
#endif

    // access
    {"type",          f_type},
    {"typename",      f_typename},
    {"typenameof",    f_typenameof},
    {"tonumber",      f_tonumber},
    {"tointeger",     f_tointeger},
    {"toboolean",     f_toboolean},
    {"tostring",      f_tostring},
    {"tolstring",     f_tolstring},
    {"rawlen",        f_rawlen},
    {"topointer",     f_topointer},
    {"rawequal",      f_rawequal},
#ifdef FACTORY_HAS_EQUAL
    {"equal",         f_equal},
    {"lessthan",      f_lessthan},
#endif
#ifdef FACTORY_HAS_COMPARE
    {"compare",       f_compare},
#endif

    // push
    {"pushnil",       f_pushnil},
    {"pushnumber",    f_pushnumber},
    {"pushinteger",   f_pushinteger},
    {"pushstring",    f_pushstring},
    {"pushboolean",   f_pushboolean},
    {"pushthread",    f_pushthread},

    // table get
    {"gettable",      f_gettable},
    {"getfield",      f_getfield},
    {"rawget",        f_rawget},
    {"rawgeti",       f_rawgeti},
#ifdef FACTORY_HAS_GETI
    {"geti",          f_geti},
#endif
#ifdef FACTORY_HAS_RAWGETP
    {"rawgetp",       f_rawgetp},
#endif
    {"getglobal",     f_getglobal},
    {"createtable",   f_createtable},
    {"newtable",      f_newtable},
    {"getmetatable",  f_getmetatable},
#ifdef FACTORY_HAS_FENV
    {"getfenv",       f_getfenv},
#endif
#ifdef FACTORY_HAS_USERDATAUV
    {"getiuservalue", f_getiuservalue},
#endif

    // table set
    {"settable",      f_settable},
    {"setfield",      f_setfield},
    {"rawset",        f_rawset},
    {"rawseti",       f_rawseti},
#ifdef FACTORY_HAS_GETI
    {"seti",          f_seti},
#endif
#ifdef FACTORY_HAS_RAWGETP
    {"rawsetp",       f_rawsetp},
#endif
    {"setglobal",     f_setglobal},
    {"setmetatable",  f_setmetatable},
#ifdef FACTORY_HAS_FENV
    {"setfenv",       f_setfenv},
#endif
#ifdef FACTORY_HAS_USERDATAUV
    {"setiuservalue", f_setiuservalue},
#endif

    // arithmetic
#ifdef FACTORY_HAS_ARITH
    {"arith",         f_arith},
#endif

    // load/call
    {"call",          f_call},
    {"pcall",         f_pcall},
    {"loadstring",    f_loadstring},
    {"loadfile",      f_loadfile},
    {"dostring",      f_dostring},
    {"dofile",        f_dofile},

    // coroutine / gc / misc
    {"status",        f_status},
    {"gc",            f_gc},
    {"error",         f_error},
    {"next",          f_next},
    {"concat",        f_concat},
#ifdef FACTORY_HAS_LEN
    {"len",           f_len},
#endif
#ifdef FACTORY_HAS_STRINGTONUMBER
    {"stringtonumber", f_stringtonumber},
#endif
#ifdef FACTORY_HAS_TOCLOSE
    {"toclose",       f_toclose},
#endif
#ifdef FACTORY_HAS_CLOSESLOT
    {"closeslot",     f_closeslot},
#endif

    // debug
    {"getupvalue",    f_getupvalue},
    {"setupvalue",    f_setupvalue},
#ifdef FACTORY_HAS_UPVALUEID
    {"upvalueid",     f_upvalueid},
    {"upvaluejoin",   f_upvaluejoin},
#endif

    // auxiliary
    {"openlibs",      f_openlibs},
    {"openlib",       f_openlib},
    {"repl",          f_repl},
    {"ref",           f_ref},
    {"unref",         f_unref},
    {"newmetatable",  f_newmetatable},
    {"getmetafield",  f_getmetafield},
    {"callmeta",      f_callmeta},
#ifdef FACTORY_HAS_TRACEBACK
    {"traceback",     f_traceback},
#endif
#ifdef FACTORY_HAS_VERSION
    {"version",       f_version},
#endif
#ifdef FACTORY_HAS_WARNING
    {"warning",       f_warning},
#endif

    // cross-state
    {"push",          f_push},
    {"pull",          f_pull},
    {"pullpop",       f_pullpop},
    {"pulltable",     f_pulltable},
    {"xmove",         f_xmove},
    {"newuserdata",   f_newuserdata},

    // threading
    {"start_thread",       f_start_thread},
    {"join_thread",        f_join_thread},
    {"reset_thread",       f_reset_thread},
    {"thread_status",      f_thread_status},
    {"thread_exit_status", f_thread_exit_status},

    // error log
    {"errors",        f_errors},
    {"error_count",   f_error_count},
    {"clear_errors",  f_clear_errors},

    // I/O control
    {"iomode",        f_iomode},
    {"output",        f_output},
    {"clear_output",  f_clear_output},

    // lifecycle
    {"close",         f_close},

    // constant accessors
    {"registryindex", f_registryindex},
#ifdef FACTORY_HAS_FENV
    {"globalsindex",  f_globalsindex},
    {"environindex",  f_environindex},
#endif
    {"multret",       f_multret},

    {NULL, NULL}
};

// 
// factory.new()
// 

static int factory_new(lua_State *L)
{
    Factory *f;

    lua_State *child;

    int ref;

    child = luaL_newstate();

    if (!child) { return luaL_error(L, "failed to create new lua_State"); }

    f = (Factory *)lua_newuserdata(L, sizeof(Factory));

    f->L = child;
    f->closed = 0;
    f->ref = 0;

    // Threading init
    factory_mutex_init(&f->mutex);

    f->thread_state = FACTORY_THREAD_IDLE;
    f->thread_created = 0;
    f->thread_code = NULL;
    f->thread_is_file = 0;
    f->thread_exit_status = 0;
    f->kill_flag = 0;

    // Error log init
    errlog_init(&f->errors);

    // I/O init
    f->io_mode = FACTORY_IO_INHERIT;

    iobuf_init(&f->io_buf);

    factory_mutex_init(&f->io_mutex);

    luaL_setmetatable(L, FACTORY_METATABLE);

    // Store in factory.open[]
    lua_getglobal(L, "factory");

    if (lua_istable(L, -1))
    {
        lua_getfield(L, -1, "open");

        if (lua_istable(L, -1))
        {
            ref = (int)lua_rawlen(L, -1) + 1;

            f->ref = ref;

            lua_pushvalue(L, -3);

#ifdef FACTORY_HAS_GETI
            lua_seti(L, -2, ref);
#else
            lua_rawseti(L, -2, ref);
#endif
        }

        lua_pop(L, 1);
    }

    lua_pop(L, 1);

    return 1;
}

// 
// factory.list()
// 

static int factory_list(lua_State *L)
{
    int count = 0;

    lua_getglobal(L, "factory");

    if (lua_istable(L, -1))
    {
        lua_getfield(L, -1, "open");

        if (lua_istable(L, -1))
        {
            int len = (int)lua_rawlen(L, -1);

            int i;

            for (i = 1; i <= len; i++)
            {
#ifdef FACTORY_HAS_GETI
                lua_geti(L, -1, i);
#else
                lua_rawgeti(L, -1, i);
#endif
                if (!lua_isnil(L, -1)) { count++; }

                lua_pop(L, 1);
            }
        }

        lua_pop(L, 1);
    }

    lua_pop(L, 1);

    lua_pushinteger(L, count);

    return 1;
}

// 
// factory.closeall()
// 

static int factory_closeall(lua_State *L)
{
    int closed = 0;

    lua_getglobal(L, "factory");

    if (lua_istable(L, -1))
    {
        lua_getfield(L, -1, "open");

        if (lua_istable(L, -1))
        {
            int len = (int)lua_rawlen(L, -1);

            int i;

            for (i = 1; i <= len; i++)
            {
#ifdef FACTORY_HAS_GETI
                lua_geti(L, -1, i);
#else
                lua_rawgeti(L, -1, i);
#endif
                if (!lua_isnil(L, -1))
                {
                    Factory *fobj = factory_get(L, -1);

                    if (!fobj->closed && fobj->L)
                    {
                        if (fobj->thread_state == FACTORY_THREAD_RUNNING && fobj->thread_created)
                        {
                            fobj->kill_flag = 1;
                            factory_thread_join(fobj->thread);
                            fobj->thread_created = 0;
                        }
                        else if (fobj->thread_created)
                        {
                            factory_thread_join(fobj->thread);
                            fobj->thread_created = 0;
                        }

                        fobj->thread_state = FACTORY_THREAD_IDLE;

                        if (fobj->thread_code)
                        {
                            free(fobj->thread_code);
                            fobj->thread_code = NULL;
                        }

                        lua_close(fobj->L);

                        fobj->L = NULL;
                        fobj->closed = 1;
                        fobj->ref = 0;

                        errlog_free(&fobj->errors);
                        
                        iobuf_free(&fobj->io_buf);
                        
                        factory_mutex_destroy(&fobj->mutex);
                        
                        factory_mutex_destroy(&fobj->io_mutex);

                        closed++;
                    }

                    lua_pushnil(L);

#ifdef FACTORY_HAS_GETI
                    lua_seti(L, -3, i);
#else
                    lua_rawseti(L, -3, i);
#endif
                }

                lua_pop(L, 1);
            }
        }

        lua_pop(L, 1);
    }

    lua_pop(L, 1);

    lua_pushinteger(L, closed);

    return 1;
}

// 
// Module library table
// 

static const luaL_Reg factory_lib[] = {
    {"new",      factory_new},
    {"list",     factory_list},
    {"closeall", factory_closeall},
    {NULL, NULL}
};

// 
// luaopen_factory - module entry point
// 

#if defined(_WIN32) || defined(_WIN64)
#define FACTORY_EXPORT __declspec(dllexport)
#else
#define FACTORY_EXPORT
#endif

FACTORY_EXPORT int luaopen_factory(lua_State *L)
{
    // Version safety check: catch major.minor mismatches at load time
    const char *runtime_ver;
    
    lua_getglobal(L, "_VERSION");
    
    runtime_ver = lua_tostring(L, -1);
    
    lua_pop(L, 1);
    
    if (runtime_ver && strcmp(runtime_ver, LUA_VERSION) != 0) { return luaL_error(L, "factory: Lua version mismatch - runtime: %s - required: %s - compiled: " LUA_RELEASE, runtime_ver, LUA_VERSION); }

    luaL_newmetatable(L, FACTORY_METATABLE);

    lua_pushcfunction(L, f__gc);
    lua_setfield(L, -2, "__gc");

    lua_pushcfunction(L, f__tostring);
    lua_setfield(L, -2, "__tostring");

    lua_newtable(L);
    luaL_setfuncs(L, factory_methods, 0);
    lua_setfield(L, -2, "__index");

    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "__metatable");

    lua_pop(L, 1);

#ifdef FACTORY_USE_REGISTER
    luaL_register(L, "factory", factory_lib);
#else
    luaL_newlib(L, factory_lib);
#endif

    lua_newtable(L);
    lua_setfield(L, -2, "open");

    factory_push_constants(L);
    lua_setfield(L, -2, "const");

    lua_pushvalue(L, -1);
    lua_setglobal(L, "factory");

    return 1;
}
