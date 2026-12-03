////////////////////////////////////////////////
//                                            //
//      LUA FACTORY - factory_openlib.c       //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Library loading: openlibs(), openlib()   //
//   Using dlsym + blacklisting               //
//                                            //
////////////////////////////////////////////////

#include "factory.h"

// Libraries that must never be loaded into a child state
static const char *factory_blocked_libs[] = {
    "factory",
    NULL
};

static int factory_is_blocked(const char *name)
{
    const char **p;
    
    for (p = factory_blocked_libs; *p != NULL; p++)
    {
        if (strcmp(name, *p) == 0) { return 1; }
    }
    return 0;
}

int f_openlibs(lua_State *L)
{
    
    Factory *f = factory_check(L, 1);
    
    luaL_openlibs(f->L);

    // Scrub any blocked libs that may have been preloaded
    lua_pushnil(f->L);
    
    lua_setglobal(f->L, "factory");

    // Also remove from package.loaded and package.preload
    lua_getglobal(f->L, "package");
    
    if (lua_istable(f->L, -1))
    {
        const char **p;
        for (p = factory_blocked_libs; *p != NULL; p++)
        {
            lua_getfield(f->L, -1, "loaded");
            
            if (lua_istable(f->L, -1))
            {
                lua_pushnil(f->L);
                lua_setfield(f->L, -2, *p);
            }
            
            lua_pop(f->L, 1);

            lua_getfield(f->L, -1, "preload");
            
            if (lua_istable(f->L, -1))
            {
                lua_pushnil(f->L);
                lua_setfield(f->L, -2, *p);
            }
            
            lua_pop(f->L, 1);
        }
    }
    lua_pop(f->L, 1);

    if (f->io_mode != FACTORY_IO_INHERIT)
        factory_install_print(f);
    return 0;
}

// Built-in standard library table
typedef struct {
    const char *name;
    const char *global;
    lua_CFunction opener;
} factory_stdlib_entry;

static const factory_stdlib_entry factory_stdlibs[] = {
    {"base",      "_G",             luaopen_base},
    {"table",     LUA_TABLIBNAME,   luaopen_table},
    {"string",    LUA_STRLIBNAME,   luaopen_string},
    {"math",      LUA_MATHLIBNAME,  luaopen_math},
    {"io",        LUA_IOLIBNAME,    luaopen_io},
    {"os",        LUA_OSLIBNAME,    luaopen_os},
    {"debug",     LUA_DBLIBNAME,    luaopen_debug},
    {"package",   LUA_LOADLIBNAME,  luaopen_package},
#ifdef FACTORY_HAS_COROUTINE_LIB
    {"coroutine", LUA_COLIBNAME,    luaopen_coroutine},
#endif
#ifdef FACTORY_HAS_UTF8_LIB
    {"utf8",      LUA_UTF8LIBNAME,  luaopen_utf8},
#endif
    {NULL, NULL, NULL}
};

int f_openlib(lua_State *L)
{
    Factory *f = factory_check(L, 1);
    
    const char *name = luaL_checkstring(L, 2);
    
    const char *blacklist = luaL_optstring(L, 3, NULL);
    
    const factory_stdlib_entry *entry;
    
    lua_CFunction opener = NULL;
    
    const char *global_name = NULL;
    
    int found_stdlib = 0;

    // Block dangerous libraries
    if (factory_is_blocked(name)) { return luaL_error(L, "library '%s' cannot be loaded into a child state", name); }

    // Check standard library table
    for (entry = factory_stdlibs; entry->name != NULL; entry++)
    {
        if (strcmp(name, entry->name) == 0)
        {
            opener = entry->opener;
            
            global_name = entry->global;
            
            found_stdlib = 1;
            
            break;
        }
    }

    // Dynamic lookup via dlsym
    if (!opener)
    {
        char symname[256];
        
        size_t i, namelen = strlen(name);

        if (namelen + 9 > sizeof(symname)) { return luaL_error(L, "library name too long: '%s'", name);}

        memcpy(symname, "luaopen_", 8);
        
        for (i = 0; i < namelen; i++) { symname[8 + i] = (name[i] == '.') ? '_' : name[i]; }
        
        symname[8 + namelen] = '\0';

        opener = factory_dlsym(symname);
        
        if (!opener) { return luaL_error(L, "cannot find C library '%s' (symbol '%s' not found)", name, symname); }

        global_name = name;
    }

    // Load into child state
    factory_requiref(f->L, global_name, opener, 1);

    // Apply blacklist
    if (blacklist && *blacklist)
    {
        if (lua_istable(f->L, -1)) { factory_apply_blacklist(f->L, blacklist); }
    }

    lua_pop(f->L, 1);

    // Reinstall print if we loaded base and io_mode is not inherit
    if (found_stdlib && strcmp(name, "base") == 0 && f->io_mode != FACTORY_IO_INHERIT)
    {
        factory_install_print(f);
    }

    lua_pushboolean(L, 1);
    
    return 1;
}
