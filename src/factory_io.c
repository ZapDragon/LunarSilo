////////////////////////////////////////////////
//                                            //
//      LUA FACTORY - factory_io.c            //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   I/O control and error log API            //
//                                            //
////////////////////////////////////////////////

#include "factory.h"


// Error log
int f_errors(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    int i;

    factory_mutex_lock(&f->mutex);

    lua_createtable(L, f->errors.count, 0);

    for (i = 0; i < f->errors.count; i++)
    {
        lua_pushstring(L, f->errors.entries[i]);

        lua_rawseti(L, -2, i + 1);
    }

    factory_mutex_unlock(&f->mutex);

    return 1;
}

int f_error_count(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    int count;

    factory_mutex_lock(&f->mutex);

    count = f->errors.count;

    factory_mutex_unlock(&f->mutex);

    lua_pushinteger(L, count);

    return 1;
}

int f_clear_errors(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    factory_mutex_lock(&f->mutex);

    errlog_clear(&f->errors);

    factory_mutex_unlock(&f->mutex);

    return 0;
}

// I/O mode
int f_iomode(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    if (lua_gettop(L) >= 2)
    {
        const char *mode = luaL_checkstring(L, 2);

        if (strcmp(mode, "inherit") == 0) { f->io_mode = FACTORY_IO_INHERIT; }
        else if (strcmp(mode, "null") == 0) { f->io_mode = FACTORY_IO_NULL; }
        else if (strcmp(mode, "capture") == 0) { f->io_mode = FACTORY_IO_CAPTURE; }
        else { return luaL_error(L, "invalid io mode '%s' (use 'inherit', 'null', or 'capture')", mode); }

        if (f->io_mode != FACTORY_IO_INHERIT) { factory_install_print(f); }

        return 0;
    }

    // Getter
    switch (f->io_mode)
    {
        case FACTORY_IO_INHERIT: { lua_pushstring(L, "inherit"); break; }
        case FACTORY_IO_NULL:    { lua_pushstring(L, "null"); break; }
        case FACTORY_IO_CAPTURE: { lua_pushstring(L, "capture"); break; }
        default:                 { lua_pushstring(L, "unknown"); break; }
    }

    return 1;
}

int f_output(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    factory_mutex_lock(&f->io_mutex);

    if (f->io_buf.data && f->io_buf.len > 0) { lua_pushlstring(L, f->io_buf.data, f->io_buf.len); }
    else { lua_pushstring(L, ""); }

    factory_mutex_unlock(&f->io_mutex);

    return 1;
}

int f_clear_output(lua_State *L)
{
    Factory *f = factory_check_alive(L, 1);

    factory_mutex_lock(&f->io_mutex);

    iobuf_clear(&f->io_buf);

    factory_mutex_unlock(&f->io_mutex);

    return 0;
}
