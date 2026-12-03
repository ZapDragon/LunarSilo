////////////////////////////////////////////////
//                                            //
//   lunarsilo.h - Shared header                //
//                                            //
//   Platform detection, threading,           //
//   Satellite struct, utility types,           //
//   helper functions, declarations.          //
//                                            //
//   Version-specific logic lives in          //
//   compat/lua5X.h headers.                  //
//                                            //
//   Supports Lua 5.1.1 through 5.5.0        //
//                                            //
////////////////////////////////////////////////

#ifndef SILO_H
#define SILO_H

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

// =========================================================
// Version-specific compat header
//
// Each header defines SILO_HAS_* flags and provides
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
#define SILO_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

// =========================================================
// Threading abstraction layer
// =========================================================

#ifdef SILO_WINDOWS

typedef HANDLE           silo_thread_t;
typedef CRITICAL_SECTION silo_mutex_t;

#define silo_mutex_init(m)    InitializeCriticalSection(m)
#define silo_mutex_destroy(m) DeleteCriticalSection(m)
#define silo_mutex_lock(m)    EnterCriticalSection(m)
#define silo_mutex_unlock(m)  LeaveCriticalSection(m)

static int silo_thread_create(silo_thread_t *t, DWORD (WINAPI *func)(LPVOID), void *arg)
{
    *t = CreateThread(NULL, 0, func, arg, 0, NULL);

    return (*t == NULL) ? -1 : 0;
}

static void silo_thread_join(silo_thread_t t)
{
    WaitForSingleObject(t, INFINITE);

    CloseHandle(t);
}

#define SILO_THREAD_RETURN DWORD WINAPI
#define SILO_THREAD_RETURN_VALUE 0

#else // POSIX

#include <pthread.h>

typedef pthread_t       silo_thread_t;
typedef pthread_mutex_t silo_mutex_t;

#define silo_mutex_init(m)    pthread_mutex_init(m, NULL)
#define silo_mutex_destroy(m) pthread_mutex_destroy(m)
#define silo_mutex_lock(m)    pthread_mutex_lock(m)
#define silo_mutex_unlock(m)  pthread_mutex_unlock(m)

static int silo_thread_create(silo_thread_t *t, void *(*func)(void *), void *arg)
{
    return pthread_create(t, NULL, func, arg);
}

static void silo_thread_join(silo_thread_t t)
{
    pthread_join(t, NULL);
}

#define SILO_THREAD_RETURN void *
#define SILO_THREAD_RETURN_VALUE NULL

#endif

// =========================================================
// Dynamic symbol lookup for openlib()
// =========================================================

#ifdef SILO_WINDOWS
static lua_CFunction silo_dlsym(const char *symname)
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
static lua_CFunction silo_dlsym(const char *symname)
{
    void *p = dlsym(RTLD_DEFAULT, symname);

    return (lua_CFunction)p;
}
#endif

// =========================================================
// Error log - dynamic array of error strings
// =========================================================

#define SILO_ERRLOG_INITIAL 8

typedef struct {
    char **entries;
    int count;
    int capacity;
} SatelliteErrorLog;

static void errlog_init(SatelliteErrorLog *log)
{
    log->entries = NULL;

    log->count = 0;

    log->capacity = 0;
}

static void errlog_push(SatelliteErrorLog *log, const char *msg, size_t len)
{
    char *copy;

    if (log->count >= log->capacity)
    {
        int newcap = (log->capacity == 0) ? SILO_ERRLOG_INITIAL : log->capacity * 2;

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

static void errlog_clear(SatelliteErrorLog *log)
{
    int i;

    for (i = 0; i < log->count; i++) { free(log->entries[i]); }

    log->count = 0;
}

static void errlog_free(SatelliteErrorLog *log)
{
    errlog_clear(log);

    free(log->entries);

    log->entries = NULL;

    log->capacity = 0;
}

// =========================================================
// I/O capture buffer - dynamic string buffer
// =========================================================

#define SILO_IOBUF_INITIAL 256

typedef struct {
    char *data;
    size_t len;
    size_t capacity;
} SatelliteIOBuffer;

static void iobuf_init(SatelliteIOBuffer *buf)
{
    buf->data = NULL;

    buf->len = 0;

    buf->capacity = 0;
}

static void iobuf_append(SatelliteIOBuffer *buf, const char *s, size_t slen)
{
    if (buf->len + slen + 1 > buf->capacity)
    {
        size_t newcap = buf->capacity == 0 ? SILO_IOBUF_INITIAL : buf->capacity;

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

static void iobuf_clear(SatelliteIOBuffer *buf)
{
    buf->len = 0;

    if (buf->data) { buf->data[0] = '\0'; }
}

static void iobuf_free(SatelliteIOBuffer *buf)
{
    free(buf->data);

    buf->data = NULL;

    buf->len = 0;

    buf->capacity = 0;
}

// =========================================================
// Satellite userdata type
// =========================================================

#define SILO_API_METATABLE "Satellite.lua_api"

// Both kinds of object carry a marker in their metatable, under the address of silo_marker
extern const char silo_marker;

#define SILO_KIND_SATELLITE 1
#define SILO_KIND_API       2

// Longest satellite name, including the terminator
#define SILO_NAME_SIZE 64

// I/O modes
#define SILO_IO_INHERIT 0
#define SILO_IO_NULL    1
#define SILO_IO_CAPTURE 2

// Thread state
#define SILO_THREAD_IDLE    0
#define SILO_THREAD_RUNNING 1
#define SILO_THREAD_DEAD    2

// Max recursion for pulltable
#define SILO_MAX_TABLE_DEPTH 50

typedef struct Satellite Satellite;

// Flags that are read and written by different threads. Acquire/release also makes everything the other thread wrote
// before it changed the flag visible.
#if defined(__GNUC__)
#define silo_load(p)     __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define silo_store(p, v) __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#else
#define silo_load(p)     ((int)InterlockedCompareExchange((volatile LONG *)(p), 0, 0))
#define silo_store(p, v) ((void)InterlockedExchange((volatile LONG *)(p), (v)))
#endif

// Queue of messages between Lua states, see silo_comms.c
typedef struct SiloMessage SiloMessage;

typedef struct
{
#ifdef SILO_WINDOWS
    SRWLOCK lock;
    CONDITION_VARIABLE cond;
#else
    pthread_mutex_t lock;
    pthread_cond_t cond;
#endif
    SiloMessage *head;
    SiloMessage *tail;
    int count;
} SiloChannel;

struct Satellite
{
    lua_State *L;             // the child state
    char name[SILO_NAME_SIZE]; // optional, empty if not set
    int closed;               // 1 if already closed
    int ref;                  // reference in lunarsilo.constellation (1-based index)

    // Threading
    silo_thread_t thread;  // thread handle
    silo_mutex_t  mutex;   // protects thread_state
    int thread_state;         // IDLE / RUNNING / DEAD
    int thread_created;       // 1 if thread handle has been used at least once
    char *thread_code;        // code to execute (strdup'd)
    int thread_is_file;       // 1 = dofile, 0 = dostring
    int thread_exit_status;   // lua status from the thread's execution
    int kill_flag;            // set to 1 to kill thread via debug hook

    // Messages
    SiloChannel inbox;        // main state -> satellite
    SiloChannel outbox;       // satellite -> main state

    // Error log
    SatelliteErrorLog errors;

    // I/O capture
    int io_mode;              // INHERIT / NULL / CAPTURE
    SatelliteIOBuffer io_buf;   // capture buffer
    silo_mutex_t io_mutex; // protects io_buf during capture
};

// =========================================================
// Satellite check helpers
// =========================================================

// Get the Satellite* from a satellite or its lua_api, without any checks (for __gc, __tostring)
static Satellite *satellite_get(lua_State *L, int arg)
{
    void *p = lua_touserdata(L, arg);

    if (p && lua_getmetatable(L, arg))
    {
        int kind;

        lua_pushlightuserdata(L, (void *)&silo_marker);

        lua_rawget(L, -2);

        kind = (int)lua_tointeger(L, -1);

        lua_pop(L, 2);

        if (kind == SILO_KIND_SATELLITE) { return (Satellite *)p; }

        if (kind == SILO_KIND_API) { return *(Satellite **)p; }
    }

    luaL_argerror(L, arg, "Satellite expected");

    return NULL;
}

// Get the Satellite*, error if closed or thread busy
static Satellite *satellite_check(lua_State *L, int arg)
{
    Satellite *f = satellite_get(L, arg);

    if (f->closed) { luaL_error(L, "attempt to use a closed satellite"); }

    if (silo_load(&f->thread_state) == SILO_THREAD_RUNNING) { luaL_error(L, "cannot access satellite while thread is running"); }

    if (silo_load(&f->thread_state) == SILO_THREAD_DEAD) { luaL_error(L, "satellite thread has crashed; call :reset() or :retire()"); }

    // Headroom for what the functions push themselves
    lua_checkstack(f->L, LUA_MINSTACK);

    return f;
}

// Get Satellite* checking only for closed (not thread state)
static Satellite *satellite_check_alive(lua_State *L, int arg)
{
    Satellite *f = satellite_get(L, arg);

    if (f->closed) { luaL_error(L, "attempt to use a closed satellite"); }

    return f;
}

// =========================================================
// Stack safety
//
// The Lua C API trusts its caller: a bad index or count reads and writes memory outside the stack. Every function that
// takes one from Lua code gets it through these helpers, which turn mistakes into normal errors in the calling state.
// =========================================================

// Pseudo-indices that work at the base level of a satellite
static inline int satellite_is_pseudo(lua_Integer idx)
{
#if defined(LUA_GLOBALSINDEX)
    if (idx == LUA_GLOBALSINDEX) { return 1; }
#endif

    return idx == LUA_REGISTRYINDEX;
}

// Makes room for n more values, plus some for internal use.
static inline void satellite_room(lua_State *L, Satellite *f, int n)
{
    if (n < 0 || n > 1000000 || !lua_checkstack(f->L, n + LUA_MINSTACK)) { luaL_error(L, "satellite stack is full (%d values); clear it with settop(0) or pop()", lua_gettop(f->L)); }
}

// Errors unless the stack holds at least n values. Wider than int, so that "arguments + 1" cannot overflow.
static inline void satellite_need(lua_State *L, Satellite *f, long long n)
{
    int top = lua_gettop(f->L);

    if (n < 0 || top < n) { luaL_error(L, "not enough values on the satellite stack (need %d, have %d)", (int)n, top); }
}

// Index argument for reading. A position that doesn't exist reads as 'none'.
static inline int satellite_index(lua_State *L, Satellite *f, int arg)
{
    lua_Integer idx = luaL_checkinteger(L, arg);

    int top = lua_gettop(f->L);

    if (satellite_is_pseudo(idx)) { return (int)idx; }

    if (idx > 0 && idx <= top) { return (int)idx; }

    if (idx < 0 && idx >= -(lua_Integer)top) { return top + 1 + (int)idx; }

    return top + 1;
}

// Index argument that must be an existing stack position. Returns it as a positive index.
static inline int satellite_slot(lua_State *L, Satellite *f, int arg)
{
    int idx = satellite_index(L, f, arg);

    if (idx < 1 || idx > lua_gettop(f->L)) { return luaL_error(L, "invalid satellite stack index (stack has %d values)", lua_gettop(f->L)); }

    return idx;
}

// Index argument that must hold a value: a stack position or a pseudo-index.
static inline int satellite_value(lua_State *L, Satellite *f, int arg)
{
    int idx = satellite_index(L, f, arg);

    if (idx > lua_gettop(f->L)) { return luaL_error(L, "invalid satellite stack index (stack has %d values)", lua_gettop(f->L)); }

    return idx;
}

// Same, and it must be a table.
static inline int satellite_table(lua_State *L, Satellite *f, int arg)
{
    int idx = satellite_value(L, f, arg);

    if (!lua_istable(f->L, idx)) { return luaL_error(L, "table expected in satellite, got %s", luaL_typename(f->L, idx)); }

    return idx;
}

// Calls a function in the satellite. An error there is removed from its stack and raised in the calling state instead:
// outside of a protected call, it would end the whole process.
static inline void satellite_pcall(lua_State *L, Satellite *f, int nargs, int nresults)
{
    if (lua_pcall(f->L, nargs, nresults, 0) != 0)
    {
        size_t len;

        const char *err = lua_tolstring(f->L, -1, &len);

        if (err) { lua_pushlstring(L, err, len); }

        else { lua_pushfstring(L, "(error object is a %s value)", luaL_typename(f->L, -1)); }

        lua_pop(f->L, 1);

        lua_error(L);
    }
}

// =========================================================
// Internal helpers (used by multiple .c files)
// =========================================================

// Custom print for child states
static int silo_child_print(lua_State *L)
{
    Satellite *f;

    int n = lua_gettop(L);

    int i;

    lua_getfield(L, LUA_REGISTRYINDEX, "__satellite_ptr");

    f = (Satellite *)lua_touserdata(L, -1);

    lua_pop(L, 1);

    if (!f || f->io_mode == SILO_IO_NULL) { return 0; }

    if (f->io_mode == SILO_IO_CAPTURE)
    {
        silo_mutex_lock(&f->io_mutex);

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

        silo_mutex_unlock(&f->io_mutex);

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

// Install custom print and store Satellite* in child registry
static void silo_install_print(Satellite *f)
{
    lua_pushlightuserdata(f->L, (void *)f);

    lua_setfield(f->L, LUA_REGISTRYINDEX, "__satellite_ptr");

    lua_pushcfunction(f->L, silo_child_print);

    lua_setglobal(f->L, "print");
}

// Kill hook: fires every N instructions, checks kill_flag
static void silo_kill_hook(lua_State *L, lua_Debug *ar)
{
    Satellite *f;

    (void)ar;

    lua_getfield(L, LUA_REGISTRYINDEX, "__satellite_ptr");

    f = (Satellite *)lua_touserdata(L, -1);

    lua_pop(L, 1);

    if (f && silo_load(&f->kill_flag))
    {
        lua_sethook(L, NULL, 0, 0);

        luaL_error(L, "satellite: thread killed");
    }
}

// Install the kill hook on the child state
static void silo_install_kill_hook(Satellite *f)
{
    lua_pushlightuserdata(f->L, (void *)f);

    lua_setfield(f->L, LUA_REGISTRYINDEX, "__satellite_ptr");

    lua_sethook(f->L, silo_kill_hook, LUA_MASKCOUNT, 1000);
}

// Recursive value transfer from child to host (used by pull, pulltable)
//
// seen: index of a table in L that maps tables already copied to their copies. Each is copied once, so tables that
// contain themselves (like _G) or appear several times keep their shape.
static void silo_pull_value(lua_State *L, lua_State *child, int idx, int depth, int seen)
{
    int tp = lua_type(child, idx);

    switch (tp)
    {
        case LUA_TNIL:
        case LUA_TNONE:     { lua_pushnil(L); break; }

        case LUA_TBOOLEAN:  { lua_pushboolean(L, lua_toboolean(child, idx)); break; }

        case LUA_TNUMBER:
#ifdef SILO_HAS_ISINTEGER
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

            lua_pushlightuserdata(L, (void *)lua_topointer(child, idx));

            lua_rawget(L, seen);

            if (!lua_isnil(L, -1)) { break; }

            lua_pop(L, 1);

            if (depth >= SILO_MAX_TABLE_DEPTH)
            {
                lua_pushstring(L, "<table: max depth exceeded>");

                break;
            }

            absidx = lua_absindex(child, idx);

            lua_newtable(L);

            lua_pushlightuserdata(L, (void *)lua_topointer(child, absidx));

            lua_pushvalue(L, -2);

            lua_rawset(L, seen);

            lua_pushnil(child);

            while (lua_next(child, absidx) != 0)
            {
                silo_pull_value(L, child, -2, depth + 1, seen);

                silo_pull_value(L, child, -1, depth + 1, seen);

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
static void silo_apply_blacklist(lua_State *child, const char *blacklist)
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
// All guards use SILO_HAS_* from the compat headers.
// No LUA_VERSION_NUM checks here.
// =========================================================

// silo_stack.c
int sat_gettop(lua_State *L);
int sat_settop(lua_State *L);
int sat_pushvalue(lua_State *L);
int sat_remove(lua_State *L);
int sat_insert(lua_State *L);
int sat_replace(lua_State *L);
#ifdef SILO_HAS_ROTATE
int sat_rotate(lua_State *L);
#endif
#ifdef SILO_HAS_COPY
int sat_copy(lua_State *L);
#endif
int sat_checkstack(lua_State *L);
int sat_absindex(lua_State *L);
int sat_pop(lua_State *L);

// silo_access.c
int sat_isnumber(lua_State *L);
int sat_isstring(lua_State *L);
int sat_iscfunction(lua_State *L);
int sat_isuserdata(lua_State *L);
int sat_isfunction(lua_State *L);
int sat_istable(lua_State *L);
int sat_isnil(lua_State *L);
int sat_isboolean(lua_State *L);
int sat_isthread(lua_State *L);
int sat_islightuserdata(lua_State *L);
int sat_isnone(lua_State *L);
int sat_isnoneornil(lua_State *L);
#ifdef SILO_HAS_ISINTEGER
int sat_isinteger(lua_State *L);
#endif
#ifdef SILO_HAS_ISYIELDABLE
int sat_isyieldable(lua_State *L);
#endif
int sat_type(lua_State *L);
int sat_typename(lua_State *L);
int sat_typenameof(lua_State *L);
int sat_tonumber(lua_State *L);
int sat_tointeger(lua_State *L);
int sat_toboolean(lua_State *L);
int sat_tostring(lua_State *L);
int sat_tolstring(lua_State *L);
int sat_rawlen(lua_State *L);
int sat_topointer(lua_State *L);
#ifdef SILO_HAS_EQUAL
int sat_equal(lua_State *L);
int sat_lessthan(lua_State *L);
#endif
int sat_rawequal(lua_State *L);
#ifdef SILO_HAS_COMPARE
int sat_compare(lua_State *L);
#endif

// silo_push.c
int sat_pushnil(lua_State *L);
int sat_pushnumber(lua_State *L);
int sat_pushinteger(lua_State *L);
int sat_pushstring(lua_State *L);
int sat_pushboolean(lua_State *L);
int sat_pushthread(lua_State *L);

// silo_table.c
int sat_gettable(lua_State *L);
int sat_getfield(lua_State *L);
int sat_rawget(lua_State *L);
int sat_rawgeti(lua_State *L);
#ifdef SILO_HAS_GETI
int sat_geti(lua_State *L);
#endif
#ifdef SILO_HAS_RAWGETP
int sat_rawgetp(lua_State *L);
#endif
int sat_getglobal(lua_State *L);
int sat_createtable(lua_State *L);
int sat_newtable(lua_State *L);
int sat_getmetatable(lua_State *L);
#ifdef SILO_HAS_FENV
int sat_getfenv(lua_State *L);
#endif
#ifdef SILO_HAS_USERDATAUV
int sat_getiuservalue(lua_State *L);
#endif
int sat_settable(lua_State *L);
int sat_setfield(lua_State *L);
int sat_rawset(lua_State *L);
int sat_rawseti(lua_State *L);
#ifdef SILO_HAS_GETI
int sat_seti(lua_State *L);
#endif
#ifdef SILO_HAS_RAWGETP
int sat_rawsetp(lua_State *L);
#endif
int sat_setglobal(lua_State *L);
int sat_setmetatable(lua_State *L);
#ifdef SILO_HAS_FENV
int sat_setfenv(lua_State *L);
#endif
#ifdef SILO_HAS_USERDATAUV
int sat_setiuservalue(lua_State *L);
#endif
#ifdef SILO_HAS_ARITH
int sat_arith(lua_State *L);
#endif

// silo_call.c
int sat_call(lua_State *L);
int sat_pcall(lua_State *L);
int sat_loadstring(lua_State *L);
int sat_loadfile(lua_State *L);
int sat_dostring(lua_State *L);
int sat_dofile(lua_State *L);
int sat_status(lua_State *L);
int sat_gc(lua_State *L);
int sat_error(lua_State *L);
int sat_next(lua_State *L);
int sat_concat(lua_State *L);
#ifdef SILO_HAS_LEN
int sat_len(lua_State *L);
#endif
#ifdef SILO_HAS_STRINGTONUMBER
int sat_stringtonumber(lua_State *L);
#endif
#ifdef SILO_HAS_TOCLOSE
int sat_toclose(lua_State *L);
#endif
#ifdef SILO_HAS_CLOSESLOT
int sat_closeslot(lua_State *L);
#endif

// silo_debug.c
int sat_getupvalue(lua_State *L);
int sat_setupvalue(lua_State *L);
#ifdef SILO_HAS_UPVALUEID
int sat_upvalueid(lua_State *L);
int sat_upvaluejoin(lua_State *L);
#endif
int sat_ref(lua_State *L);
int sat_unref(lua_State *L);
int sat_newmetatable(lua_State *L);
int sat_getmetafield(lua_State *L);
int sat_callmeta(lua_State *L);
#ifdef SILO_HAS_TRACEBACK
int sat_traceback(lua_State *L);
#endif
#ifdef SILO_HAS_VERSION
int sat_version(lua_State *L);
#endif
#ifdef SILO_HAS_WARNING
int sat_warning(lua_State *L);
#endif

// silo_xfer.c
int sat_push(lua_State *L);
int sat_pull(lua_State *L);
int sat_pullpop(lua_State *L);
int sat_pulltable(lua_State *L);
int sat_xmove(lua_State *L);
int sat_newuserdata(lua_State *L);

// silo_thread.c
int sat_start_thread(lua_State *L);
int sat_join_thread(lua_State *L);
int sat_reset_thread(lua_State *L);
int sat_thread_status(lua_State *L);
int sat_thread_exit_status(lua_State *L);

// silo_io.c
int sat_errors(lua_State *L);
int sat_error_count(lua_State *L);
int sat_clear_errors(lua_State *L);
int sat_iomode(lua_State *L);
int sat_output(lua_State *L);
int sat_clear_output(lua_State *L);

// silo_openlib.c
int sat_openlibs(lua_State *L);
int sat_openlib(lua_State *L);

// silo_repl.c
int sat_repl(lua_State *L);

// silo_core.c
int sat_close(lua_State *L);
int sat_retire(lua_State *L);
int sat_set(lua_State *L);
int sat_get(lua_State *L);
void satellite_show_api(lua_State *L, int arg, int show);

// silo_comms.c
int sat_send(lua_State *L);
int sat_receive(lua_State *L);
int silo_channel_open(lua_State *L);
void silo_channel_init(SiloChannel *c);
void silo_channel_free(SiloChannel *c);
void silo_channel_wake(SiloChannel *c);
void silo_install_satcom(Satellite *f);
int sat__gc(lua_State *L);
int sat__tostring(lua_State *L);
int sat_registryindex(lua_State *L);
#ifdef SILO_HAS_FENV
int sat_globalsindex(lua_State *L);
int sat_environindex(lua_State *L);
#endif
int sat_multret(lua_State *L);

#endif // SILO_H
