//
// Lua factory v0.1a - Created by Xylex Rayne 2026
// Exposes lua C API for creating new lua states as lua objects that can be manipulated or interacted with.
//
// Optionally spawn a OS-thread within the state to execute a script file, or lua script string.
//
// 
// require("factory") creates a global 'factory' table 
// factory.new() spawns a brand new lua_State with all C API functions
// exposed as methods. factory.open[] returns array of all active states
//
// Each state can run one thread at a time via start_thread().
// All lua state functions are locked while a thread is active.
// Error logs and I/O capture are available.
//
// Supports Lua 5.1.1 through 5.5.0 (tested on x86_64 linux)
//

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

// Platform detection and includes

#if defined(_WIN32) || defined(_WIN64)
#define FACTORY_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

// Dynamic symbol lookup for openlib()
#ifdef FACTORY_WINDOWS
static lua_CFunction factory_dlsym(const char *symname)
{
    HMODULE mod = GetModuleHandle(NULL);
    
    FARPROC p = mod ? GetProcAddress(mod, symname) : NULL;
    
    if (!p)
    {
        mod = GetModuleHandle("lua54.dll");
        if (!mod) mod = GetModuleHandle("lua53.dll");
        if (!mod) mod = GetModuleHandle("lua52.dll");
        if (!mod) mod = GetModuleHandle("lua51.dll");
        if (!mod) mod = GetModuleHandle("lua.dll");
        if (mod) p = GetProcAddress(mod, symname);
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

// Threading abstraction layer

#ifdef FACTORY_WINDOWS

typedef HANDLE           factory_thread_t;
typedef CRITICAL_SECTION factory_mutex_t;

#define factory_mutex_init(m)    InitializeCriticalSection(m)
#define factory_mutex_destroy(m) DeleteCriticalSection(m)
#define factory_mutex_lock(m)    EnterCriticalSection(m)
#define factory_mutex_unlock(m)  LeaveCriticalSection(m)

typedef DWORD (WINAPI *factory_thread_func)(LPVOID);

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

typedef pthread_t   factory_thread_t;

typedef pthread_mutex_t factory_mutex_t;

#define factory_mutex_init(m)    pthread_mutex_init(m, NULL)
#define factory_mutex_destroy(m) pthread_mutex_destroy(m)
#define factory_mutex_lock(m)    pthread_mutex_lock(m)
#define factory_mutex_unlock(m)  pthread_mutex_unlock(m)

static int factory_thread_create(factory_thread_t *t, void *(*func)(void *), void *arg) { return pthread_create(t, NULL, func, arg); }

static void factory_thread_join(factory_thread_t t) { pthread_join(t, NULL); }

#define FACTORY_THREAD_RETURN void *
#define FACTORY_THREAD_RETURN_VALUE NULL

#endif

// Version compatibility shims

#if !defined(LUA_VERSION_NUM)
#define LUA_VERSION_NUM 0
#endif

// Lua 5.1 compat
#if LUA_VERSION_NUM == 501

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

static void luaL_setmetatable_compat(lua_State *L, const char *tname)
{
    lua_getfield(L, LUA_REGISTRYINDEX, tname);
    
    lua_setmetatable(L, -2);
}
#define luaL_setmetatable luaL_setmetatable_compat

#define lua_rawlen lua_objlen

#endif // 501

// 5.1 and 5.2 don't have lua_isinteger
#if LUA_VERSION_NUM < 503
#define FACTORY_NO_ISINTEGER
#endif

// 5.1 doesn't have lua_absindex
#if LUA_VERSION_NUM < 502
static int lua_absindex_compat(lua_State *L, int idx)
{
    if (idx > 0 || idx <= LUA_REGISTRYINDEX) { return idx; }
    
    return lua_gettop(L) + idx + 1;
}

#define lua_absindex lua_absindex_compat
#endif

// 5.1 doesn't have lua_compare / lua_arith
#if LUA_VERSION_NUM < 502
#define FACTORY_NO_COMPARE
#define FACTORY_NO_ARITH
#endif

// 5.1/5.2 don't have lua_geti/lua_seti
#if LUA_VERSION_NUM < 503
#define FACTORY_NO_GETI
#define FACTORY_NO_RAWGETP
#endif

// 5.1/5.2/5.3 don't have lua_toclose/lua_closeslot
#if LUA_VERSION_NUM < 504
#define FACTORY_NO_TOCLOSE
#endif

// 5.1/5.2/5.3 don't have lua_setwarnf/lua_warning
#if LUA_VERSION_NUM < 504
#define FACTORY_NO_WARNING
#endif

// 5.1/5.2/5.3 don't have lua_closethread
#if LUA_VERSION_NUM < 504
#define FACTORY_NO_CLOSETHREAD
#endif

// 5.1/5.2/5.3 don't have lua_newuserdatauv / lua_getiuservalue / lua_setiuservalue
#if LUA_VERSION_NUM < 504
#define FACTORY_NO_USERDATAUV
#endif

// 5.1/5.2/5.3 don't have isyieldable
#if LUA_VERSION_NUM < 503
#define FACTORY_NO_ISYIELDABLE
#endif

// 5.1 doesn't have lua_copy / lua_rotate
#if LUA_VERSION_NUM < 502
#define FACTORY_NO_ROTATE
#endif

// 5.1 doesn't have lua_len (the function, not rawlen)
#if LUA_VERSION_NUM < 502
#define FACTORY_NO_LEN
#endif

// 5.1/5.2 don't have lua_stringtonumber
#if LUA_VERSION_NUM < 503
#define FACTORY_NO_STRINGTONUMBER
#endif

// 5.1 has lua_setfenv/lua_getfenv, others don't
#if LUA_VERSION_NUM == 501
#define FACTORY_HAS_FENV
#endif

// 5.1 has lua_equal / lua_lessthan
#if LUA_VERSION_NUM == 501
#define FACTORY_HAS_EQUAL
#endif

// 5.1 has lua_cpcall
#if LUA_VERSION_NUM == 501
#define FACTORY_HAS_CPCALL
#endif

// 5.4+ lua_gc is variadic, 5.1-5.3 takes (L, what, data)
#if LUA_VERSION_NUM >= 504
#define FACTORY_GC_VARIADIC
#endif

// 5.2+ have lua_version
#if LUA_VERSION_NUM >= 502
#define FACTORY_HAS_VERSION
#endif

// 5.2+ have lua_upvalueid / lua_upvaluejoin
#if LUA_VERSION_NUM >= 502
#define FACTORY_HAS_UPVALUEID
#endif

// 5.2+ have luaL_traceback
#if LUA_VERSION_NUM >= 502
#define FACTORY_HAS_TRACEBACK
#endif

// Error log - dynamic array of error strings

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
        
        // Out of memory - Silently drop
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

// I/O capture buffer - dynamic string buffer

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
        
        while (newcap < buf->len + slen + 1) { newcap *= 2; }
        
        char *newdata = (char *)realloc(buf->data, newcap);
        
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

// Factory userdata type

#define FACTORY_METATABLE "Factory"

// I/O modes
#define FACTORY_IO_INHERIT 0
#define FACTORY_IO_NULL    1
#define FACTORY_IO_CAPTURE 2

// Thread state
#define FACTORY_THREAD_IDLE    0
#define FACTORY_THREAD_RUNNING 1
#define FACTORY_THREAD_DEAD    2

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

// Custom print function for child states (installed when io_mode != INHERIT)
static int factory_child_print(lua_State *L)
{
    Factory *f;
    int n = lua_gettop(L);
    int i;

    // Retrieve the Factory* from the registry
    lua_getfield(L, LUA_REGISTRYINDEX, "__factory_ptr");
    
    f = (Factory *)lua_touserdata(L, -1);
    
    lua_pop(L, 1);

    // DISCARD ALL OUTPUT
    if (!f || f->io_mode == FACTORY_IO_NULL) { return 0; }


    if (f->io_mode == FACTORY_IO_CAPTURE)
    {
        factory_mutex_lock(&f->io_mutex);
        
        for (i = 1; i <= n; i++)
        {
            size_t len;
            
            const char *s;
            
            if (i > 1) {  iobuf_append(&f->io_buf, "\t", 1); }
            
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

//
// Kill hook: installed as a lua count hook that fires every N instructions.
// When kill_flag is set, it raises a lua error, which unwinds the child
// state's pcall and causes the thread worker to exit cleanly.
//
static void factory_kill_hook(lua_State *L, lua_Debug *ar)
{
    Factory *f;
    
    (void)ar;
    
    lua_getfield(L, LUA_REGISTRYINDEX, "__factory_ptr");
    
    f = (Factory *)lua_touserdata(L, -1);
    
    lua_pop(L, 1);
    
    if (f && f->kill_flag)
    {
        // Remove hook to avoid re-entry
        lua_sethook(L, NULL, 0, 0); 
        
        luaL_error(L, "factory: thread killed");
    }
}

// Install the kill hook on the child state (fires every 1000 instructions)

static void factory_install_kill_hook(Factory *f)
{
    // Store Factory* so the hook can find it
    lua_pushlightuserdata(f->L, (void *)f);
    
    lua_setfield(f->L, LUA_REGISTRYINDEX, "__factory_ptr");

    lua_sethook(f->L, factory_kill_hook, LUA_MASKCOUNT, 1000);
}

// Install the custom print function and store the Factory pointer in the 
 //    child state's registry so the print function can find it. 
static void factory_install_print(Factory *f)
{
    // Store Factory* as light userdata in child registry
    lua_pushlightuserdata(f->L, (void *)f);
    
    lua_setfield(f->L, LUA_REGISTRYINDEX, "__factory_ptr");

    // Replace print
    lua_pushcfunction(f->L, factory_child_print);
    
    lua_setglobal(f->L, "print");
}

// Get the Factory* from argument at position `arg`, error if closed or busy
static Factory *factory_check(lua_State *L, int arg)
{
    Factory *f = (Factory *)luaL_checkudata(L, arg, FACTORY_METATABLE);
    
    if (f->closed) { luaL_error(L, "attempt to use a closed factory"); }
    
    if (f->thread_state == FACTORY_THREAD_RUNNING) { luaL_error(L, "cannot access factory while thread is running"); }
    
    if (f->thread_state == FACTORY_THREAD_DEAD) { luaL_error(L, "factory thread has crashed; call :reset_thread() or :close()"); }
    
    return f;
}

// Get the Factory* without checking closed/thread status (for safe methods)
static Factory *factory_get(lua_State *L, int arg)
{
    return (Factory *)luaL_checkudata(L, arg, FACTORY_METATABLE);
}

// Get Factory* checking only for closed (not thread state) - for status queries
static Factory *factory_check_alive(lua_State *L, int arg)
{
    Factory *f = (Factory *)luaL_checkudata(L, arg, FACTORY_METATABLE);
    
    if (f->closed) { luaL_error(L, "attempt to use a closed factory"); }
    
    return f;
}

// Thread worker function

static FACTORY_THREAD_RETURN factory_thread_worker(void *arg)
{
    Factory *f = (Factory *)arg;
    
    int status;

    if (f->thread_is_file)
    {
        
#if LUA_VERSION_NUM >= 502

        status = luaL_loadfilex(f->L, f->thread_code, NULL);
        
#else
    
        status = luaL_loadfile(f->L, f->thread_code);
        
#endif
    }
    else
    {
        
        size_t len = strlen(f->thread_code);
        
#if LUA_VERSION_NUM >= 502

        status = luaL_loadbufferx(f->L, f->thread_code, len, f->thread_code, NULL);
        
#else
    
        status = luaL_loadbuffer(f->L, f->thread_code, len, f->thread_code);
        
#endif
    }

    if (status == 0) { status = lua_pcall(f->L, 0, LUA_MULTRET, 0); }

    if (status != 0)
    {
        // Capture error message
        size_t elen;
        
        const char *err = lua_tolstring(f->L, -1, &elen);
        
        if (err)
        {
            factory_mutex_lock(&f->mutex);
            
            errlog_push(&f->errors, err, elen);
            
            factory_mutex_unlock(&f->mutex);
        }
        
        // pop error message
        lua_pop(f->L, 1); 
    }

    // Post-execution GC
    lua_gc(f->L, LUA_GCCOLLECT, 0);

    // Store exit status and transition state
    factory_mutex_lock(&f->mutex);
    
    f->thread_exit_status = status;
    
    f->thread_state = (status != 0) ? FACTORY_THREAD_DEAD : FACTORY_THREAD_IDLE;
    
    factory_mutex_unlock(&f->mutex);

    // Free the code string
    free(f->thread_code);
    
    f->thread_code = NULL;

    return FACTORY_THREAD_RETURN_VALUE;
}

// Stack manipulation

static int f_gettop(lua_State *L) {
    Factory *f = factory_check(L, 1);
    lua_pushinteger(L, lua_gettop(f->L));
    return 1;
}

static int f_settop(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_settop(f->L, idx);
    return 0;
}

static int f_pushvalue(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushvalue(f->L, idx);
    return 0;
}

#if LUA_VERSION_NUM == 501
static int f_remove(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_remove(f->L, idx);
    return 0;
}

static int f_insert(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_insert(f->L, idx);
    return 0;
}

static int f_replace(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_replace(f->L, idx);
    return 0;
}
#else
static int f_rotate(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    int n = (int)luaL_checkinteger(L, 3);
    lua_rotate(f->L, idx, n);
    return 0;
}

static int f_copy(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int fromidx = (int)luaL_checkinteger(L, 2);
    int toidx = (int)luaL_checkinteger(L, 3);
    lua_copy(f->L, fromidx, toidx);
    return 0;
}

static int f_remove(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_remove(f->L, idx);
    return 0;
}

static int f_insert(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_insert(f->L, idx);
    return 0;
}

static int f_replace(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_replace(f->L, idx);
    return 0;
}
#endif

static int f_checkstack(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int sz = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_checkstack(f->L, sz));
    return 1;
}

static int f_absindex(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushinteger(L, lua_absindex(f->L, idx));
    return 1;
}

static int f_pop(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int n = (int)luaL_optinteger(L, 2, 1);
    lua_pop(f->L, n);
    return 0;
}

// Access functions (stack -> C -> host Lua)

static int f_isnumber(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isnumber(f->L, idx));
    return 1;
}

static int f_isstring(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isstring(f->L, idx));
    return 1;
}

static int f_iscfunction(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_iscfunction(f->L, idx));
    return 1;
}

static int f_isuserdata(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isuserdata(f->L, idx));
    return 1;
}

static int f_isfunction(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isfunction(f->L, idx));
    return 1;
}

static int f_istable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_istable(f->L, idx));
    return 1;
}

static int f_isnil(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isnil(f->L, idx));
    return 1;
}

static int f_isboolean(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isboolean(f->L, idx));
    return 1;
}

static int f_isthread(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isthread(f->L, idx));
    return 1;
}

static int f_islightuserdata(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_islightuserdata(f->L, idx));
    return 1;
}

static int f_isnone(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isnone(f->L, idx));
    return 1;
}

static int f_isnoneornil(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isnoneornil(f->L, idx));
    return 1;
}

#ifndef FACTORY_NO_ISINTEGER
static int f_isinteger(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_isinteger(f->L, idx));
    return 1;
}
#endif

#ifndef FACTORY_NO_ISYIELDABLE
static int f_isyieldable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    lua_pushboolean(L, lua_isyieldable(f->L));
    return 1;
}
#endif

static int f_type(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushinteger(L, lua_type(f->L, idx));
    return 1;
}

static int f_typename(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int tp = (int)luaL_checkinteger(L, 2);
    lua_pushstring(L, lua_typename(f->L, tp));
    return 1;
}

static int f_typenameof(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushstring(L, lua_typename(f->L, lua_type(f->L, idx)));
    return 1;
}

static int f_tonumber(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
#if LUA_VERSION_NUM >= 502
    int isnum;
    lua_Number n = lua_tonumberx(f->L, idx, &isnum);
    if (isnum) {
        lua_pushnumber(L, n);
    } else {
        lua_pushnil(L);
    }
#else
    lua_pushnumber(L, lua_tonumber(f->L, idx));
#endif
    return 1;
}

static int f_tointeger(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
#if LUA_VERSION_NUM >= 502
    int isnum;
    lua_Integer n = lua_tointegerx(f->L, idx, &isnum);
    if (isnum) {
        lua_pushinteger(L, n);
    } else {
        lua_pushnil(L);
    }
#else
    lua_pushinteger(L, lua_tointeger(f->L, idx));
#endif
    return 1;
}

static int f_toboolean(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_toboolean(f->L, idx));
    return 1;
}

static int f_tostring(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    size_t len;
    const char *s = lua_tolstring(f->L, idx, &len);
    if (s) {
        lua_pushlstring(L, s, len);
    } else {
        lua_pushnil(L);
    }
    return 1;
}

static int f_tolstring(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    size_t len;
    const char *s = lua_tolstring(f->L, idx, &len);
    if (s) {
        lua_pushlstring(L, s, len);
        lua_pushinteger(L, (lua_Integer)len);
        return 2;
    }
    lua_pushnil(L);
    return 1;
}

static int f_rawlen(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushinteger(L, (lua_Integer)lua_rawlen(f->L, idx));
    return 1;
}

static int f_topointer(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    const void *p = lua_topointer(f->L, idx);
    if (p) {
        char buf[32];
        sprintf(buf, "%p", p);
        lua_pushstring(L, buf);
    } else {
        lua_pushnil(L);
    }
    return 1;
}

#ifdef FACTORY_HAS_EQUAL
static int f_equal(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx1 = (int)luaL_checkinteger(L, 2);
    int idx2 = (int)luaL_checkinteger(L, 3);
    lua_pushboolean(L, lua_equal(f->L, idx1, idx2));
    return 1;
}

static int f_lessthan(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx1 = (int)luaL_checkinteger(L, 2);
    int idx2 = (int)luaL_checkinteger(L, 3);
    lua_pushboolean(L, lua_lessthan(f->L, idx1, idx2));
    return 1;
}
#endif

static int f_rawequal(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx1 = (int)luaL_checkinteger(L, 2);
    int idx2 = (int)luaL_checkinteger(L, 3);
    lua_pushboolean(L, lua_rawequal(f->L, idx1, idx2));
    return 1;
}

#ifndef FACTORY_NO_COMPARE
static int f_compare(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx1 = (int)luaL_checkinteger(L, 2);
    int idx2 = (int)luaL_checkinteger(L, 3);
    int op = (int)luaL_checkinteger(L, 4);
    lua_pushboolean(L, lua_compare(f->L, idx1, idx2, op));
    return 1;
}
#endif

// Push functions (C -> child stack)

static int f_pushnil(lua_State *L) {
    Factory *f = factory_check(L, 1);
    lua_pushnil(f->L);
    return 0;
}

static int f_pushnumber(lua_State *L) {
    Factory *f = factory_check(L, 1);
    lua_Number n = luaL_checknumber(L, 2);
    lua_pushnumber(f->L, n);
    return 0;
}

static int f_pushinteger(lua_State *L) {
    Factory *f = factory_check(L, 1);
    lua_Integer n = luaL_checkinteger(L, 2);
    lua_pushinteger(f->L, n);
    return 0;
}

static int f_pushstring(lua_State *L) {
    Factory *f = factory_check(L, 1);
    size_t len;
    const char *s = luaL_checklstring(L, 2, &len);
    lua_pushlstring(f->L, s, len);
    return 0;
}

static int f_pushboolean(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int b = lua_toboolean(L, 2);
    lua_pushboolean(f->L, b);
    return 0;
}

static int f_pushthread(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int ismain = lua_pushthread(f->L);
    lua_pushboolean(L, ismain);
    return 1;
}

// Table get functions (child Lua -> child stack)

static int f_gettable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
#if LUA_VERSION_NUM >= 503
    int tp = lua_gettable(f->L, idx);
    lua_pushinteger(L, tp);
    return 1;
#else
    lua_gettable(f->L, idx);
    return 0;
#endif
}

static int f_getfield(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    const char *k = luaL_checkstring(L, 3);
#if LUA_VERSION_NUM >= 503
    int tp = lua_getfield(f->L, idx, k);
    lua_pushinteger(L, tp);
    return 1;
#else
    lua_getfield(f->L, idx, k);
    return 0;
#endif
}

static int f_rawget(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
#if LUA_VERSION_NUM >= 503
    int tp = lua_rawget(f->L, idx);
    lua_pushinteger(L, tp);
    return 1;
#else
    lua_rawget(f->L, idx);
    return 0;
#endif
}

static int f_rawgeti(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_Integer n = luaL_checkinteger(L, 3);
#if LUA_VERSION_NUM >= 503
    int tp = lua_rawgeti(f->L, idx, n);
    lua_pushinteger(L, tp);
    return 1;
#else
    lua_rawgeti(f->L, idx, (int)n);
    return 0;
#endif
}

#ifndef FACTORY_NO_GETI
static int f_geti(lua_State *L)
{
    Factory *f = factory_check(L, 1);
    
    int idx = (int)luaL_checkinteger(L, 2);
    
    lua_Integer n = luaL_checkinteger(L, 3);
    
    int tp = lua_geti(f->L, idx, n);
    
    lua_pushinteger(L, tp);
    
    return 1;
}
#endif

#ifndef FACTORY_NO_RAWGETP
static int f_rawgetp(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_Integer p = luaL_checkinteger(L, 3);
    int tp = lua_rawgetp(f->L, idx, (const void *)(size_t)p);
    lua_pushinteger(L, tp);
    return 1;
}
#endif

static int f_getglobal(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *name = luaL_checkstring(L, 2);
#if LUA_VERSION_NUM >= 503
    int tp = lua_getglobal(f->L, name);
    lua_pushinteger(L, tp);
    return 1;
#else
    lua_getglobal(f->L, name);
    return 0;
#endif
}

static int f_createtable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int narr = (int)luaL_optinteger(L, 2, 0);
    int nrec = (int)luaL_optinteger(L, 3, 0);
    lua_createtable(f->L, narr, nrec);
    return 0;
}

static int f_newtable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    lua_newtable(f->L);
    return 0;
}

static int f_getmetatable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_getmetatable(f->L, idx));
    return 1;
}

#ifdef FACTORY_HAS_FENV
static int f_getfenv(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_getfenv(f->L, idx);
    return 0;
}
#endif

#ifndef FACTORY_NO_USERDATAUV
static int f_getiuservalue(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    int n = (int)luaL_checkinteger(L, 3);
    int tp = lua_getiuservalue(f->L, idx, n);
    lua_pushinteger(L, tp);
    return 1;
}
#endif

// Table set functions (child stack -> child Lua)

static int f_settable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_settable(f->L, idx);
    return 0;
}

static int f_setfield(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    const char *k = luaL_checkstring(L, 3);
    lua_setfield(f->L, idx, k);
    return 0;
}

static int f_rawset(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_rawset(f->L, idx);
    return 0;
}

static int f_rawseti(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_Integer n = luaL_checkinteger(L, 3);
#if LUA_VERSION_NUM >= 503
    lua_rawseti(f->L, idx, n);
#else
    lua_rawseti(f->L, idx, (int)n);
#endif
    return 0;
}

#ifndef FACTORY_NO_GETI
static int f_seti(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_Integer n = luaL_checkinteger(L, 3);
    lua_seti(f->L, idx, n);
    return 0;
}
#endif

#ifndef FACTORY_NO_RAWGETP
static int f_rawsetp(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_Integer p = luaL_checkinteger(L, 3);
    lua_rawsetp(f->L, idx, (const void *)(size_t)p);
    return 0;
}
#endif

static int f_setglobal(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *name = luaL_checkstring(L, 2);
    lua_setglobal(f->L, name);
    return 0;
}

static int f_setmetatable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_setmetatable(f->L, idx);
    return 0;
}

#ifdef FACTORY_HAS_FENV
static int f_setfenv(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_setfenv(f->L, idx));
    return 1;
}
#endif

#ifndef FACTORY_NO_USERDATAUV
static int f_setiuservalue(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    int n = (int)luaL_checkinteger(L, 3);
    int ok = lua_setiuservalue(f->L, idx, n);
    lua_pushboolean(L, ok);
    return 1;
}
#endif

// Arithmetic and comparison (5.2+)

#ifndef FACTORY_NO_ARITH
static int f_arith(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int op = (int)luaL_checkinteger(L, 2);
    lua_arith(f->L, op);
    return 0;
}
#endif

// Load and call functions

static int f_call(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int nargs = (int)luaL_checkinteger(L, 2);
    int nresults = (int)luaL_checkinteger(L, 3);
    lua_call(f->L, nargs, nresults);
    return 0;
}

static int f_pcall(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int nargs = (int)luaL_checkinteger(L, 2);
    int nresults = (int)luaL_checkinteger(L, 3);
    int errfunc = (int)luaL_optinteger(L, 4, 0);
    int status = lua_pcall(f->L, nargs, nresults, errfunc);
    lua_pushinteger(L, status);
    return 1;
}

static int f_loadstring(lua_State *L) {
    Factory *f = factory_check(L, 1);
    size_t len;
    const char *s = luaL_checklstring(L, 2, &len);
    const char *chunkname = luaL_optstring(L, 3, s);
    int status;
#if LUA_VERSION_NUM >= 502
    status = luaL_loadbufferx(f->L, s, len, chunkname, NULL);
#else
    status = luaL_loadbuffer(f->L, s, len, chunkname);
#endif
    lua_pushinteger(L, status);
    if (status != 0) {
        size_t elen;
        const char *err = lua_tolstring(f->L, -1, &elen);
        if (err)
            lua_pushlstring(L, err, elen);
        else
            lua_pushnil(L);
        return 2;
    }
    return 1;
}

static int f_loadfile(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *filename = luaL_optstring(L, 2, NULL);
    int status;
#if LUA_VERSION_NUM >= 502
    {
        const char *mode = luaL_optstring(L, 3, NULL);
        status = luaL_loadfilex(f->L, filename, mode);
    }
#else
    status = luaL_loadfile(f->L, filename);
#endif
    lua_pushinteger(L, status);
    if (status != 0) {
        size_t elen;
        const char *err = lua_tolstring(f->L, -1, &elen);
        if (err)
            lua_pushlstring(L, err, elen);
        else
            lua_pushnil(L);
        return 2;
    }
    return 1;
}

static int f_dostring(lua_State *L) {
    Factory *f = factory_check(L, 1);
    size_t len;
    const char *s = luaL_checklstring(L, 2, &len);
    const char *chunkname = luaL_optstring(L, 3, s);
    int status;
#if LUA_VERSION_NUM >= 502
    status = luaL_loadbufferx(f->L, s, len, chunkname, NULL);
#else
    status = luaL_loadbuffer(f->L, s, len, chunkname);
#endif
    if (status == 0)
        status = lua_pcall(f->L, 0, LUA_MULTRET, 0);
    lua_pushinteger(L, status);
    if (status != 0) {
        size_t elen;
        const char *err = lua_tolstring(f->L, -1, &elen);
        if (err)
            lua_pushlstring(L, err, elen);
        else
            lua_pushnil(L);
        return 2;
    }
    return 1;
}

static int f_dofile(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *filename = luaL_optstring(L, 2, NULL);
    int status;
#if LUA_VERSION_NUM >= 502
    status = luaL_loadfilex(f->L, filename, NULL);
#else
    status = luaL_loadfile(f->L, filename);
#endif
    if (status == 0)
        status = lua_pcall(f->L, 0, LUA_MULTRET, 0);
    lua_pushinteger(L, status);
    if (status != 0) {
        size_t elen;
        const char *err = lua_tolstring(f->L, -1, &elen);
        if (err)
            lua_pushlstring(L, err, elen);
        else
            lua_pushnil(L);
        return 2;
    }
    return 1;
}

// Coroutine functions

static int f_status(lua_State *L) {
    Factory *f = factory_check(L, 1);
    lua_pushinteger(L, lua_status(f->L));
    return 1;
}

// Garbage collection

static int f_gc(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int what = (int)luaL_checkinteger(L, 2);
    int data = (int)luaL_optinteger(L, 3, 0);
#ifdef FACTORY_GC_VARIADIC
    int data2 = (int)luaL_optinteger(L, 4, 0);
    int data3 = (int)luaL_optinteger(L, 5, 0);
    int res = lua_gc(f->L, what, data, data2, data3);
#else
    int res = lua_gc(f->L, what, data);
#endif
    lua_pushinteger(L, res);
    return 1;
}

// Miscellaneous

static int f_error(lua_State *L) {
    (void)factory_check(L, 1);
    luaL_error(L, "factory:error() cannot be called directly; "
               "use factory:pcall() to handle errors in the child state");
    return 0;
}

static int f_next(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, lua_next(f->L, idx));
    return 1;
}

static int f_concat(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int n = (int)luaL_checkinteger(L, 2);
    lua_concat(f->L, n);
    return 0;
}

#ifndef FACTORY_NO_LEN
static int f_len(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_len(f->L, idx);
    return 0;
}
#endif

#ifndef FACTORY_NO_STRINGTONUMBER
static int f_stringtonumber(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *s = luaL_checkstring(L, 2);
    size_t res = lua_stringtonumber(f->L, s);
    lua_pushinteger(L, (lua_Integer)res);
    return 1;
}
#endif

#ifndef FACTORY_NO_TOCLOSE
static int f_toclose(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_toclose(f->L, idx);
    return 0;
}

static int f_closeslot(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    lua_closeslot(f->L, idx);
    return 0;
}
#endif

// Debug API

static int f_getupvalue(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int funcindex = (int)luaL_checkinteger(L, 2);
    int n = (int)luaL_checkinteger(L, 3);
    const char *name = lua_getupvalue(f->L, funcindex, n);
    if (name) {
        lua_pushstring(L, name);
    } else {
        lua_pushnil(L);
    }
    return 1;
}

static int f_setupvalue(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int funcindex = (int)luaL_checkinteger(L, 2);
    int n = (int)luaL_checkinteger(L, 3);
    const char *name = lua_setupvalue(f->L, funcindex, n);
    if (name) {
        lua_pushstring(L, name);
    } else {
        lua_pushnil(L);
    }
    return 1;
}

#ifdef FACTORY_HAS_UPVALUEID
static int f_upvalueid(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int fidx = (int)luaL_checkinteger(L, 2);
    int n = (int)luaL_checkinteger(L, 3);
    void *id = lua_upvalueid(f->L, fidx, n);
    if (id) {
        char buf[32];
        sprintf(buf, "%p", id);
        lua_pushstring(L, buf);
    } else {
        lua_pushnil(L);
    }
    return 1;
}

static int f_upvaluejoin(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int fidx1 = (int)luaL_checkinteger(L, 2);
    int n1 = (int)luaL_checkinteger(L, 3);
    int fidx2 = (int)luaL_checkinteger(L, 4);
    int n2 = (int)luaL_checkinteger(L, 5);
    lua_upvaluejoin(f->L, fidx1, n1, fidx2, n2);
    return 0;
}
#endif

// Auxiliary library functions exposed on factory objects

static int f_openlibs(lua_State *L) {
    Factory *f = factory_check(L, 1);
    luaL_openlibs(f->L);
    
    // If io_mode is not inherit, install our custom print
    if (f->io_mode != FACTORY_IO_INHERIT) { factory_install_print(f); }
    
    return 0;
}


// openlib(name [, blacklist]) - dynamic library loader
//
// - Check built-in standard lib table
// - Fall back to dlsym("luaopen_NAME") for any C lib in the process
// - Optionally nil out space-delimited field names from blacklist


// Built-in standard library table
typedef struct {
    const char *name;      // lookup name
    const char *global;    // global table name (NULL for base)
    lua_CFunction opener;  // luaopen_* function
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
#if LUA_VERSION_NUM >= 502
    {"coroutine", LUA_COLIBNAME,    luaopen_coroutine},
#endif
#if LUA_VERSION_NUM >= 503
    {"utf8",      LUA_UTF8LIBNAME,  luaopen_utf8},
#endif
    {NULL, NULL, NULL}
};

// 5.1 compat: luaL_requiref doesn't exist
#if LUA_VERSION_NUM == 501
static void factory_requiref(lua_State *L, const char *modname,
                              lua_CFunction openf, int glb) {
    openf(L);
    if (glb) {
        lua_pushvalue(L, -1);
        lua_setglobal(L, modname);
    }
}
#else
#define factory_requiref luaL_requiref
#endif

// Apply a space-delimited blacklist:
// nil out named fields from the table on top of the child stack. 
static void factory_apply_blacklist(lua_State *child, const char *blacklist)
{
    char *buf, *tok, *saveptr;
    
    size_t len;
    
    if (!blacklist || !*blacklist) { return; }

    // Make a mutable copy
    len = strlen(blacklist);
    buf = (char *)malloc(len + 1);
    if (!buf) return;
    memcpy(buf, blacklist, len + 1);

    // Tokenize on spaces
    tok = buf;
    
    while (*tok)
    {
        char *field;
        
        // Skip spaces
        while (*tok == ' ') tok++;
        if (!*tok) break;
        field = tok;
        
        // Find end of token
        while (*tok && *tok != ' ') tok++;
        if (*tok) { *tok = '\0'; tok++; }

        // nil out: table is at top of child stack
        lua_pushnil(child);
        lua_setfield(child, -2, field);
    }

    free(buf);
}

//
// openlib(name [, blacklist])
//
// name: library name. Can be:
//   - A standard lib: "base", "table", "string", "math", "io", "os",
//     "debug", "package", "coroutine" (5.2+), "utf8" (5.3+)
//   - Any C library with a luaopen_* symbol in the process
//     Dots are converted to underscores: "socket.core" -> luaopen_socket_core
//
// blacklist: optional space-delimited string of field names to nil out
//   e.g. "execute exit rename"
//
// Returns true on success. Errors on failure.
//
static int f_openlib(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *name = luaL_checkstring(L, 2);
    const char *blacklist = luaL_optstring(L, 3, NULL);
    const factory_stdlib_entry *entry;
    lua_CFunction opener = NULL;
    const char *global_name = NULL;
    int found_stdlib = 0;

    // Check standard library table
    for (entry = factory_stdlibs; entry->name != NULL; entry++) {
        if (strcmp(name, entry->name) == 0) {
            opener = entry->opener;
            global_name = entry->global;
            found_stdlib = 1;
            break;
        }
    }

    // Dynamic lookup via dlsym
    if (!opener) {
        char symname[256];
        size_t i, namelen = strlen(name);

        if (namelen + 9 > sizeof(symname)) // "luaopen_" + name + '\0'
            return luaL_error(L, "library name too long: '%s'", name);

        memcpy(symname, "luaopen_", 8);
        for (i = 0; i < namelen; i++)
            symname[8 + i] = (name[i] == '.') ? '_' : name[i];
        symname[8 + namelen] = '\0';

        opener = factory_dlsym(symname);
        if (!opener)
            return luaL_error(L, "cannot find C library '%s' (symbol '%s' not found)", name, symname);

        // For dynamic libs, use the name as the global (last component after dots)
        global_name = name;
    }

    // Load the library into the child state
    factory_requiref(f->L, global_name, opener, 1);

    // Apply blacklist if provided
    if (blacklist && *blacklist) {
        // The library table should be on top of the child stack after requiref
        if (lua_istable(f->L, -1)) {
            factory_apply_blacklist(f->L, blacklist);
        }
    }

    // Pop the library table from the child stack
    lua_pop(f->L, 1);

    // If we loaded base and io_mode is not inherit, reinstall print
    if (found_stdlib && strcmp(name, "base") == 0 && f->io_mode != FACTORY_IO_INHERIT)
        factory_install_print(f);

    lua_pushboolean(L, 1);
    return 1;
}

static int f_ref(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int t = (int)luaL_checkinteger(L, 2);
    int r = luaL_ref(f->L, t);
    lua_pushinteger(L, r);
    return 1;
}

static int f_unref(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int t = (int)luaL_checkinteger(L, 2);
    int r = (int)luaL_checkinteger(L, 3);
    luaL_unref(f->L, t, r);
    return 0;
}

static int f_newmetatable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *tname = luaL_checkstring(L, 2);
    int created = luaL_newmetatable(f->L, tname);
    lua_pushboolean(L, created);
    return 1;
}

static int f_getmetafield(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int obj = (int)luaL_checkinteger(L, 2);
    const char *e = luaL_checkstring(L, 3);
    int found = luaL_getmetafield(f->L, obj, e);
    lua_pushboolean(L, found);
    return 1;
}

static int f_callmeta(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int obj = (int)luaL_checkinteger(L, 2);
    const char *e = luaL_checkstring(L, 3);
    int ok = luaL_callmeta(f->L, obj, e);
    lua_pushboolean(L, ok);
    return 1;
}

#ifdef FACTORY_HAS_TRACEBACK
static int f_traceback(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *msg = luaL_optstring(L, 2, NULL);
    int level = (int)luaL_optinteger(L, 3, 1);
    size_t len;
    const char *s;
    luaL_traceback(f->L, f->L, msg, level);
    s = lua_tolstring(f->L, -1, &len);
    if (s)
        lua_pushlstring(L, s, len);
    else
        lua_pushnil(L);
    lua_pop(f->L, 1);
    return 1;
}
#endif

#ifdef FACTORY_HAS_VERSION
static int f_version(lua_State *L) {
    Factory *f = factory_check(L, 1);
    lua_pushnumber(L, lua_version(f->L));
    return 1;
}
#endif

#ifndef FACTORY_NO_WARNING
static int f_warning(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *msg = luaL_checkstring(L, 2);
    int tocont = lua_toboolean(L, 3);
    lua_warning(f->L, msg, tocont);
    return 0;
}
#endif

// Cross-state data movement helpers

static int f_push(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int nargs = lua_gettop(L);
    int i;
    for (i = 2; i <= nargs; i++) {
        int tp = lua_type(L, i);
        switch (tp) {
            case LUA_TNIL:
                lua_pushnil(f->L);
                break;
            case LUA_TBOOLEAN:
                lua_pushboolean(f->L, lua_toboolean(L, i));
                break;
            case LUA_TNUMBER:
#ifndef FACTORY_NO_ISINTEGER
                if (lua_isinteger(L, i))
                    lua_pushinteger(f->L, lua_tointeger(L, i));
                else
#endif
                    lua_pushnumber(f->L, lua_tonumber(L, i));
                break;
            case LUA_TSTRING: {
                size_t len;
                const char *s = lua_tolstring(L, i, &len);
                lua_pushlstring(f->L, s, len);
                break;
            }
            default:
                luaL_error(L, "factory:push() cannot transfer %s values",
                           lua_typename(L, tp));
                break;
        }
    }
    return 0;
}

static int f_pull(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    int tp = lua_type(f->L, idx);
    switch (tp) {
        case LUA_TNIL:
        case LUA_TNONE:
            lua_pushnil(L);
            break;
        case LUA_TBOOLEAN:
            lua_pushboolean(L, lua_toboolean(f->L, idx));
            break;
        case LUA_TNUMBER:
#ifndef FACTORY_NO_ISINTEGER
            if (lua_isinteger(f->L, idx))
                lua_pushinteger(L, lua_tointeger(f->L, idx));
            else
#endif
                lua_pushnumber(L, lua_tonumber(f->L, idx));
            break;
        case LUA_TSTRING: {
            size_t len;
            const char *s = lua_tolstring(f->L, idx, &len);
            lua_pushlstring(L, s, len);
            break;
        }
        default:
            lua_pushfstring(L, "<%s: %p>",
                           lua_typename(f->L, tp),
                           lua_topointer(f->L, idx));
            break;
    }
    return 1;
}

static int f_pullpop(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_optinteger(L, 2, -1);
    int absidx;
    int tp;

    // Empty stack guard
    if (lua_gettop(f->L) == 0) {
        lua_pushnil(L);
        return 1;
    }

    absidx = lua_absindex(f->L, idx);
    tp = lua_type(f->L, absidx);
    switch (tp) {
        case LUA_TNIL:
        case LUA_TNONE:
            lua_pushnil(L);
            break;
        case LUA_TBOOLEAN:
            lua_pushboolean(L, lua_toboolean(f->L, absidx));
            break;
        case LUA_TNUMBER:
#ifndef FACTORY_NO_ISINTEGER
            if (lua_isinteger(f->L, absidx))
                lua_pushinteger(L, lua_tointeger(f->L, absidx));
            else
#endif
                lua_pushnumber(L, lua_tonumber(f->L, absidx));
            break;
        case LUA_TSTRING: {
            size_t len;
            const char *s = lua_tolstring(f->L, absidx, &len);
            lua_pushlstring(L, s, len);
            break;
        }
        default:
            lua_pushfstring(L, "<%s: %p>",
                           lua_typename(f->L, tp),
                           lua_topointer(f->L, absidx));
            break;
    }
    if (tp != LUA_TNONE)
        lua_remove(f->L, absidx);
    return 1;
}

//
// Recursive helper: transfer a single value from child stack index `idx`
// onto the host stack. Tables are deep-copied. depth limits recursion.
//
#define FACTORY_MAX_TABLE_DEPTH 50

static void factory_pull_value(lua_State *L, lua_State *child, int idx, int depth) {
    int tp = lua_type(child, idx);
    switch (tp) {
        case LUA_TNIL:
        case LUA_TNONE:
            lua_pushnil(L);
            break;
        case LUA_TBOOLEAN:
            lua_pushboolean(L, lua_toboolean(child, idx));
            break;
        case LUA_TNUMBER:
#ifndef FACTORY_NO_ISINTEGER
            if (lua_isinteger(child, idx))
                lua_pushinteger(L, lua_tointeger(child, idx));
            else
#endif
                lua_pushnumber(L, lua_tonumber(child, idx));
            break;
        case LUA_TSTRING: {
            size_t len;
            const char *s = lua_tolstring(child, idx, &len);
            lua_pushlstring(L, s, len);
            break;
        }
        case LUA_TTABLE: {
            int absidx;
            if (depth >= FACTORY_MAX_TABLE_DEPTH) {
                lua_pushstring(L, "<table: max depth exceeded>");
                break;
            }
            absidx = lua_absindex(child, idx);
            lua_newtable(L);
            lua_pushnil(child); // first key
            while (lua_next(child, absidx) != 0) {
                // key at -2, value at -1 on child stack
                factory_pull_value(L, child, -2, depth + 1); // push key
                factory_pull_value(L, child, -1, depth + 1); // push value
                lua_rawset(L, -3); // host_table[key] = value
                lua_pop(child, 1); // pop value, keep key for next iteration
            }
            break;
        }
        default:
            // Functions, userdata, threads: return descriptive string
            lua_pushfstring(L, "<%s: %p>",
                           lua_typename(child, tp),
                           lua_topointer(child, idx));
            break;
    }
}

//
// pulltable(index) - deep-copy a table from child stack to host.
// Recursively handles nested tables. Non-transferable values
// (functions, userdata, threads) become descriptive strings.
// Does NOT pop from child stack.
//
static int f_pulltable(lua_State *L) {
    Factory *f = factory_check(L, 1);
    int idx = (int)luaL_checkinteger(L, 2);
    if (!lua_istable(f->L, idx))
        return luaL_error(L, "factory:pulltable() expected table at index %d, got %s",
                         idx, lua_typename(f->L, lua_type(f->L, idx)));
    factory_pull_value(L, f->L, idx, 0);
    return 1;
}

static int f_xmove(lua_State *L) {
    Factory *f1 = factory_check(L, 1);
    Factory *f2 = (Factory *)luaL_checkudata(L, 2, FACTORY_METATABLE);
    int n;
    if (f2->closed)
        luaL_error(L, "attempt to xmove to a closed factory");
    if (f2->thread_state == FACTORY_THREAD_RUNNING)
        luaL_error(L, "cannot xmove to a factory with a running thread");
    if (f2->thread_state == FACTORY_THREAD_DEAD)
        luaL_error(L, "cannot xmove to a factory with a dead thread");
    n = (int)luaL_checkinteger(L, 3);
    lua_xmove(f1->L, f2->L, n);
    return 0;
}

static int f_newuserdata(lua_State *L) {
    Factory *f = factory_check(L, 1);
    size_t sz = (size_t)luaL_checkinteger(L, 2);
#ifndef FACTORY_NO_USERDATAUV
    int nuvalue = (int)luaL_optinteger(L, 3, 1);
    lua_newuserdatauv(f->L, sz, nuvalue);
#else
    (void)lua_newuserdata(f->L, sz);
#endif
    return 0;
}

// Threading API

//
// start_thread(code [, "file"])
//   Start a thread that runs code as dostring (default) or dofile.
//   Returns true on success.
//
static int f_start_thread(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);
    const char *code;
    const char *mode;
    int is_file;
    int rc;

    if (f->thread_state == FACTORY_THREAD_RUNNING)
        return luaL_error(L, "factory thread is already running");
    if (f->thread_state == FACTORY_THREAD_DEAD)
        return luaL_error(L, "factory thread has crashed; call :reset_thread() first");

    code = luaL_checkstring(L, 2);
    mode = luaL_optstring(L, 3, "string");
    is_file = (strcmp(mode, "file") == 0);

    // If there was a previous thread, make sure it's joined
    if (f->thread_created)
        factory_thread_join(f->thread);

    // Prepare thread parameters
    if (f->thread_code) {
        free(f->thread_code);
        f->thread_code = NULL;
    }
    f->thread_code = (char *)malloc(strlen(code) + 1);
    if (!f->thread_code)
        return luaL_error(L, "out of memory");
    strcpy(f->thread_code, code);
    f->thread_is_file = is_file;
    f->thread_exit_status = 0;
    f->kill_flag = 0;

    // Install the kill hook (also stores Factory* in child registry)
    factory_install_kill_hook(f);

    // Install custom print if io_mode is not inherit
    if (f->io_mode != FACTORY_IO_INHERIT)
        factory_install_print(f);

    // Set running state
    factory_mutex_lock(&f->mutex);
    f->thread_state = FACTORY_THREAD_RUNNING;
    factory_mutex_unlock(&f->mutex);

    // Create the thread
#ifdef FACTORY_WINDOWS
    rc = factory_thread_create(&f->thread, (DWORD (WINAPI *)(LPVOID))factory_thread_worker, (void *)f);
#else
    rc = factory_thread_create(&f->thread, factory_thread_worker, (void *)f);
#endif
    if (rc != 0) {
        factory_mutex_lock(&f->mutex);
        f->thread_state = FACTORY_THREAD_IDLE;
        factory_mutex_unlock(&f->mutex);
        free(f->thread_code);
        f->thread_code = NULL;
        return luaL_error(L, "failed to create thread");
    }

    f->thread_created = 1;
    lua_pushboolean(L, 1);
    return 1;
}

//
// join_thread()
//   Block until the thread finishes. Returns exit_status.
//   Can be called even if no thread is running (returns 0 immediately).
//
static int f_join_thread(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);

    if (f->thread_created && f->thread_state == FACTORY_THREAD_RUNNING) {
        // Block until thread finishes
        factory_thread_join(f->thread);
        f->thread_created = 0;
    } else if (f->thread_created && f->thread_state != FACTORY_THREAD_RUNNING) {
        // Thread already finished, just join to clean up
        factory_thread_join(f->thread);
        f->thread_created = 0;
    }

    lua_pushinteger(L, f->thread_exit_status);
    return 1;
}

//
// reset_thread()
//   Reset a dead thread state back to idle. Performs GC and cleans up.
//   Only callable when thread_state == DEAD.
//
static int f_reset_thread(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);

    if (f->thread_state == FACTORY_THREAD_RUNNING)
        return luaL_error(L, "cannot reset while thread is running");

    if (f->thread_state == FACTORY_THREAD_DEAD) {
        // Join the dead thread to clean up OS resources
        if (f->thread_created) {
            factory_thread_join(f->thread);
            f->thread_created = 0;
        }

        // Run GC on the child state
        lua_gc(f->L, LUA_GCCOLLECT, 0);
    }

    // Transition to idle
    factory_mutex_lock(&f->mutex);
    f->thread_state = FACTORY_THREAD_IDLE;
    factory_mutex_unlock(&f->mutex);

    return 0;
}

//
// thread_status()
//   Returns the thread state as a string: "idle", "running", "dead"
//   Safe to call in any state (except closed).
//
static int f_thread_status(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);
    int state;

    factory_mutex_lock(&f->mutex);
    state = f->thread_state;
    factory_mutex_unlock(&f->mutex);

    switch (state) {
        case FACTORY_THREAD_IDLE:    lua_pushstring(L, "idle"); break;
        case FACTORY_THREAD_RUNNING: lua_pushstring(L, "running"); break;
        case FACTORY_THREAD_DEAD:    lua_pushstring(L, "dead"); break;
        default:                     lua_pushstring(L, "unknown"); break;
    }
    return 1;
}

//
// thread_exit_status()
//   Returns the Lua status code from the last thread execution.
//   0 = success, non-zero = error.
//
static int f_thread_exit_status(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);
    lua_pushinteger(L, f->thread_exit_status);
    return 1;
}

// Error log API

//
// errors()
//   Returns a table (array) of all error messages from thread executions.
//   Safe to call in any state (except closed).
//
static int f_errors(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);
    int i;

    factory_mutex_lock(&f->mutex);
    lua_createtable(L, f->errors.count, 0);
    for (i = 0; i < f->errors.count; i++) {
        lua_pushstring(L, f->errors.entries[i]);
        lua_rawseti(L, -2, i + 1);
    }
    factory_mutex_unlock(&f->mutex);

    return 1;
}

//
// error_count()
//   Returns the number of logged errors.
//
static int f_error_count(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);
    int count;
    factory_mutex_lock(&f->mutex);
    count = f->errors.count;
    factory_mutex_unlock(&f->mutex);
    lua_pushinteger(L, count);
    return 1;
}

//
// clear_errors()
//   Clear the error log.
//
static int f_clear_errors(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);
    factory_mutex_lock(&f->mutex);
    errlog_clear(&f->errors);
    factory_mutex_unlock(&f->mutex);
    return 0;
}

// I/O control API

//
// iomode([mode])
//   Get or set the I/O mode: "inherit" (default), "null", "capture"
//   When setting, reinstalls the print function if libs are already open.
//   Cannot be changed while a thread is running.
//
static int f_iomode(lua_State *L) {
    Factory *f = factory_check(L, 1);

    if (lua_gettop(L) >= 2) {
        const char *mode = luaL_checkstring(L, 2);
        if (strcmp(mode, "inherit") == 0) {
            f->io_mode = FACTORY_IO_INHERIT;
        } else if (strcmp(mode, "null") == 0) {
            f->io_mode = FACTORY_IO_NULL;
        } else if (strcmp(mode, "capture") == 0) {
            f->io_mode = FACTORY_IO_CAPTURE;
        } else {
            return luaL_error(L, "invalid io mode '%s' (use 'inherit', 'null', or 'capture')", mode);
        }

        // Reinstall print function
        if (f->io_mode != FACTORY_IO_INHERIT)
            factory_install_print(f);

        return 0;
    }

    // Getter
    switch (f->io_mode) {
        case FACTORY_IO_INHERIT: lua_pushstring(L, "inherit"); break;
        case FACTORY_IO_NULL:    lua_pushstring(L, "null"); break;
        case FACTORY_IO_CAPTURE: lua_pushstring(L, "capture"); break;
        default:                 lua_pushstring(L, "unknown"); break;
    }
    return 1;
}

//
// output()
//   Returns captured output as a string (only meaningful in "capture" mode).
//   Safe to call while thread is running (mutex protected).
//
static int f_output(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);

    factory_mutex_lock(&f->io_mutex);
    if (f->io_buf.data && f->io_buf.len > 0)
        lua_pushlstring(L, f->io_buf.data, f->io_buf.len);
    else
        lua_pushstring(L, "");
    factory_mutex_unlock(&f->io_mutex);

    return 1;
}

//
// clear_output()
//   Clear the captured output buffer.
//
static int f_clear_output(lua_State *L) {
    Factory *f = factory_check_alive(L, 1);

    factory_mutex_lock(&f->io_mutex);
    iobuf_clear(&f->io_buf);
    factory_mutex_unlock(&f->io_mutex);

    return 0;
}

// REPL - interactive Read-Eval-Print Loop inside a child state

// Read a line from stdin. Returns a malloc'd string, or NULL on EOF.
static char *factory_repl_readline(const char *prompt) {
    char buf[4096];
    fputs(prompt, stdout);
    fflush(stdout);
    if (!fgets(buf, sizeof(buf), stdin))
        return NULL;
    {
        size_t len = strlen(buf);
        char *line;
        // Strip trailing newline
        while (len > 0 && (buf[len-1] == '\n' || buf[len-1] == '\r'))
            buf[--len] = '\0';
        line = (char *)malloc(len + 1);
        if (!line) return NULL;
        memcpy(line, buf, len + 1);
        return line;
    }
}

// Append a line to an existing buffer with a newline separator
static char *factory_repl_append(char *buf, const char *line) {
    size_t blen = strlen(buf);
    size_t llen = strlen(line);
    char *newbuf = (char *)realloc(buf, blen + 1 + llen + 1);
    if (!newbuf) { free(buf); return NULL; }
    newbuf[blen] = '\n';
    memcpy(newbuf + blen + 1, line, llen + 1);
    return newbuf;
}

// Check if a load error indicates an incomplete chunk (needs more input)
static int factory_repl_incomplete(lua_State *child) {
    size_t len;
    const char *msg;
    if (!lua_isstring(child, -1)) return 0;
    msg = lua_tolstring(child, -1, &len);
    // Lua signals incomplete input with "<eof>" at the end of the error
    if (len >= 5 && strcmp(msg + len - 5, "<eof>") == 0) return 1;
    // Some versions use "'<eof>'"
    if (len >= 7 && strcmp(msg + len - 7, "'<eof>'") == 0) return 1;
    return 0;
}

//
// repl([prompt])
//   Drop into an interactive REPL executing inside the child state.
//   Type "exit" or Ctrl+D to return to the host.
//   Lines starting with "=" are treated as "return <expr>" for quick inspection.
//
static int f_repl(lua_State *L) {
    Factory *f = factory_check(L, 1);
    const char *prompt_base = luaL_optstring(L, 2, "factory:repl");
    char prompt1[128], prompt2[128];
    lua_State *child = f->L;

    snprintf(prompt1, sizeof(prompt1), "%s> ", prompt_base);
    snprintf(prompt2, sizeof(prompt2), "%s>> ", prompt_base);

    fputs("Entering factory REPL (type 'exit' or Ctrl+D to return)\n", stdout);
    fflush(stdout);

    for (;;) {
        char *line = factory_repl_readline(prompt1);
        char *chunk;
        int status;

        // EOF - exit REPL
        if (!line) {
            fputs("\n", stdout);
            break;
        }

        // "exit" command
        if (strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0) {
            free(line);
            break;
        }

        // Empty line - skip
        if (line[0] == '\0') {
            free(line);
            continue;
        }

        // "= expr" shorthand: convert to "return expr"
        if (line[0] == '=') {
            size_t elen = strlen(line + 1);
            chunk = (char *)malloc(7 + elen + 1); // "return " + expr + '\0'
            if (chunk) {
                memcpy(chunk, "return ", 7);
                memcpy(chunk + 7, line + 1, elen + 1);
            }
            free(line);
            if (!chunk) continue;
        } else {
            chunk = line;
        }

        // Try to load the chunk
#if LUA_VERSION_NUM >= 502
        status = luaL_loadbufferx(child, chunk, strlen(chunk), "=repl", NULL);
#else
        status = luaL_loadbuffer(child, chunk, strlen(chunk), "=repl");
#endif

        // Handle multiline: if incomplete, keep reading
        while (status != 0 && factory_repl_incomplete(child)) {
            char *more;
            lua_pop(child, 1); // pop error message
            more = factory_repl_readline(prompt2);
            if (!more) {
                // EOF during multiline - abort this chunk
                fputs("\n", stdout);
                status = -1;
                break;
            }
            chunk = factory_repl_append(chunk, more);
            free(more);
            if (!chunk) { status = -1; break; }
#if LUA_VERSION_NUM >= 502
            status = luaL_loadbufferx(child, chunk, strlen(chunk), "=repl", NULL);
#else
            status = luaL_loadbuffer(child, chunk, strlen(chunk), "=repl");
#endif
        }

        if (status == 0) {
            // Execute the loaded chunk
            int base = lua_gettop(child) - 1; // position before the function
            status = lua_pcall(child, 0, LUA_MULTRET, 0);
            if (status == 0) {
                // Print any return values
                int nresults = lua_gettop(child) - base;
                if (nresults > 0) {
                    int i;
                    // Use tostring on each result for display
                    for (i = base + 1; i <= lua_gettop(child); i++) {
                        size_t slen;
                        const char *s;
                        if (i > base + 1) fputs("\t", stdout);
                        // Try tostring metamethod
                        lua_getglobal(child, "tostring");
                        lua_pushvalue(child, i);
                        if (lua_pcall(child, 1, 1, 0) == 0) {
                            s = lua_tolstring(child, -1, &slen);
                            if (s) fwrite(s, 1, slen, stdout);
                        }
                        lua_pop(child, 1);
                    }
                    fputs("\n", stdout);
                    fflush(stdout);
                    // Pop the results
                    lua_settop(child, base);
                }
            } else {
                // Runtime error
                size_t elen;
                const char *err = lua_tolstring(child, -1, &elen);
                if (err) {
                    fputs(err, stderr);
                    fputs("\n", stderr);
                    fflush(stderr);
                }
                lua_pop(child, 1);
            }
        } else if (status > 0) {
            // Syntax error (not incomplete)
            size_t elen;
            const char *err = lua_tolstring(child, -1, &elen);
            if (err) {
                fputs(err, stderr);
                fputs("\n", stderr);
                fflush(stderr);
            }
            lua_pop(child, 1);
        }
        // status == -1 means we aborted (EOF during multiline)

        free(chunk);
    }

    fputs("Exiting factory REPL\n", stdout);
    fflush(stdout);
    return 0;
}

// Factory object lifecycle: close, __gc, __tostring

static int f_close(lua_State *L) {
    Factory *f = factory_get(L, 1);
    if (!f->closed && f->L) {
        // Kill thread if running - set kill flag, hook will abort execution
        if (f->thread_state == FACTORY_THREAD_RUNNING && f->thread_created) {
            f->kill_flag = 1;
            factory_thread_join(f->thread);
            f->thread_created = 0;
        } else if (f->thread_created) {
            // Thread finished or dead, join to clean up
            factory_thread_join(f->thread);
            f->thread_created = 0;
        }

        f->thread_state = FACTORY_THREAD_IDLE;

        // Free thread code if still allocated
        if (f->thread_code) {
            free(f->thread_code);
            f->thread_code = NULL;
        }

        // Close the child state
        lua_close(f->L);
        f->L = NULL;
        f->closed = 1;

        // Free error log and I/O buffer
        errlog_free(&f->errors);
        iobuf_free(&f->io_buf);

        // Destroy mutexes
        factory_mutex_destroy(&f->mutex);
        factory_mutex_destroy(&f->io_mutex);

        // Remove from factory.open
        if (f->ref > 0) {
            lua_getglobal(L, "factory");
            if (lua_istable(L, -1)) {
                lua_getfield(L, -1, "open");
                if (lua_istable(L, -1)) {
                    lua_pushnil(L);
#if LUA_VERSION_NUM >= 503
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

static int f__gc(lua_State *L) {
    return f_close(L);
}

static int f__tostring(lua_State *L) {
    Factory *f = factory_get(L, 1);
    if (f->closed) {
        lua_pushstring(L, "Factory (closed)");
    } else {
        const char *tstate;
        switch (f->thread_state) {
            case FACTORY_THREAD_RUNNING: tstate = " thread:running"; break;
            case FACTORY_THREAD_DEAD:    tstate = " thread:dead"; break;
            default:                     tstate = ""; break;
        }
        lua_pushfstring(L, "Factory (%p) [stack: %d%s]",
                       (void *)f->L, lua_gettop(f->L), tstate);
    }
    return 1;
}

// Constant accessors

static int f_registryindex(lua_State *L) {
    (void)factory_check(L, 1);
    lua_pushinteger(L, LUA_REGISTRYINDEX);
    return 1;
}

#if LUA_VERSION_NUM == 501
static int f_globalsindex(lua_State *L) {
    (void)factory_check(L, 1);
    lua_pushinteger(L, LUA_GLOBALSINDEX);
    return 1;
}

static int f_environindex(lua_State *L) {
    (void)factory_check(L, 1);
    lua_pushinteger(L, LUA_ENVIRONINDEX);
    return 1;
}
#endif

static int f_multret(lua_State *L) {
    (void)factory_check(L, 1);
    lua_pushinteger(L, LUA_MULTRET);
    return 1;
}

// Method registration table

static const luaL_Reg factory_methods[] = {
    // stack manipulation
    {"gettop",        f_gettop},
    {"settop",        f_settop},
    {"pushvalue",     f_pushvalue},
    {"remove",        f_remove},
    {"insert",        f_insert},
    {"replace",       f_replace},
#if LUA_VERSION_NUM >= 502
    {"rotate",        f_rotate},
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
#ifndef FACTORY_NO_ISINTEGER
    {"isinteger",     f_isinteger},
#endif
#ifndef FACTORY_NO_ISYIELDABLE
    {"isyieldable",   f_isyieldable},
#endif

    // access (stack -> host)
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
#ifndef FACTORY_NO_COMPARE
    {"compare",       f_compare},
#endif

    // push (host -> child stack)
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
#ifndef FACTORY_NO_GETI
    {"geti",          f_geti},
#endif
#ifndef FACTORY_NO_RAWGETP
    {"rawgetp",       f_rawgetp},
#endif
    {"getglobal",     f_getglobal},
    {"createtable",   f_createtable},
    {"newtable",      f_newtable},
    {"getmetatable",  f_getmetatable},
#ifdef FACTORY_HAS_FENV
    {"getfenv",       f_getfenv},
#endif
#ifndef FACTORY_NO_USERDATAUV
    {"getiuservalue", f_getiuservalue},
#endif

    // table set
    {"settable",      f_settable},
    {"setfield",      f_setfield},
    {"rawset",        f_rawset},
    {"rawseti",       f_rawseti},
#ifndef FACTORY_NO_GETI
    {"seti",          f_seti},
#endif
#ifndef FACTORY_NO_RAWGETP
    {"rawsetp",       f_rawsetp},
#endif
    {"setglobal",     f_setglobal},
    {"setmetatable",  f_setmetatable},
#ifdef FACTORY_HAS_FENV
    {"setfenv",       f_setfenv},
#endif
#ifndef FACTORY_NO_USERDATAUV
    {"setiuservalue", f_setiuservalue},
#endif

    // arithmetic
#ifndef FACTORY_NO_ARITH
    {"arith",         f_arith},
#endif

    // load/call
    {"call",          f_call},
    {"pcall",         f_pcall},
    {"loadstring",    f_loadstring},
    {"loadfile",      f_loadfile},
    {"dostring",      f_dostring},
    {"dofile",        f_dofile},

    // coroutine
    {"status",        f_status},

    // gc
    {"gc",            f_gc},

    // misc
    {"error",         f_error},
    {"next",          f_next},
    {"concat",        f_concat},
#ifndef FACTORY_NO_LEN
    {"len",           f_len},
#endif
#ifndef FACTORY_NO_STRINGTONUMBER
    {"stringtonumber", f_stringtonumber},
#endif
#ifndef FACTORY_NO_TOCLOSE
    {"toclose",       f_toclose},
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
#ifndef FACTORY_NO_WARNING
    {"warning",       f_warning},
#endif

    // cross-state helpers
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
#if LUA_VERSION_NUM == 501
    {"globalsindex",  f_globalsindex},
    {"environindex",  f_environindex},
#endif
    {"multret",       f_multret},

    {NULL, NULL}
};

// factory.new() - create a new Factory (child lua_State)

static int factory_new(lua_State *L) {
    Factory *f;
    lua_State *child;
    int ref;

    child = luaL_newstate();
    if (!child)
        return luaL_error(L, "failed to create new lua_State");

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
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "open");
        if (lua_istable(L, -1)) {
            ref = (int)lua_rawlen(L, -1) + 1;
            f->ref = ref;
            lua_pushvalue(L, -3);
#if LUA_VERSION_NUM >= 503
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

// factory.list() - return a count of open (non-closed) factories

static int factory_list(lua_State *L) {
    int count = 0;
    lua_getglobal(L, "factory");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "open");
        if (lua_istable(L, -1)) {
            int len = (int)lua_rawlen(L, -1);
            int i;
            for (i = 1; i <= len; i++) {
#if LUA_VERSION_NUM >= 503
                lua_geti(L, -1, i);
#else
                lua_rawgeti(L, -1, i);
#endif
                if (!lua_isnil(L, -1))
                    count++;
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    lua_pushinteger(L, count);
    return 1;
}

// factory.closeall() - close all open factories

static int factory_closeall(lua_State *L) {
    int closed = 0;
    lua_getglobal(L, "factory");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "open");
        if (lua_istable(L, -1)) {
            int len = (int)lua_rawlen(L, -1);
            int i;
            for (i = 1; i <= len; i++) {
#if LUA_VERSION_NUM >= 503
                lua_geti(L, -1, i);
#else
                lua_rawgeti(L, -1, i);
#endif
                if (!lua_isnil(L, -1)) {
                    Factory *fobj = factory_get(L, -1);
                    if (!fobj->closed && fobj->L) {
                        // Kill thread if running
                        if (fobj->thread_state == FACTORY_THREAD_RUNNING && fobj->thread_created) {
                            fobj->kill_flag = 1;
                            factory_thread_join(fobj->thread);
                            fobj->thread_created = 0;
                        } else if (fobj->thread_created) {
                            factory_thread_join(fobj->thread);
                            fobj->thread_created = 0;
                        }
                        fobj->thread_state = FACTORY_THREAD_IDLE;
                        if (fobj->thread_code) {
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
#if LUA_VERSION_NUM >= 503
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

// Constants

static void factory_push_constants(lua_State *L) {
    lua_newtable(L);

    // Type constants
    lua_pushinteger(L, LUA_TNONE);       lua_setfield(L, -2, "TNONE");
    lua_pushinteger(L, LUA_TNIL);        lua_setfield(L, -2, "TNIL");
    lua_pushinteger(L, LUA_TBOOLEAN);    lua_setfield(L, -2, "TBOOLEAN");
    lua_pushinteger(L, LUA_TLIGHTUSERDATA); lua_setfield(L, -2, "TLIGHTUSERDATA");
    lua_pushinteger(L, LUA_TNUMBER);     lua_setfield(L, -2, "TNUMBER");
    lua_pushinteger(L, LUA_TSTRING);     lua_setfield(L, -2, "TSTRING");
    lua_pushinteger(L, LUA_TTABLE);      lua_setfield(L, -2, "TTABLE");
    lua_pushinteger(L, LUA_TFUNCTION);   lua_setfield(L, -2, "TFUNCTION");
    lua_pushinteger(L, LUA_TUSERDATA);   lua_setfield(L, -2, "TUSERDATA");
    lua_pushinteger(L, LUA_TTHREAD);     lua_setfield(L, -2, "TTHREAD");

    // Status constants
    lua_pushinteger(L, 0);               lua_setfield(L, -2, "OK");
    lua_pushinteger(L, LUA_YIELD);       lua_setfield(L, -2, "YIELD");
    lua_pushinteger(L, LUA_ERRRUN);      lua_setfield(L, -2, "ERRRUN");
    lua_pushinteger(L, LUA_ERRSYNTAX);   lua_setfield(L, -2, "ERRSYNTAX");
    lua_pushinteger(L, LUA_ERRMEM);      lua_setfield(L, -2, "ERRMEM");
    lua_pushinteger(L, LUA_ERRERR);      lua_setfield(L, -2, "ERRERR");

    // GC constants
    lua_pushinteger(L, LUA_GCSTOP);      lua_setfield(L, -2, "GCSTOP");
    lua_pushinteger(L, LUA_GCRESTART);   lua_setfield(L, -2, "GCRESTART");
    lua_pushinteger(L, LUA_GCCOLLECT);   lua_setfield(L, -2, "GCCOLLECT");
    lua_pushinteger(L, LUA_GCCOUNT);     lua_setfield(L, -2, "GCCOUNT");
    lua_pushinteger(L, LUA_GCCOUNTB);    lua_setfield(L, -2, "GCCOUNTB");
    lua_pushinteger(L, LUA_GCSTEP);      lua_setfield(L, -2, "GCSTEP");

    // Pseudo-indices
    lua_pushinteger(L, LUA_REGISTRYINDEX); lua_setfield(L, -2, "REGISTRYINDEX");
#if LUA_VERSION_NUM == 501
    lua_pushinteger(L, LUA_GLOBALSINDEX);  lua_setfield(L, -2, "GLOBALSINDEX");
    lua_pushinteger(L, LUA_ENVIRONINDEX);  lua_setfield(L, -2, "ENVIRONINDEX");
#endif
    lua_pushinteger(L, LUA_MULTRET);       lua_setfield(L, -2, "MULTRET");

    // Ref constants
    lua_pushinteger(L, LUA_NOREF);       lua_setfield(L, -2, "NOREF");
    lua_pushinteger(L, LUA_REFNIL);      lua_setfield(L, -2, "REFNIL");

#ifndef FACTORY_NO_ARITH
    lua_pushinteger(L, LUA_OPADD);       lua_setfield(L, -2, "OPADD");
    lua_pushinteger(L, LUA_OPSUB);       lua_setfield(L, -2, "OPSUB");
    lua_pushinteger(L, LUA_OPMUL);       lua_setfield(L, -2, "OPMUL");
    lua_pushinteger(L, LUA_OPMOD);       lua_setfield(L, -2, "OPMOD");
    lua_pushinteger(L, LUA_OPPOW);       lua_setfield(L, -2, "OPPOW");
    lua_pushinteger(L, LUA_OPDIV);       lua_setfield(L, -2, "OPDIV");
    lua_pushinteger(L, LUA_OPUNM);       lua_setfield(L, -2, "OPUNM");
#endif

#ifndef FACTORY_NO_COMPARE
    lua_pushinteger(L, LUA_OPEQ);        lua_setfield(L, -2, "OPEQ");
    lua_pushinteger(L, LUA_OPLT);        lua_setfield(L, -2, "OPLT");
    lua_pushinteger(L, LUA_OPLE);        lua_setfield(L, -2, "OPLE");
#endif

#if LUA_VERSION_NUM >= 504
    lua_pushinteger(L, LUA_RIDX_MAINTHREAD); lua_setfield(L, -2, "RIDX_MAINTHREAD");
    lua_pushinteger(L, LUA_RIDX_GLOBALS);    lua_setfield(L, -2, "RIDX_GLOBALS");
#endif

    lua_pushinteger(L, LUA_VERSION_NUM); lua_setfield(L, -2, "VERSION_NUM");
    lua_pushstring(L, LUA_VERSION);      lua_setfield(L, -2, "VERSION");
    lua_pushstring(L, LUA_RELEASE);      lua_setfield(L, -2, "RELEASE");
}

// Module library table

static const luaL_Reg factory_lib[] = {
    {"new",      factory_new},
    {"list",     factory_list},
    {"closeall", factory_closeall},
    {NULL, NULL}
};

// luaopen_factory - module entry point

#if defined(_WIN32) || defined(_WIN64)
#define FACTORY_EXPORT __declspec(dllexport)
#else
#define FACTORY_EXPORT
#endif

FACTORY_EXPORT int luaopen_factory(lua_State *L) {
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

#if LUA_VERSION_NUM == 501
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
