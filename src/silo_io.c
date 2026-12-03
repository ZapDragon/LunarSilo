////////////////////////////////////////////////
//                                            //
//      LUNARSILO - silo_io.c                 //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   I/O control and error log API            //
//                                            //
////////////////////////////////////////////////

#include "lunarsilo.h"


// Error log
int sat_errors(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    int i;

    silo_mutex_lock(&f->mutex);

    lua_createtable(L, f->errors.count, 0);

    for (i = 0; i < f->errors.count; i++)
    {
        lua_pushstring(L, f->errors.entries[i]);

        lua_rawseti(L, -2, i + 1);
    }

    silo_mutex_unlock(&f->mutex);

    return 1;
}

int sat_error_count(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    int count;

    silo_mutex_lock(&f->mutex);

    count = f->errors.count;

    silo_mutex_unlock(&f->mutex);

    lua_pushinteger(L, count);

    return 1;
}

int sat_clear_errors(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    silo_mutex_lock(&f->mutex);

    errlog_clear(&f->errors);

    silo_mutex_unlock(&f->mutex);

    return 0;
}

// I/O mode
int sat_iomode(lua_State *L)
{
    Satellite *f = satellite_check(L, 1);

    if (lua_gettop(L) >= 2)
    {
        const char *mode = luaL_checkstring(L, 2);

        if (strcmp(mode, "inherit") == 0) { f->io_mode = SILO_IO_INHERIT; }
        else if (strcmp(mode, "null") == 0) { f->io_mode = SILO_IO_NULL; }
        else if (strcmp(mode, "capture") == 0) { f->io_mode = SILO_IO_CAPTURE; }
        else { return luaL_error(L, "invalid io mode '%s' (use 'inherit', 'null', or 'capture')", mode); }

        if (f->io_mode != SILO_IO_INHERIT) { silo_install_print(f); }

        return 0;
    }

    // Getter
    switch (f->io_mode)
    {
        case SILO_IO_INHERIT: { lua_pushstring(L, "inherit"); break; }
        case SILO_IO_NULL:    { lua_pushstring(L, "null"); break; }
        case SILO_IO_CAPTURE: { lua_pushstring(L, "capture"); break; }
        default:                 { lua_pushstring(L, "unknown"); break; }
    }

    return 1;
}

int sat_output(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    silo_mutex_lock(&f->io_mutex);

    if (f->io_buf.data && f->io_buf.len > 0) { lua_pushlstring(L, f->io_buf.data, f->io_buf.len); }
    else { lua_pushstring(L, ""); }

    silo_mutex_unlock(&f->io_mutex);

    return 1;
}

int sat_clear_output(lua_State *L)
{
    Satellite *f = satellite_check_alive(L, 1);

    silo_mutex_lock(&f->io_mutex);

    iobuf_clear(&f->io_buf);

    silo_mutex_unlock(&f->io_mutex);

    return 0;
}
