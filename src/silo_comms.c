////////////////////////////////////////////////
//                                            //
//      LUNARSILO - silo_comms.c              //
//                                            //
//   Description:                             //
//   Messages between Lua states that run     //
//   on different threads                     //
//                                            //
////////////////////////////////////////////////

#include "lunarsilo.h"

#include <stddef.h>

// A message is written into plain memory by the sender, and read from there by the receiver. No Lua value, pointer or
// state is ever touched by both threads. Only the queue itself is shared, and only while its lock is held.

// Longest single wait. A waiting satellite notices that it has to stop after at most this long.
#define COMMS_SLICE_MS 50

#define COMMS_MAX_DEPTH 100

#define COMMS_MAX_VALUES 200

#define BUFFER_METATABLE  "lunarsilo.buffer"
#define CHANNEL_METATABLE "lunarsilo.channel"

struct SiloMessage
{
    SiloMessage *next;
    char data[];
};

// =================================================================
// Locks and waiting
// =================================================================

#ifdef SILO_WINDOWS

static void comms_lock(SiloChannel *c)   { AcquireSRWLockExclusive(&c->lock); }
static void comms_unlock(SiloChannel *c) { ReleaseSRWLockExclusive(&c->lock); }
static void comms_notify(SiloChannel *c) { WakeAllConditionVariable(&c->cond); }

static void comms_wait(SiloChannel *c, int ms) { SleepConditionVariableSRW(&c->cond, &c->lock, (DWORD)ms, 0); }

static double comms_now(void) { return (double)GetTickCount64() / 1000.0; }

#else

#include <time.h>

static void comms_lock(SiloChannel *c)   { pthread_mutex_lock(&c->lock); }
static void comms_unlock(SiloChannel *c) { pthread_mutex_unlock(&c->lock); }
static void comms_notify(SiloChannel *c) { pthread_cond_broadcast(&c->cond); }

static void comms_wait(SiloChannel *c, int ms)
{
    struct timespec ts;

    clock_gettime(CLOCK_REALTIME, &ts);

    ts.tv_nsec += (long)ms * 1000000L;

    if (ts.tv_nsec >= 1000000000L)
    {
        ts.tv_sec += ts.tv_nsec / 1000000000L;

        ts.tv_nsec %= 1000000000L;
    }

    pthread_cond_timedwait(&c->cond, &c->lock, &ts);
}

static double comms_now(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

#endif

void silo_channel_init(SiloChannel *c)
{
#ifdef SILO_WINDOWS
    InitializeSRWLock(&c->lock);

    InitializeConditionVariable(&c->cond);
#else
    pthread_mutex_init(&c->lock, NULL);

    pthread_cond_init(&c->cond, NULL);
#endif

    c->head = NULL;

    c->tail = NULL;

    c->count = 0;
}

// Nobody may be using the channel any more
void silo_channel_free(SiloChannel *c)
{
    while (c->head)
    {
        SiloMessage *next = c->head->next;

        free(c->head);

        c->head = next;
    }

    c->tail = NULL;

    c->count = 0;

#ifndef SILO_WINDOWS
    pthread_mutex_destroy(&c->lock);

    pthread_cond_destroy(&c->cond);
#endif
}

// Makes everyone waiting on the channel check again whether they should stop
void silo_channel_wake(SiloChannel *c)
{
    comms_lock(c);

    comms_notify(c);

    comms_unlock(c);
}

// =================================================================
// Writing a message
// =================================================================

// Memory owned by a userdata, so that it is freed if a Lua error interrupts us
typedef struct
{
    char *data;
    size_t len;
    size_t cap;
} Buffer;

static int buffer_gc(lua_State *L)
{
    Buffer *b = (Buffer *)lua_touserdata(L, 1);

    free(b->data);

    b->data = NULL;

    return 0;
}

static Buffer *buffer_new(lua_State *L)
{
    Buffer *b = (Buffer *)lua_newuserdata(L, sizeof(Buffer));

    b->data = NULL;

    b->len = 0;

    b->cap = 0;

    if (luaL_newmetatable(L, BUFFER_METATABLE))
    {
        lua_pushcfunction(L, buffer_gc);

        lua_setfield(L, -2, "__gc");
    }

    lua_setmetatable(L, -2);

    return b;
}

static void put(lua_State *L, Buffer *b, const void *data, size_t len)
{
    if (len > b->cap - b->len)
    {
        size_t cap = b->cap ? b->cap : 128;

        char *p;

        if (len > ((size_t)-1) / 4 - b->len) { luaL_error(L, "message is too large"); }

        while (cap < b->len + len) { cap *= 2; }

        p = (char *)realloc(b->data, cap);

        if (!p) { luaL_error(L, "out of memory"); }

        b->data = p;

        b->cap = cap;
    }

    if (len > 0) { memcpy(b->data + b->len, data, len); }

    b->len += len;
}

static void put_tag(lua_State *L, Buffer *b, char tag) { put(L, b, &tag, 1); }

// Tags: n nil, t true, f false, i integer, d number, s string, T table ... E end, r table that was sent before

// seen: index of a table that maps tables already written to their number
static void put_value(lua_State *L, Buffer *b, int idx, int seen, int *tables, int depth)
{
    luaL_checkstack(L, 6, "message is nested too deeply");

    switch (lua_type(L, idx))
    {
        case LUA_TNIL: { put_tag(L, b, 'n'); break; }

        case LUA_TBOOLEAN: { put_tag(L, b, lua_toboolean(L, idx) ? 't' : 'f'); break; }

        case LUA_TNUMBER:
        {
#ifdef SILO_HAS_ISINTEGER
            if (lua_isinteger(L, idx))
            {
                lua_Integer i = lua_tointeger(L, idx);

                put_tag(L, b, 'i');

                put(L, b, &i, sizeof(i));

                break;
            }
#endif
            {
                lua_Number n = lua_tonumber(L, idx);

                put_tag(L, b, 'd');

                put(L, b, &n, sizeof(n));
            }

            break;
        }

        case LUA_TSTRING:
        {
            size_t len;

            const char *s = lua_tolstring(L, idx, &len);

            put_tag(L, b, 's');

            put(L, b, &len, sizeof(len));

            put(L, b, s, len);

            break;
        }

        case LUA_TTABLE:
        {
            int id;

            lua_pushvalue(L, idx);

            lua_rawget(L, seen);

            id = (int)lua_tointeger(L, -1);

            lua_pop(L, 1);

            if (id)
            {
                put_tag(L, b, 'r');

                put(L, b, &id, sizeof(id));

                break;
            }

            if (depth >= COMMS_MAX_DEPTH) { luaL_error(L, "message is nested too deeply"); }

            lua_pushvalue(L, idx);

            lua_pushinteger(L, ++*tables);

            lua_rawset(L, seen);

            put_tag(L, b, 'T');

            lua_pushnil(L);

            while (lua_next(L, idx))
            {
                int value = lua_gettop(L);

                put_value(L, b, value - 1, seen, tables, depth + 1);

                put_value(L, b, value, seen, tables, depth + 1);

                lua_pop(L, 1);
            }

            put_tag(L, b, 'E');

            break;
        }

        default: { luaL_error(L, "cannot send %s values", luaL_typename(L, idx)); break; }
    }
}

// Sends the arguments from `first` on as one message
static void comms_send(lua_State *L, SiloChannel *c, int first)
{
    int last = lua_gettop(L);

    int count = last - first + 1;

    int tables = 0;

    int seen;

    int i;

    Buffer *b;

    SiloMessage *m;

    // receive() returns nil when there is no message
    if (count < 1 || lua_isnil(L, first)) { luaL_error(L, "the first value of a message cannot be nil"); }

    if (count > COMMS_MAX_VALUES) { luaL_error(L, "too many values in one message (max %d)", COMMS_MAX_VALUES); }

    luaL_checkstack(L, 8, "too many values");

    b = buffer_new(L);

    lua_newtable(L);

    seen = lua_gettop(L);

    // Room for the list pointer in front of the data
    m = NULL;

    put(L, b, &m, offsetof(SiloMessage, data));

    put(L, b, &count, sizeof(count));

    for (i = first; i <= last; i++) { put_value(L, b, i, seen, &tables, 0); }

    // From here on the message belongs to the channel
    m = (SiloMessage *)(void *)b->data;

    b->data = NULL;

    m->next = NULL;

    comms_lock(c);

    if (c->tail) { c->tail->next = m; }

    else { c->head = m; }

    c->tail = m;

    c->count++;

    comms_notify(c);

    comms_unlock(c);
}

// =================================================================
// Reading a message
// =================================================================

static void take(const char **p, void *out, size_t len)
{
    memcpy(out, *p, len);

    *p += len;
}

// refs: index of a table with every table read so far, by number
static void take_value(lua_State *L, const char **p, int refs, int *tables)
{
    char tag = *(*p)++;

    luaL_checkstack(L, 6, "message is nested too deeply");

    switch (tag)
    {
        case 't': { lua_pushboolean(L, 1); break; }

        case 'f': { lua_pushboolean(L, 0); break; }

        case 'i':
        {
            lua_Integer i;

            take(p, &i, sizeof(i));

            lua_pushinteger(L, i);

            break;
        }

        case 'd':
        {
            lua_Number n;

            take(p, &n, sizeof(n));

            lua_pushnumber(L, n);

            break;
        }

        case 's':
        {
            size_t len;

            take(p, &len, sizeof(len));

            lua_pushlstring(L, *p, len);

            *p += len;

            break;
        }

        case 'r':
        {
            int id;

            take(p, &id, sizeof(id));

            lua_rawgeti(L, refs, id);

            break;
        }

        case 'T':
        {
            lua_newtable(L);

            lua_pushvalue(L, -1);

            lua_rawseti(L, refs, ++*tables);

            while (**p != 'E')
            {
                take_value(L, p, refs, tables);

                take_value(L, p, refs, tables);

                lua_rawset(L, -3);
            }

            (*p)++;

            break;
        }

        default: { lua_pushnil(L); break; }
    }
}

// Why a receiver stops waiting
#define WAIT_GO_ON  0
#define WAIT_STOP   1
#define WAIT_KILLED 2

typedef int (*WaitCheck)(Satellite *f);

// Waits for a message and returns its values, or nil if there is none. `arg` is the timeout argument in seconds:
// without it, wait as long as it takes
static int comms_receive(lua_State *L, SiloChannel *c, int arg, WaitCheck check, Satellite *f)
{
    int forever = lua_isnoneornil(L, arg);

    double timeout = forever ? 0 : luaL_checknumber(L, arg);

    double deadline = comms_now() + timeout;

    int why = WAIT_GO_ON;

    // Created first: once the message is taken out of the queue, nothing may go wrong before it has an owner
    Buffer *b = buffer_new(L);

    SiloMessage *m;

    const char *p;

    int count;

    int tables = 0;

    int refs;

    int i;

    comms_lock(c);

    while (!c->head)
    {
        int ms = COMMS_SLICE_MS;

        if (check && (why = check(f)) != WAIT_GO_ON) { break; }

        if (!forever)
        {
            double left = (deadline - comms_now()) * 1000.0;

            if (left <= 0) { break; }

            if (left < ms) { ms = (int)left + 1; }
        }

        comms_wait(c, ms);
    }

    m = c->head;

    if (m)
    {
        c->head = m->next;

        if (!c->head) { c->tail = NULL; }

        c->count--;

        b->data = (char *)m;
    }

    comms_unlock(c);

    if (!m)
    {
        if (why == WAIT_KILLED) { return luaL_error(L, "satellite: thread killed"); }

        lua_pushnil(L);

        return 1;
    }

    p = m->data;

    take(&p, &count, sizeof(count));

    luaL_checkstack(L, count + 8, "too many values");

    lua_newtable(L);

    refs = lua_gettop(L);

    for (i = 0; i < count; i++) { take_value(L, &p, refs, &tables); }

    free(b->data);

    b->data = NULL;

    return count;
}

// =================================================================
// The satellite a state belongs to
// =================================================================

static const char self_key = 0;

// NULL in the main state
static Satellite *comms_self(lua_State *L)
{
    Satellite *f;

    lua_pushlightuserdata(L, (void *)&self_key);

    lua_rawget(L, LUA_REGISTRYINDEX);

    f = (Satellite *)lua_touserdata(L, -1);

    lua_pop(L, 1);

    return f;
}

// For the main state, waiting for a satellite: nothing more will come once its thread has ended
static int check_sender(Satellite *f)
{
    int running;

    silo_mutex_lock(&f->mutex);

    running = (silo_load(&f->thread_state) == SILO_THREAD_RUNNING);

    silo_mutex_unlock(&f->mutex);

    return running ? WAIT_GO_ON : WAIT_STOP;
}

// For a satellite, waiting for anyone: detonate() must be able to end the wait. Code that runs in the calling thread
// (dostring) cannot wait at all, because the thread that would answer is busy running it
static int check_self(Satellite *f)
{
    if (!f) { return WAIT_GO_ON; }

    if (silo_load(&f->kill_flag)) { return WAIT_KILLED; }

    return check_sender(f);
}

// =================================================================
// Main state: sat:send(...), sat:receive([seconds])
// =================================================================

int sat_send(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    comms_send(L, &f->inbox, 2);

    lua_settop(L, 1);

    return 1;
}

int sat_receive(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    return comms_receive(L, &f->outbox, 2, check_sender, f);
}

// =================================================================
// Named channels, shared by every state in the process
// =================================================================

typedef struct NamedChannel NamedChannel;

struct NamedChannel
{
    NamedChannel *next;
    SiloChannel channel;
    char name[];
};

// Channels stay until the process ends: a message must not disappear because its sender no longer holds the channel
static NamedChannel *channels = NULL;

#ifdef SILO_WINDOWS
static SRWLOCK channels_lock = SRWLOCK_INIT;
#define CHANNELS_LOCK()   AcquireSRWLockExclusive(&channels_lock)
#define CHANNELS_UNLOCK() ReleaseSRWLockExclusive(&channels_lock)
#else
static pthread_mutex_t channels_lock = PTHREAD_MUTEX_INITIALIZER;
#define CHANNELS_LOCK()   pthread_mutex_lock(&channels_lock)
#define CHANNELS_UNLOCK() pthread_mutex_unlock(&channels_lock)
#endif

static NamedChannel *channel_find(const char *name)
{
    NamedChannel *n;

    CHANNELS_LOCK();

    for (n = channels; n && strcmp(n->name, name) != 0; n = n->next) { }

    if (!n)
    {
        n = (NamedChannel *)malloc(sizeof(NamedChannel) + strlen(name) + 1);

        if (n)
        {
            silo_channel_init(&n->channel);

            strcpy(n->name, name);

            n->next = channels;

            channels = n;
        }
    }

    CHANNELS_UNLOCK();

    return n;
}

static NamedChannel *channel_check(lua_State *L) { return *(NamedChannel **)luaL_checkudata(L, 1, CHANNEL_METATABLE); }

static int channel_send(lua_State *L)
{
    comms_send(L, &channel_check(L)->channel, 2);

    lua_settop(L, 1);

    return 1;
}

static int channel_receive(lua_State *L)
{
    NamedChannel *n = channel_check(L);

    return comms_receive(L, &n->channel, 2, check_self, comms_self(L));
}

static int channel_count(lua_State *L)
{
    NamedChannel *n = channel_check(L);

    int count;

    comms_lock(&n->channel);

    count = n->channel.count;

    comms_unlock(&n->channel);

    lua_pushinteger(L, count);

    return 1;
}

static int channel_tostring(lua_State *L)
{
    lua_pushfstring(L, "Channel '%s'", channel_check(L)->name);

    return 1;
}

static const luaL_Reg channel_methods[] = {
    {"send",    channel_send},
    {"receive", channel_receive},
    {"count",   channel_count},
    {NULL, NULL}
};

// silo.channel(name), satcom.channel(name)
int silo_channel_open(lua_State *L)
{
    const char *name = luaL_checkstring(L, 1);

    NamedChannel *n;

    NamedChannel **ud = (NamedChannel **)lua_newuserdata(L, sizeof(NamedChannel *));

    n = channel_find(name);

    if (!n) { return luaL_error(L, "out of memory"); }

    *ud = n;

    if (luaL_newmetatable(L, CHANNEL_METATABLE))
    {
        lua_newtable(L);

        luaL_setfuncs(L, channel_methods, 0);

        lua_setfield(L, -2, "__index");

        lua_pushcfunction(L, channel_tostring);

        lua_setfield(L, -2, "__tostring");

        lua_pushboolean(L, 0);

        lua_setfield(L, -2, "__metatable");
    }

    lua_setmetatable(L, -2);

    return 1;
}

// =================================================================
// Inside a satellite: the global table 'satcom'
// =================================================================

static int satcom_send(lua_State *L)
{
    comms_send(L, &comms_self(L)->outbox, 1);

    return 0;
}

static int satcom_receive(lua_State *L)
{
    Satellite *f = comms_self(L);

    return comms_receive(L, &f->inbox, 1, check_self, f);
}

static const luaL_Reg satcom_lib[] = {
    {"send",    satcom_send},
    {"receive", satcom_receive},
    {"channel", silo_channel_open},
    {NULL, NULL}
};

void silo_install_satcom(Satellite *f)
{
    lua_State *C = f->L;

    lua_pushlightuserdata(C, (void *)&self_key);

    lua_pushlightuserdata(C, f);

    lua_rawset(C, LUA_REGISTRYINDEX);

    lua_newtable(C);

    luaL_setfuncs(C, satcom_lib, 0);

    lua_setglobal(C, "satcom");
}
