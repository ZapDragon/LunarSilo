////////////////////////////////////////////////
//                                            //
//   factory.h - Shared header                //
//                                            //
//   Platform detection, threading,           //
//   Factory struct, utility types,           //
//   helper functions, declarations.          //
//                                            //
//   Version-specific logic lives in          //
//   compat/lua5X.h headers.                  //
//                                            //
//   Supports Lua 5.1.1 through 5.5.0        //
//                                            //
////////////////////////////////////////////////

#ifndef FACTORY_H
#define FACTORY_H

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

// =========================================================
// Version-specific compat header
//
// Each header defines FACTORY_HAS_* flags and provides
// shims for missing functions. This is the ONLY place
// that checks LUA_VERSION_NUM.
// =========================================================

#if !defined(LUA_VERSION_NUM)
#error "LUA_VERSION_NUM is not defined. Are you including the right lua.h?"
#endif

#if LUA_VERSION_NUM == 501
#include "compat/lua51.h"
#elif LUA_VERSION_NUM == 502
#include "compat/lua52.h"
#elif LUA_VERSION_NUM == 503
#include "compat/lua53.h"
#elif LUA_VERSION_NUM == 504
#include "compat/lua54.h"
#elif LUA_VERSION_NUM == 505
#include "compat/lua55.h"
#else
#error "Unsupported Lua version"
#endif

// =========================================================
// Platform detection and includes
// =========================================================

#if defined(_WIN32) || defined(_WIN64)
#define FACTORY_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

// =========================================================
// Threading abstraction layer
// =========================================================

#ifdef FACTORY_WINDOWS

typedef HANDLE           factory_thread_t;
typedef CRITICAL_SECTION factory_mutex_t;

#define factory_mutex_init(m)    InitializeCriticalSection(m)
#define factory_mutex_destroy(m) DeleteCriticalSection(m)
#define factory_mutex_lock(m)    EnterCriticalSection(m)
#define factory_mutex_unlock(m)  LeaveCriticalSection(m)

static int factory_thread_create(factory_thread_t *t, DWORD (WINAPI *func)(LPVOID), void *arg)
{
    *t = CreateThread(NULL, 0, func, arg, 0, NULL);

    return (*t == NULL) ? -1 : 0;
}

static void factory_thread_join(factory_thread_t t)
{
    WaitForSingleObject(t, INFINITE);

    CloseHandle(t);
}

#define FACTORY_THREAD_RETURN DWORD WINAPI
#define FACTORY_THREAD_RETURN_VALUE 0

#else // POSIX

#include <pthread.h>

typedef pthread_t       factory_thread_t;
typedef pthread_mutex_t factory_mutex_t;

#define factory_mutex_init(m)    pthread_mutex_init(m, NULL)
#define factory_mutex_destroy(m) pthread_mutex_destroy(m)
#define factory_mutex_lock(m)    pthread_mutex_lock(m)
#define factory_mutex_unlock(m)  pthread_mutex_unlock(m)

static int factory_thread_create(factory_thread_t *t, void *(*func)(void *), void *arg)
{
    return pthread_create(t, NULL, func, arg);
}

static void factory_thread_join(factory_thread_t t)
{
    pthread_join(t, NULL);
}

#define FACTORY_THREAD_RETURN void *
#define FACTORY_THREAD_RETURN_VALUE NULL

#endif

// =========================================================
// Dynamic symbol lookup for openlib()
// =========================================================

#ifdef FACTORY_WINDOWS
static lua_CFunction factory_dlsym(const char *symname)
{
    HMODULE mod = GetModuleHandle(NULL);

    FARPROC p = mod ? GetProcAddress(mod, symname) : NULL;

    if (!p)
    {
        mod = GetModuleHandle("lua55.dll");
        if (!mod) { mod = GetModuleHandle("lua54.dll"); }
        if (!mod) { mod = GetModuleHandle("lua53.dll"); }
        if (!mod) { mod = GetModuleHandle("lua52.dll"); }
        if (!mod) { mod = GetModuleHandle("lua51.dll"); }
        if (!mod) { mod = GetModuleHandle("lua.dll"); }
        if (mod) { p = GetProcAddress(mod, symname); }
    }

    return (lua_CFunction)(void(*)(void))p;
}
#else
static lua_CFunction factory_dlsym(const char *symname)
{
    void *p = dlsym(RTLD_DEFAULT, symname);

    return (lua_CFunction)p;
}
#endif

// =========================================================
// Error log - dynamic array of error strings
// =========================================================

#define FACTORY_ERRLOG_INITIAL 8

typedef struct {
    char **entries;
    int count;
    int capacity;
} FactoryErrorLog;

static void errlog_init(FactoryErrorLog *log)
{
    log->entries = NULL;

    log->count = 0;

    log->capacity = 0;
}

static void errlog_push(FactoryErrorLog *log, const char *msg, size_t len)
{
    char *copy;

    if (log->count >= log->capacity)
    {
        int newcap = (log->capacity == 0) ? FACTORY_ERRLOG_INITIAL : log->capacity * 2;

        char **newbuf = (char **)realloc(log->entries, sizeof(char *) * newcap);

        if (!newbuf) { return; }

        log->entries = newbuf;

        log->capacity = newcap;
    }

    copy = (char *)malloc(len + 1);

    if (!copy) { return; }

    memcpy(copy, msg, len);

    copy[len] = '\0';

    log->entries[log->count++] = copy;
}

static void errlog_clear(FactoryErrorLog *log)
{
    int i;

    for (i = 0; i < log->count; i++) { free(log->entries[i]); }

    log->count = 0;
}

static void errlog_free(FactoryErrorLog *log)
{
    errlog_clear(log);

    free(log->entries);

    log->entries = NULL;

    log->capacity = 0;
}

// =========================================================
// I/O capture buffer - dynamic string buffer
// =========================================================

#define FACTORY_IOBUF_INITIAL 256

typedef struct {
    char *data;
    size_t len;
    size_t capacity;
} FactoryIOBuffer;

static void iobuf_init(FactoryIOBuffer *buf)
{
    buf->data = NULL;

    buf->len = 0;

    buf->capacity = 0;
}

static void iobuf_append(FactoryIOBuffer *buf, const char *s, size_t slen)
{
    if (buf->len + slen + 1 > buf->capacity)
    {
        size_t newcap = buf->capacity == 0 ? FACTORY_IOBUF_INITIAL : buf->capacity;

        char *newdata;

        while (newcap < buf->len + slen + 1) { newcap *= 2; }

        newdata = (char *)realloc(buf->data, newcap);

        if (!newdata) { return; }

        buf->data = newdata;

        buf->capacity = newcap;
    }

    memcpy(buf->data + buf->len, s, slen);

    buf->len += slen;

    buf->data[buf->len] = '\0';
}

static void iobuf_clear(FactoryIOBuffer *buf)
{
    buf->len = 0;

    if (buf->data) { buf->data[0] = '\0'; }
}

static void iobuf_free(FactoryIOBuffer *buf)
{
    free(buf->data);

    buf->data = NULL;

    buf->len = 0;

    buf->capacity = 0;
}

// =========================================================
// Factory userdata type
// =========================================================

#define FACTORY_METATABLE "Factory"

// I/O modes
#define FACTORY_IO_INHERIT 0
#define FACTORY_IO_NULL    1
#define FACTORY_IO_CAPTURE 2

// Thread state
#define FACTORY_THREAD_IDLE    0
#define FACTORY_THREAD_RUNNING 1
#define FACTORY_THREAD_DEAD    2

// Max recursion for pulltable
#define FACTORY_MAX_TABLE_DEPTH 50

typedef struct Factory Factory;

struct Factory
{
    lua_State *L;             // the child state
    int closed;               // 1 if already closed
    int ref;                  // reference in factory.open (1-based index)

    // Threading
    factory_thread_t thread;  // thread handle
    factory_mutex_t  mutex;   // protects thread_state
    int thread_state;         // IDLE / RUNNING / DEAD
    int thread_created;       // 1 if thread handle has been used at least once
    char *thread_code;        // code to execute (strdup'd)
    int thread_is_file;       // 1 = dofile, 0 = dostring
    int thread_exit_status;   // lua status from the thread's execution
    volatile int kill_flag;   // set to 1 to kill thread via debug hook

    // Error log
    FactoryErrorLog errors;

    // I/O capture
    int io_mode;              // INHERIT / NULL / CAPTURE
    FactoryIOBuffer io_buf;   // capture buffer
    factory_mutex_t io_mutex; // protects io_buf during capture
};

// =========================================================
// Factory check helpers
// =========================================================

// Get the Factory*, error if closed or thread busy
static Factory *factory_check(lua_State *L, int arg)
{
    Factory *f = (Factory *)luaL_checkudata(L, arg, FACTORY_METATABLE);

    if (f->closed) { luaL_error(L, "attempt to use a closed factory"); }

    if (f->thread_state == FACTORY_THREAD_RUNNING) { luaL_error(L, "cannot access factory while thread is running"); }

    if (f->thread_state == FACTORY_THREAD_DEAD) { luaL_error(L, "factory thread has crashed; call :reset_thread() or :close()"); }

    return f;
}

// Get the Factory* without any checks (for __gc, __tostring)
static Factory *factory_get(lua_State *L, int arg)
{
    return (Factory *)luaL_checkudata(L, arg, FACTORY_METATABLE);
}

// Get Factory* checking only for closed (not thread state)
static Factory *factory_check_alive(lua_State *L, int arg)
{
    Factory *f = (Factory *)luaL_checkudata(L, arg, FACTORY_METATABLE);

    if (f->closed) { luaL_error(L, "attempt to use a closed factory"); }

    return f;
}

// =========================================================
// Internal helpers (used by multiple .c files)
// =========================================================

// Custom print for child states
static int factory_child_print(lua_State *L)
{
    Factory *f;

    int n = lua_gettop(L);

    int i;

    lua_getfield(L, LUA_REGISTRYINDEX, "__factory_ptr");

    f = (Factory *)lua_touserdata(L, -1);

    lua_pop(L, 1);

    if (!f || f->io_mode == FACTORY_IO_NULL) { return 0; }

    if (f->io_mode == FACTORY_IO_CAPTURE)
    {
        factory_mutex_lock(&f->io_mutex);

        for (i = 1; i <= n; i++)
        {
            size_t len;

            const char *s;

            if (i > 1) { iobuf_append(&f->io_buf, "\t", 1); }

            s = lua_tolstring(L, i, &len);

            if (s) { iobuf_append(&f->io_buf, s, len); }
            else { iobuf_append(&f->io_buf, "(null)", 6); }
        }

        iobuf_append(&f->io_buf, "\n", 1);

        factory_mutex_unlock(&f->io_mutex);

        return 0;
    }

    // INHERIT: normal print to stdout
    for (i = 1; i <= n; i++)
    {
        size_t len;

        const char *s;

        if (i > 1) { fputs("\t", stdout); }

        s = lua_tolstring(L, i, &len);

        if (s) { fwrite(s, 1, len, stdout); }
    }

    fputs("\n", stdout);

    fflush(stdout);

    return 0;
}

// Install custom print and store Factory* in child registry
static void factory_install_print(Factory *f)
{
    lua_pushlightuserdata(f->L, (void *)f);

    lua_setfield(f->L, LUA_REGISTRYINDEX, "__factory_ptr");

    lua_pushcfunction(f->L, factory_child_print);

    lua_setglobal(f->L, "print");
}

// Kill hook: fires every N instructions, checks kill_flag
static void factory_kill_hook(lua_State *L, lua_Debug *ar)
{
    Factory *f;

    (void)ar;

    lua_getfield(L, LUA_REGISTRYINDEX, "__factory_ptr");

    f = (Factory *)lua_touserdata(L, -1);

    lua_pop(L, 1);

    if (f && f->kill_flag)
    {
        lua_sethook(L, NULL, 0, 0);

        luaL_error(L, "factory: thread killed");
    }
}

// Install the kill hook on the child state
static void factory_install_kill_hook(Factory *f)
{
    lua_pushlightuserdata(f->L, (void *)f);

    lua_setfield(f->L, LUA_REGISTRYINDEX, "__factory_ptr");

    lua_sethook(f->L, factory_kill_hook, LUA_MASKCOUNT, 1000);
}

// Recursive value transfer from child to host (used by pull, pulltable)
static void factory_pull_value(lua_State *L, lua_State *child, int idx, int depth)
{
    int tp = lua_type(child, idx);

    switch (tp)
    {
        case LUA_TNIL:
        case LUA_TNONE:     { lua_pushnil(L); break; }

        case LUA_TBOOLEAN:  { lua_pushboolean(L, lua_toboolean(child, idx)); break; }

        case LUA_TNUMBER:
#ifdef FACTORY_HAS_ISINTEGER
            if (lua_isinteger(child, idx))
            {
                lua_pushinteger(L, lua_tointeger(child, idx));
            }
            else
#endif
                lua_pushnumber(L, lua_tonumber(child, idx));
            break;

        case LUA_TSTRING:
        {
            size_t len;

            const char *s = lua_tolstring(child, idx, &len);

            lua_pushlstring(L, s, len);

            break;
        }
        case LUA_TTABLE:
        {
            int absidx;

            if (depth >= FACTORY_MAX_TABLE_DEPTH)
            {
                lua_pushstring(L, "<table: max depth exceeded>");

                break;
            }

            absidx = lua_absindex(child, idx);

            lua_newtable(L);

            lua_pushnil(child);

            while (lua_next(child, absidx) != 0)
            {
                factory_pull_value(L, child, -2, depth + 1);

                factory_pull_value(L, child, -1, depth + 1);

                lua_rawset(L, -3);

                lua_pop(child, 1);
            }
            break;
        }
        default:
        {
            lua_pushfstring(L, "<%s: %p>", lua_typename(child, tp), lua_topointer(child, idx));

            break;
        }
    }
}

// Apply a space-delimited blacklist to the table on top of the stack
static void factory_apply_blacklist(lua_State *child, const char *blacklist)
{
    char *buf, *tok;

    size_t len;

    if (!blacklist || !*blacklist) { return; }

    len = strlen(blacklist);

    buf = (char *)malloc(len + 1);

    if (!buf) { return; }

    memcpy(buf, blacklist, len + 1);

    tok = buf;

    while (*tok)
    {
        char *field;

        while (*tok == ' ') { tok++; }

        if (!*tok) { break; }

        field = tok;

        while (*tok && *tok != ' ') { tok++; }

        if (*tok) { *tok = '\0'; tok++; }

        lua_pushnil(child);

        lua_setfield(child, -2, field);
    }

    free(buf);
}

// =========================================================
// Function declarations - grouped by source file
//
// All guards use FACTORY_HAS_* from the compat headers.
// No LUA_VERSION_NUM checks here.
// =========================================================

// factory_stack.c
int f_gettop(lua_State *L);
int f_settop(lua_State *L);
int f_pushvalue(lua_State *L);
int f_remove(lua_State *L);
int f_insert(lua_State *L);
int f_replace(lua_State *L);
#ifdef FACTORY_HAS_ROTATE
int f_rotate(lua_State *L);
#endif
#ifdef FACTORY_HAS_COPY
int f_copy(lua_State *L);
#endif
int f_checkstack(lua_State *L);
int f_absindex(lua_State *L);
int f_pop(lua_State *L);

// factory_access.c
int f_isnumber(lua_State *L);
int f_isstring(lua_State *L);
int f_iscfunction(lua_State *L);
int f_isuserdata(lua_State *L);
int f_isfunction(lua_State *L);
int f_istable(lua_State *L);
int f_isnil(lua_State *L);
int f_isboolean(lua_State *L);
int f_isthread(lua_State *L);
int f_islightuserdata(lua_State *L);
int f_isnone(lua_State *L);
int f_isnoneornil(lua_State *L);
#ifdef FACTORY_HAS_ISINTEGER
int f_isinteger(lua_State *L);
#endif
#ifdef FACTORY_HAS_ISYIELDABLE
int f_isyieldable(lua_State *L);
#endif
int f_type(lua_State *L);
int f_typename(lua_State *L);
int f_typenameof(lua_State *L);
int f_tonumber(lua_State *L);
int f_tointeger(lua_State *L);
int f_toboolean(lua_State *L);
int f_tostring(lua_State *L);
int f_tolstring(lua_State *L);
int f_rawlen(lua_State *L);
int f_topointer(lua_State *L);
#ifdef FACTORY_HAS_EQUAL
int f_equal(lua_State *L);
int f_lessthan(lua_State *L);
#endif
int f_rawequal(lua_State *L);
#ifdef FACTORY_HAS_COMPARE
int f_compare(lua_State *L);
#endif

// factory_push.c
int f_pushnil(lua_State *L);
int f_pushnumber(lua_State *L);
int f_pushinteger(lua_State *L);
int f_pushstring(lua_State *L);
int f_pushboolean(lua_State *L);
int f_pushthread(lua_State *L);

// factory_table.c
int f_gettable(lua_State *L);
int f_getfield(lua_State *L);
int f_rawget(lua_State *L);
int f_rawgeti(lua_State *L);
#ifdef FACTORY_HAS_GETI
int f_geti(lua_State *L);
#endif
#ifdef FACTORY_HAS_RAWGETP
int f_rawgetp(lua_State *L);
#endif
int f_getglobal(lua_State *L);
int f_createtable(lua_State *L);
int f_newtable(lua_State *L);
int f_getmetatable(lua_State *L);
#ifdef FACTORY_HAS_FENV
int f_getfenv(lua_State *L);
#endif
#ifdef FACTORY_HAS_USERDATAUV
int f_getiuservalue(lua_State *L);
#endif
int f_settable(lua_State *L);
int f_setfield(lua_State *L);
int f_rawset(lua_State *L);
int f_rawseti(lua_State *L);
#ifdef FACTORY_HAS_GETI
int f_seti(lua_State *L);
#endif
#ifdef FACTORY_HAS_RAWGETP
int f_rawsetp(lua_State *L);
#endif
int f_setglobal(lua_State *L);
int f_setmetatable(lua_State *L);
#ifdef FACTORY_HAS_FENV
int f_setfenv(lua_State *L);
#endif
#ifdef FACTORY_HAS_USERDATAUV
int f_setiuservalue(lua_State *L);
#endif
#ifdef FACTORY_HAS_ARITH
int f_arith(lua_State *L);
#endif

// factory_call.c
int f_call(lua_State *L);
int f_pcall(lua_State *L);
int f_loadstring(lua_State *L);
int f_loadfile(lua_State *L);
int f_dostring(lua_State *L);
int f_dofile(lua_State *L);
int f_status(lua_State *L);
int f_gc(lua_State *L);
int f_error(lua_State *L);
int f_next(lua_State *L);
int f_concat(lua_State *L);
#ifdef FACTORY_HAS_LEN
int f_len(lua_State *L);
#endif
#ifdef FACTORY_HAS_STRINGTONUMBER
int f_stringtonumber(lua_State *L);
#endif
#ifdef FACTORY_HAS_TOCLOSE
int f_toclose(lua_State *L);
#endif
#ifdef FACTORY_HAS_CLOSESLOT
int f_closeslot(lua_State *L);
#endif

// factory_debug.c
int f_getupvalue(lua_State *L);
int f_setupvalue(lua_State *L);
#ifdef FACTORY_HAS_UPVALUEID
int f_upvalueid(lua_State *L);
int f_upvaluejoin(lua_State *L);
#endif
int f_ref(lua_State *L);
int f_unref(lua_State *L);
int f_newmetatable(lua_State *L);
int f_getmetafield(lua_State *L);
int f_callmeta(lua_State *L);
#ifdef FACTORY_HAS_TRACEBACK
int f_traceback(lua_State *L);
#endif
#ifdef FACTORY_HAS_VERSION
int f_version(lua_State *L);
#endif
#ifdef FACTORY_HAS_WARNING
int f_warning(lua_State *L);
#endif

// factory_xfer.c
int f_push(lua_State *L);
int f_pull(lua_State *L);
int f_pullpop(lua_State *L);
int f_pulltable(lua_State *L);
int f_xmove(lua_State *L);
int f_newuserdata(lua_State *L);

// factory_thread.c
int f_start_thread(lua_State *L);
int f_join_thread(lua_State *L);
int f_reset_thread(lua_State *L);
int f_thread_status(lua_State *L);
int f_thread_exit_status(lua_State *L);

// factory_io.c
int f_errors(lua_State *L);
int f_error_count(lua_State *L);
int f_clear_errors(lua_State *L);
int f_iomode(lua_State *L);
int f_output(lua_State *L);
int f_clear_output(lua_State *L);

// factory_openlib.c
int f_openlibs(lua_State *L);
int f_openlib(lua_State *L);

// factory_repl.c
int f_repl(lua_State *L);

// factory_core.c
int f_close(lua_State *L);
int f__gc(lua_State *L);
int f__tostring(lua_State *L);
int f_registryindex(lua_State *L);
#ifdef FACTORY_HAS_FENV
int f_globalsindex(lua_State *L);
int f_environindex(lua_State *L);
#endif
int f_multret(lua_State *L);

#endif // FACTORY_H
