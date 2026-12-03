////////////////////////////////////////////////
//                                            //
//      LUNARSILO - silo_core.c               //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Module entry point, lifecycle,           //
//   constants, method table                  //
//                                            //
////////////////////////////////////////////////

#include "lunarsilo.h"

// =================================================================
// Lifecycle: close, __gc, __tostring
// =================================================================

int sat_close(lua_State *L)
{
    Satellite *f = satellite_get(L, 1);

    if (!f->closed && f->L)
    {
        // Kill thread if running
        if (f->thread_state == SILO_THREAD_RUNNING && f->thread_created)
        {
            f->kill_flag = 1;
            silo_thread_join(f->thread);
            f->thread_created = 0;
        }
        else if (f->thread_created)
        {
            silo_thread_join(f->thread);
            f->thread_created = 0;
        }

        f->thread_state = SILO_THREAD_IDLE;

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

        silo_mutex_destroy(&f->mutex);

        silo_mutex_destroy(&f->io_mutex);

        if (f->ref > 0)
        {
            lua_getglobal(L, "lunarsilo");

            if (lua_istable(L, -1))
            {
                lua_getfield(L, -1, "constellation");

                if (lua_istable(L, -1))
                {
                    lua_pushnil(L);
#ifdef SILO_HAS_GETI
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

int sat__gc(lua_State *L) { return sat_close(L); }

int sat__tostring(lua_State *L)
{
    Satellite *f = satellite_get(L, 1);

    if (f->closed)
    {
        if (f->name[0]) { lua_pushfstring(L, "Satellite '%s' (closed)", f->name); }

        else { lua_pushstring(L, "Satellite (closed)"); }
    }
    else
    {
        const char *tstate;

        switch (f->thread_state)
        {
            case SILO_THREAD_RUNNING: { tstate = " thread:running"; break; }
            case SILO_THREAD_DEAD:    { tstate = " thread:dead"; break; }
            default:                     { tstate = ""; break; }
        }

        lua_pushfstring(L, "Satellite %s%s%s(%p) [stack: %d%s]", f->name[0] ? "'" : "", f->name, f->name[0] ? "' " : "", (void *)f->L, lua_gettop(f->L), tstate);
    }

    return 1;
}

// 
// Constant accessors
// 

int sat_registryindex(lua_State *L)
{
    (void)satellite_check(L, 1);

    lua_pushinteger(L, LUA_REGISTRYINDEX);

    return 1;
}

#ifdef SILO_HAS_FENV
int sat_globalsindex(lua_State *L)
{
    (void)satellite_check(L, 1);

    lua_pushinteger(L, LUA_GLOBALSINDEX);

    return 1;
}

int sat_environindex(lua_State *L)
{
    (void)satellite_check(L, 1);

    lua_pushinteger(L, LUA_ENVIRONINDEX);

    return 1;
}
#endif

int sat_multret(lua_State *L)
{
    (void)satellite_check(L, 1);

    lua_pushinteger(L, LUA_MULTRET);

    return 1;
}

// 
// Constants table
// 

static void silo_push_constants(lua_State *L)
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
#ifdef SILO_HAS_FENV
    lua_pushinteger(L, LUA_GLOBALSINDEX);   lua_setfield(L, -2, "GLOBALSINDEX");
    lua_pushinteger(L, LUA_ENVIRONINDEX);   lua_setfield(L, -2, "ENVIRONINDEX");
#endif
    lua_pushinteger(L, LUA_MULTRET);        lua_setfield(L, -2, "MULTRET");

    // Ref constants
    lua_pushinteger(L, LUA_NOREF);          lua_setfield(L, -2, "NOREF");
    lua_pushinteger(L, LUA_REFNIL);         lua_setfield(L, -2, "REFNIL");

#ifdef SILO_HAS_ARITH
    // Arithmetic ops
    lua_pushinteger(L, LUA_OPADD);          lua_setfield(L, -2, "OPADD");
    lua_pushinteger(L, LUA_OPSUB);          lua_setfield(L, -2, "OPSUB");
    lua_pushinteger(L, LUA_OPMUL);          lua_setfield(L, -2, "OPMUL");
    lua_pushinteger(L, LUA_OPMOD);          lua_setfield(L, -2, "OPMOD");
    lua_pushinteger(L, LUA_OPPOW);          lua_setfield(L, -2, "OPPOW");
    lua_pushinteger(L, LUA_OPDIV);          lua_setfield(L, -2, "OPDIV");
    lua_pushinteger(L, LUA_OPUNM);          lua_setfield(L, -2, "OPUNM");
#endif

#ifdef SILO_HAS_COMPARE
    // Compare ops
    lua_pushinteger(L, LUA_OPEQ);           lua_setfield(L, -2, "OPEQ");
    lua_pushinteger(L, LUA_OPLT);           lua_setfield(L, -2, "OPLT");
    lua_pushinteger(L, LUA_OPLE);           lua_setfield(L, -2, "OPLE");
#endif

#ifdef SILO_HAS_RIDX_GLOBALS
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

static const luaL_Reg silo_methods[] = {

    // stack
    {"gettop",        sat_gettop},
    {"settop",        sat_settop},
    {"pushvalue",     sat_pushvalue},
    {"remove",        sat_remove},
    {"insert",        sat_insert},
    {"replace",       sat_replace},
#ifdef SILO_HAS_ROTATE
    {"rotate",        sat_rotate},
#endif
#ifdef SILO_HAS_COPY
    {"copy",          sat_copy},
#endif
    {"checkstack",    sat_checkstack},
    {"absindex",      sat_absindex},
    {"pop",           sat_pop},

    // type checking
    {"isnumber",      sat_isnumber},
    {"isstring",      sat_isstring},
    {"iscfunction",   sat_iscfunction},
    {"isuserdata",    sat_isuserdata},
    {"isfunction",    sat_isfunction},
    {"istable",       sat_istable},
    {"isnil",         sat_isnil},
    {"isboolean",     sat_isboolean},
    {"isthread",      sat_isthread},
    {"islightuserdata", sat_islightuserdata},
    {"isnone",        sat_isnone},
    {"isnoneornil",   sat_isnoneornil},
#ifdef SILO_HAS_ISINTEGER
    {"isinteger",     sat_isinteger},
#endif
#ifdef SILO_HAS_ISYIELDABLE
    {"isyieldable",   sat_isyieldable},
#endif

    // access
    {"type",          sat_type},
    {"typename",      sat_typename},
    {"typenameof",    sat_typenameof},
    {"tonumber",      sat_tonumber},
    {"tointeger",     sat_tointeger},
    {"toboolean",     sat_toboolean},
    {"tostring",      sat_tostring},
    {"tolstring",     sat_tolstring},
    {"rawlen",        sat_rawlen},
    {"topointer",     sat_topointer},
    {"rawequal",      sat_rawequal},
#ifdef SILO_HAS_EQUAL
    {"equal",         sat_equal},
    {"lessthan",      sat_lessthan},
#endif
#ifdef SILO_HAS_COMPARE
    {"compare",       sat_compare},
#endif

    // push
    {"pushnil",       sat_pushnil},
    {"pushnumber",    sat_pushnumber},
    {"pushinteger",   sat_pushinteger},
    {"pushstring",    sat_pushstring},
    {"pushboolean",   sat_pushboolean},
    {"pushthread",    sat_pushthread},

    // table get
    {"gettable",      sat_gettable},
    {"getfield",      sat_getfield},
    {"rawget",        sat_rawget},
    {"rawgeti",       sat_rawgeti},
#ifdef SILO_HAS_GETI
    {"geti",          sat_geti},
#endif
#ifdef SILO_HAS_RAWGETP
    {"rawgetp",       sat_rawgetp},
#endif
    {"getglobal",     sat_getglobal},
    {"createtable",   sat_createtable},
    {"newtable",      sat_newtable},
    {"getmetatable",  sat_getmetatable},
#ifdef SILO_HAS_FENV
    {"getfenv",       sat_getfenv},
#endif
#ifdef SILO_HAS_USERDATAUV
    {"getiuservalue", sat_getiuservalue},
#endif

    // table set
    {"settable",      sat_settable},
    {"setfield",      sat_setfield},
    {"rawset",        sat_rawset},
    {"rawseti",       sat_rawseti},
#ifdef SILO_HAS_GETI
    {"seti",          sat_seti},
#endif
#ifdef SILO_HAS_RAWGETP
    {"rawsetp",       sat_rawsetp},
#endif
    {"setglobal",     sat_setglobal},
    {"setmetatable",  sat_setmetatable},
#ifdef SILO_HAS_FENV
    {"setfenv",       sat_setfenv},
#endif
#ifdef SILO_HAS_USERDATAUV
    {"setiuservalue", sat_setiuservalue},
#endif

    // arithmetic
#ifdef SILO_HAS_ARITH
    {"arith",         sat_arith},
#endif

    // load/call
    {"call",          sat_call},
    {"pcall",         sat_pcall},
    {"loadstring",    sat_loadstring},
    {"loadfile",      sat_loadfile},
    {"dostring",      sat_dostring},
    {"dofile",        sat_dofile},

    // coroutine / gc / misc
    {"status",        sat_status},
    {"gc",            sat_gc},
    {"error",         sat_error},
    {"next",          sat_next},
    {"concat",        sat_concat},
#ifdef SILO_HAS_LEN
    {"len",           sat_len},
#endif
#ifdef SILO_HAS_STRINGTONUMBER
    {"stringtonumber", sat_stringtonumber},
#endif
#ifdef SILO_HAS_TOCLOSE
    {"toclose",       sat_toclose},
#endif
#ifdef SILO_HAS_CLOSESLOT
    {"closeslot",     sat_closeslot},
#endif

    // debug
    {"getupvalue",    sat_getupvalue},
    {"setupvalue",    sat_setupvalue},
#ifdef SILO_HAS_UPVALUEID
    {"upvalueid",     sat_upvalueid},
    {"upvaluejoin",   sat_upvaluejoin},
#endif

    // auxiliary
    {"openlibs",      sat_openlibs},
    {"openlib",       sat_openlib},
    {"repl",          sat_repl},
    {"ref",           sat_ref},
    {"unref",         sat_unref},
    {"newmetatable",  sat_newmetatable},
    {"getmetafield",  sat_getmetafield},
    {"callmeta",      sat_callmeta},
#ifdef SILO_HAS_TRACEBACK
    {"traceback",     sat_traceback},
#endif
#ifdef SILO_HAS_VERSION
    {"version",       sat_version},
#endif
#ifdef SILO_HAS_WARNING
    {"warning",       sat_warning},
#endif

    // cross-state
    {"push",          sat_push},
    {"pull",          sat_pull},
    {"pullpop",       sat_pullpop},
    {"pulltable",     sat_pulltable},
    {"xmove",         sat_xmove},
    {"newuserdata",   sat_newuserdata},

    // threading
    {"start_thread",       sat_start_thread},
    {"join_thread",        sat_join_thread},
    {"reset_thread",       sat_reset_thread},
    {"thread_status",      sat_thread_status},
    {"thread_exit_status", sat_thread_exit_status},

    // error log
    {"errors",        sat_errors},
    {"error_count",   sat_error_count},
    {"clear_errors",  sat_clear_errors},

    // I/O control
    {"iomode",        sat_iomode},
    {"output",        sat_output},
    {"clear_output",  sat_clear_output},

    // lifecycle
    {"close",         sat_close},

    // constant accessors
    {"registryindex", sat_registryindex},
#ifdef SILO_HAS_FENV
    {"globalsindex",  sat_globalsindex},
    {"environindex",  sat_environindex},
#endif
    {"multret",       sat_multret},

    {NULL, NULL}
};

// 
// lunarsilo.new()
// 

// 
// Satellite objects
//
// Every satellite has its own metatable. Its __index table holds the everyday methods and 'lua_api', which is bound to
// that satellite. Any other name falls back to the full method list, so older code keeps working. Only what is in the
// __index table shows up in tab completion.
// 

const char silo_marker = 0;

static const luaL_Reg silo_public[] = {
    {"set",          sat_set},
    {"get",          sat_get},
    {"openlibs",     sat_openlibs},
    {"openlib",      sat_openlib},
    {"dostring",     sat_dostring},
    {"dofile",       sat_dofile},
    {"launch",       sat_start_thread},
    {"join",         sat_join_thread},
    {"status",       sat_thread_status},
    {"exit_status",  sat_thread_exit_status},
    {"reset",        sat_reset_thread},
    {"retire",       sat_retire},
    {"detonate",     sat_close},
    {"errors",       sat_errors},
    {"error_count",  sat_error_count},
    {"clear_errors", sat_clear_errors},
    {"iomode",       sat_iomode},
    {"output",       sat_output},
    {"clear_output", sat_clear_output},
    {"repl",         sat_repl},
    {NULL, NULL}
};

// In silo_methods, but not part of the Lua C API
static const char *const silo_not_c_api[] = {
    "openlibs", "openlib", "repl", "start_thread", "join_thread", "reset_thread", "thread_status", "thread_exit_status",
    "errors", "error_count", "clear_errors", "iomode", "output", "clear_output", "close", NULL
};

// Any method name that isn't in the satellite's own list. Upvalues: full method list, lua_api
static int silo_fallback(lua_State *L)
{
    const char *key = (lua_type(L, 2) == LUA_TSTRING) ? lua_tostring(L, 2) : "";

    if (strcmp(key, "lua_api") == 0) { lua_pushvalue(L, lua_upvalueindex(2)); return 1; }

    lua_settop(L, 2);

    lua_rawget(L, lua_upvalueindex(1));

    return 1;
}

static void silo_set_marker(lua_State *L, int kind)
{
    lua_pushlightuserdata(L, (void *)&silo_marker);

    lua_pushinteger(L, kind);

    lua_rawset(L, -3);
}

static int silo_api_tostring(lua_State *L)
{
    Satellite *f = satellite_get(L, 1);

    lua_pushfstring(L, "lua_api (satellite %p%s)", (void *)f->L, f->closed ? ", closed" : "");

    return 1;
}

// Gives the satellite on top of the stack its metatable
static void silo_bind_object(lua_State *L, Satellite *f)
{
    int sat = lua_gettop(L);

    int api = sat + 1;

    int own = sat + 2;

    // lua_api: points at the satellite, and keeps it alive
    *(Satellite **)lua_newuserdata(L, sizeof(Satellite *)) = f;

    lua_createtable(L, 1, 0);

    lua_pushvalue(L, sat);

    lua_rawseti(L, -2, 1);

#if defined(SILO_HAS_FENV)
    lua_setfenv(L, api);
#elif defined(SILO_HAS_USERDATAUV)
    lua_setiuservalue(L, api, 1);
#else
    lua_setuservalue(L, api);
#endif

    luaL_setmetatable(L, SILO_API_METATABLE);

    // The satellite's own list
    lua_newtable(L);

    luaL_setfuncs(L, silo_public, 0);

    lua_pushvalue(L, api);

    lua_setfield(L, own, "lua_api");

    lua_newtable(L);

    lua_getfield(L, LUA_REGISTRYINDEX, "lunarsilo.methods");

    lua_pushvalue(L, api);

    lua_pushcclosure(L, silo_fallback, 2);

    lua_setfield(L, -2, "__index");

    lua_setmetatable(L, own);

    // The satellite's metatable
    lua_newtable(L);

    lua_pushvalue(L, own);

    lua_setfield(L, -2, "__index");

    lua_pushcfunction(L, sat__gc);

    lua_setfield(L, -2, "__gc");

    lua_pushcfunction(L, sat__tostring);

    lua_setfield(L, -2, "__tostring");

    lua_pushboolean(L, 0);

    lua_setfield(L, -2, "__metatable");

    silo_set_marker(L, SILO_KIND_SATELLITE);

    lua_setmetatable(L, sat);

    lua_settop(L, sat);
}

// Metatable of lua_api, and the full method list used by silo_fallback()
static void silo_register_objects(lua_State *L)
{
    int i;

    lua_newtable(L);

    luaL_setfuncs(L, silo_methods, 0);

    lua_setfield(L, LUA_REGISTRYINDEX, "lunarsilo.methods");

    luaL_newmetatable(L, SILO_API_METATABLE);

    lua_newtable(L);

    luaL_setfuncs(L, silo_methods, 0);

    for (i = 0; silo_not_c_api[i]; i++) { lua_pushnil(L); lua_setfield(L, -2, silo_not_c_api[i]); }

    lua_setfield(L, -2, "__index");

    lua_pushcfunction(L, silo_api_tostring);

    lua_setfield(L, -2, "__tostring");

    lua_pushboolean(L, 0);

    lua_setfield(L, -2, "__metatable");

    silo_set_marker(L, SILO_KIND_API);

    lua_pop(L, 1);
}

// Shows or hides lua_api in the satellite's own list. Hidden, it can still be used by name.
void satellite_show_api(lua_State *L, int arg, int show)
{
    int top = lua_gettop(L);

    if (!lua_getmetatable(L, arg)) { return; }

    lua_pushlightuserdata(L, (void *)&silo_marker);

    lua_rawget(L, -2);

    if (lua_tointeger(L, -1) == SILO_KIND_SATELLITE)
    {
        lua_getfield(L, top + 1, "__index");

        // Read through silo_fallback() if it's hidden
        if (show) { lua_getfield(L, -1, "lua_api"); }

        else { lua_pushnil(L); }

        lua_setfield(L, -2, "lua_api");
    }

    lua_settop(L, top);
}

// 
// lunarsilo.new([name])
// 

static int silo_new(lua_State *L)
{
    Satellite *f;

    lua_State *child;

    int ref;

    size_t namelen;

    const char *name = luaL_optlstring(L, 1, "", &namelen);

    if (namelen >= SILO_NAME_SIZE) { return luaL_error(L, "satellite name is too long (max %d)", SILO_NAME_SIZE - 1); }

    child = luaL_newstate();

    if (!child) { return luaL_error(L, "failed to create new lua_State"); }

    f = (Satellite *)lua_newuserdata(L, sizeof(Satellite));

    f->L = child;

    strcpy(f->name, name);

    f->closed = 0;
    f->ref = 0;

    // Threading init
    silo_mutex_init(&f->mutex);

    f->thread_state = SILO_THREAD_IDLE;
    f->thread_created = 0;
    f->thread_code = NULL;
    f->thread_is_file = 0;
    f->thread_exit_status = 0;
    f->kill_flag = 0;

    // Error log init
    errlog_init(&f->errors);

    // I/O init
    f->io_mode = SILO_IO_INHERIT;

    iobuf_init(&f->io_buf);

    silo_mutex_init(&f->io_mutex);

    silo_bind_object(L, f);

    // Store in lunarsilo.constellation[]
    lua_getglobal(L, "lunarsilo");

    if (lua_istable(L, -1))
    {
        lua_getfield(L, -1, "constellation");

        if (lua_istable(L, -1))
        {
            ref = (int)lua_rawlen(L, -1) + 1;

            f->ref = ref;

            lua_pushvalue(L, -3);

#ifdef SILO_HAS_GETI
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
// lunarsilo.list()
// 

static int silo_list(lua_State *L)
{
    int count = 0;

    lua_getglobal(L, "lunarsilo");

    if (lua_istable(L, -1))
    {
        lua_getfield(L, -1, "constellation");

        if (lua_istable(L, -1))
        {
            int len = (int)lua_rawlen(L, -1);

            int i;

            for (i = 1; i <= len; i++)
            {
#ifdef SILO_HAS_GETI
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
// lunarsilo.closeall()
// 

static int silo_closeall(lua_State *L)
{
    int closed = 0;

    lua_getglobal(L, "lunarsilo");

    if (lua_istable(L, -1))
    {
        lua_getfield(L, -1, "constellation");

        if (lua_istable(L, -1))
        {
            int len = (int)lua_rawlen(L, -1);

            int i;

            for (i = 1; i <= len; i++)
            {
#ifdef SILO_HAS_GETI
                lua_geti(L, -1, i);
#else
                lua_rawgeti(L, -1, i);
#endif
                if (!lua_isnil(L, -1))
                {
                    Satellite *fobj = satellite_get(L, -1);

                    if (!fobj->closed && fobj->L)
                    {
                        if (fobj->thread_state == SILO_THREAD_RUNNING && fobj->thread_created)
                        {
                            fobj->kill_flag = 1;
                            silo_thread_join(fobj->thread);
                            fobj->thread_created = 0;
                        }
                        else if (fobj->thread_created)
                        {
                            silo_thread_join(fobj->thread);
                            fobj->thread_created = 0;
                        }

                        fobj->thread_state = SILO_THREAD_IDLE;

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
                        
                        silo_mutex_destroy(&fobj->mutex);
                        
                        silo_mutex_destroy(&fobj->io_mutex);

                        closed++;
                    }

                    lua_pushnil(L);

#ifdef SILO_HAS_GETI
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

// Old names that still work but aren't listed. Upvalue: the constellation table
static int silo_lib_fallback(lua_State *L)
{
    if (lua_type(L, 2) == LUA_TSTRING && strcmp(lua_tostring(L, 2), "open") == 0) { lua_pushvalue(L, lua_upvalueindex(1)); return 1; }

    return 0;
}

static const luaL_Reg silo_lib[] = {
    {"new",      silo_new},
    {"list",     silo_list},
    {"closeall", silo_closeall},
    {NULL, NULL}
};

// 
// luaopen_lunarsilo - module entry point
// 

#if defined(_WIN32) || defined(_WIN64)
#define SILO_EXPORT __declspec(dllexport)
#else
#define SILO_EXPORT
#endif

SILO_EXPORT int luaopen_lunarsilo(lua_State *L)
{
    // Version safety check: catch major.minor mismatches at load time
    const char *runtime_ver;
    
    lua_getglobal(L, "_VERSION");
    
    runtime_ver = lua_tostring(L, -1);
    
    lua_pop(L, 1);
    
    if (runtime_ver && strcmp(runtime_ver, LUA_VERSION) != 0) { return luaL_error(L, "lunarsilo: Lua version mismatch - runtime: %s - required: %s - compiled: " LUA_RELEASE, runtime_ver, LUA_VERSION); }

    silo_register_objects(L);

#ifdef SILO_USE_REGISTER
    luaL_register(L, "lunarsilo", silo_lib);
#else
    luaL_newlib(L, silo_lib);
#endif

    lua_newtable(L);

    // 'open' is the old name of 'constellation'. It still works, but isn't listed
    lua_newtable(L);
    lua_pushvalue(L, -2);
    lua_pushcclosure(L, silo_lib_fallback, 1);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -3);

    lua_setfield(L, -2, "constellation");

    silo_push_constants(L);
    lua_setfield(L, -2, "const");

    lua_pushvalue(L, -1);
    lua_setglobal(L, "lunarsilo");

    return 1;
}
