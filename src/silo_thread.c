////////////////////////////////////////////////
//                                            //
//      LUNARSILO - silo_thread.c             //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Threading: worker, start, join,          //
//   reset, status                            //
//                                            //
////////////////////////////////////////////////

#include "lunarsilo.h"

// =================================================================
// Thread worker function
// =================================================================

static SILO_THREAD_RETURN silo_thread_worker(void *arg)
{
    Satellite *f = (Satellite *)arg;

    int status;

    if (f->thread_is_file)
    {
#ifdef SILO_HAS_LOADBUFFERX
        status = luaL_loadfilex(f->L, f->thread_code, NULL);
#else
        status = luaL_loadfile(f->L, f->thread_code);
#endif
    }
    else
    {
        size_t len = strlen(f->thread_code);

#ifdef SILO_HAS_LOADBUFFERX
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
            silo_mutex_lock(&f->mutex);

            errlog_push(&f->errors, err, elen);

            silo_mutex_unlock(&f->mutex);
        }

        lua_pop(f->L, 1);
    }

    // Post-execution GC
    lua_gc(f->L, LUA_GCCOLLECT, 0);

    // Store exit status and transition state
    silo_mutex_lock(&f->mutex);

    f->thread_exit_status = status;

    silo_store(&f->thread_state, (status != 0) ? SILO_THREAD_DEAD : SILO_THREAD_IDLE);

    silo_mutex_unlock(&f->mutex);

    // Nothing more will be sent
    silo_channel_wake(&f->outbox);

    free(f->thread_code);

    f->thread_code = NULL;

    return SILO_THREAD_RETURN_VALUE;
}

// =================================================================
// start_thread(code [, "file"])
// =================================================================

int sat_start_thread(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    const char *code;

    const char *mode;

    int is_file;

    int rc;

    if (silo_load(&f->thread_state) == SILO_THREAD_RUNNING) { return luaL_error(L, "satellite thread is already running"); }

    if (silo_load(&f->thread_state) == SILO_THREAD_DEAD) { return luaL_error(L, "satellite thread has crashed; call :reset() first"); }

    satellite_room(L, f, 1);

    code = luaL_checkstring(L, 2);

    mode = luaL_optstring(L, 3, "string");

    is_file = (strcmp(mode, "file") == 0);

    // If there was a previous thread, make sure it's joined
    if (f->thread_created) { silo_thread_join(f->thread); }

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
    silo_store(&f->kill_flag, 0);

    // Install the kill hook (also stores Satellite* in child registry)
    silo_install_kill_hook(f);

    // Install custom print if io_mode is not inherit
    if (f->io_mode != SILO_IO_INHERIT) { silo_install_print(f); }

    // Set running state
    silo_mutex_lock(&f->mutex);

    silo_store(&f->thread_state, SILO_THREAD_RUNNING);

    silo_mutex_unlock(&f->mutex);

    // Create the thread
#ifdef SILO_WINDOWS
    rc = silo_thread_create(&f->thread, (DWORD (WINAPI *)(LPVOID))silo_thread_worker, (void *)f);
#else
    rc = silo_thread_create(&f->thread, silo_thread_worker, (void *)f);
#endif

    if (rc != 0)
    {
        silo_mutex_lock(&f->mutex);

        silo_store(&f->thread_state, SILO_THREAD_IDLE);

        silo_mutex_unlock(&f->mutex);

        free(f->thread_code);

        f->thread_code = NULL;

        return luaL_error(L, "failed to create thread");
    }

    f->thread_created = 1;

    satellite_show_api(L, 1, 0);

    lua_pushboolean(L, 1);

    return 1;
}

// =================================================================
// join_thread()
// =================================================================

int sat_join_thread(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    if (f->thread_created)
    {
        silo_thread_join(f->thread);

        f->thread_created = 0;
    }

    satellite_show_api(L, 1, 1);

    lua_pushinteger(L, f->thread_exit_status);

    return 1;
}

// =================================================================
// reset_thread()
// =================================================================

int sat_reset_thread(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    if (silo_load(&f->thread_state) == SILO_THREAD_RUNNING) { return luaL_error(L, "cannot reset while thread is running"); }

    if (silo_load(&f->thread_state) == SILO_THREAD_DEAD)
    {
        if (f->thread_created)
        {
            silo_thread_join(f->thread);

            f->thread_created = 0;
        }

        // Run GC on the child state
        lua_gc(f->L, LUA_GCCOLLECT, 0);
    }

    // Transition to idle
    silo_mutex_lock(&f->mutex);

    silo_store(&f->thread_state, SILO_THREAD_IDLE);

    silo_mutex_unlock(&f->mutex);

    return 0;
}

// =================================================================
// thread_status()
// =================================================================

int sat_thread_status(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    int state;

    silo_mutex_lock(&f->mutex);

    state = silo_load(&f->thread_state);

    silo_mutex_unlock(&f->mutex);

    if (state != SILO_THREAD_RUNNING) { satellite_show_api(L, 1, 1); }

    switch (state)
    {
        case SILO_THREAD_IDLE:    { lua_pushstring(L, "idle"); break; }
        case SILO_THREAD_RUNNING: { lua_pushstring(L, "running"); break; }
        case SILO_THREAD_DEAD:    { lua_pushstring(L, "dead"); break; }
        default:                     { lua_pushstring(L, "unknown"); break; }
    }

    return 1;
}

// =================================================================
// thread_exit_status()
// =================================================================

int sat_thread_exit_status(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    lua_pushinteger(L, f->thread_exit_status);

    return 1;
}
