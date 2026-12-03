////////////////////////////////////////////////
//                                            //
//      LUA FACTORY - factory_thread.c        //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Threading: worker, start, join,          //
//   reset, status                            //
//                                            //
////////////////////////////////////////////////

#include "factory.h"

// =================================================================
// Thread worker function
// =================================================================

static FACTORY_THREAD_RETURN factory_thread_worker(void *arg)
{
    Factory *f = (Factory *)arg;

    int status;

    if (f->thread_is_file)
    {
#ifdef FACTORY_HAS_LOADBUFFERX
        status = luaL_loadfilex(f->L, f->thread_code, NULL);
#else
        status = luaL_loadfile(f->L, f->thread_code);
#endif
    }
    else
    {
        size_t len = strlen(f->thread_code);

#ifdef FACTORY_HAS_LOADBUFFERX
        status = luaL_loadbufferx(f->L, f->thread_code, len, f->thread_code, NULL);
#else
        status = luaL_loadbuffer(f->L, f->thread_code, len, f->thread_code);
#endif
    }

    if (status == 0) { status = lua_pcall(f->L, 0, LUA_MULTRET, 0); }

    if (status != 0)
    {
        size_t elen;

        const char *err = lua_tolstring(f->L, -1, &elen);

        if (err)
        {
            factory_mutex_lock(&f->mutex);

            errlog_push(&f->errors, err, elen);

            factory_mutex_unlock(&f->mutex);
        }

        lua_pop(f->L, 1);
    }

    // Post-execution GC
    lua_gc(f->L, LUA_GCCOLLECT, 0);

    // Store exit status and transition state
    factory_mutex_lock(&f->mutex);

    f->thread_exit_status = status;

    f->thread_state = (status != 0) ? FACTORY_THREAD_DEAD : FACTORY_THREAD_IDLE;

    factory_mutex_unlock(&f->mutex);

    free(f->thread_code);

    f->thread_code = NULL;

    return FACTORY_THREAD_RETURN_VALUE;
}

// =================================================================
// start_thread(code [, "file"])
// =================================================================

int f_start_thread(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    const char *code;

    const char *mode;

    int is_file;

    int rc;

    if (f->thread_state == FACTORY_THREAD_RUNNING) { return luaL_error(L, "factory thread is already running"); }

    if (f->thread_state == FACTORY_THREAD_DEAD) { return luaL_error(L, "factory thread has crashed; call :reset_thread() first"); }

    code = luaL_checkstring(L, 2);

    mode = luaL_optstring(L, 3, "string");

    is_file = (strcmp(mode, "file") == 0);

    // If there was a previous thread, make sure it's joined
    if (f->thread_created) { factory_thread_join(f->thread); }

    // Prepare thread parameters
    if (f->thread_code)
    {
        free(f->thread_code);
        f->thread_code = NULL;
    }

    f->thread_code = (char *)malloc(strlen(code) + 1);

    if (!f->thread_code) { return luaL_error(L, "out of memory"); }

    strcpy(f->thread_code, code);

    f->thread_is_file = is_file;
    f->thread_exit_status = 0;
    f->kill_flag = 0;

    // Install the kill hook (also stores Factory* in child registry)
    factory_install_kill_hook(f);

    // Install custom print if io_mode is not inherit
    if (f->io_mode != FACTORY_IO_INHERIT) { factory_install_print(f); }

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

    if (rc != 0)
    {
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

// =================================================================
// join_thread()
// =================================================================

int f_join_thread(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    if (f->thread_created)
    {
        factory_thread_join(f->thread);

        f->thread_created = 0;
    }

    lua_pushinteger(L, f->thread_exit_status);

    return 1;
}

// =================================================================
// reset_thread()
// =================================================================

int f_reset_thread(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    if (f->thread_state == FACTORY_THREAD_RUNNING) { return luaL_error(L, "cannot reset while thread is running"); }

    if (f->thread_state == FACTORY_THREAD_DEAD)
    {
        if (f->thread_created)
        {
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

// =================================================================
// thread_status()
// =================================================================

int f_thread_status(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    int state;

    factory_mutex_lock(&f->mutex);

    state = f->thread_state;

    factory_mutex_unlock(&f->mutex);

    switch (state)
    {
        case FACTORY_THREAD_IDLE:    { lua_pushstring(L, "idle"); break; }
        case FACTORY_THREAD_RUNNING: { lua_pushstring(L, "running"); break; }
        case FACTORY_THREAD_DEAD:    { lua_pushstring(L, "dead"); break; }
        default:                     { lua_pushstring(L, "unknown"); break; }
    }

    return 1;
}

// =================================================================
// thread_exit_status()
// =================================================================

int f_thread_exit_status(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    lua_pushinteger(L, f->thread_exit_status);

    return 1;
}
