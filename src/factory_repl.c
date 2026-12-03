////////////////////////////////////////////////
//                                            //
//      LUA FACTORY - factory_repl.c          //
//                                            //
//   Author:                                  //
//   Xylex Rayne - May 2026                   //
//                                            //
//   Description:                             //
//   Interactive REPL inside a child state    //
//                                            //
////////////////////////////////////////////////

#include "factory.h"

static char *factory_repl_readline(const char *prompt)
{
    char buf[4096];

    size_t len;

    char *line;

    fputs(prompt, stdout);

    fflush(stdout);

    if (!fgets(buf, sizeof(buf), stdin)) { return NULL; }

    len = strlen(buf);

    // Strip trailing newline
    while (len > 0 && (buf[len-1] == '\n' || buf[len-1] == '\r')) { buf[--len] = '\0'; }

    line = (char *)malloc(len + 1);

    if (!line) { return NULL; }

    memcpy(line, buf, len + 1);

    return line;
}

static char *factory_repl_append(char *buf, const char *line)
{
    size_t blen = strlen(buf);

    size_t llen = strlen(line);

    char *newbuf = (char *)realloc(buf, blen + 1 + llen + 1);

    if (!newbuf) { free(buf); return NULL; }

    newbuf[blen] = '\n';

    memcpy(newbuf + blen + 1, line, llen + 1);

    return newbuf;
}

static int factory_repl_incomplete(lua_State *child)
{
    size_t len;

    const char *msg;

    if (!lua_isstring(child, -1)) { return 0; }

    msg = lua_tolstring(child, -1, &len);

    // Lua signals incomplete input with "<eof>" at the end of the error
    if (len >= 5 && strcmp(msg + len - 5, "<eof>") == 0) { return 1; }

    // Some versions use "'<eof>'"
    if (len >= 7 && strcmp(msg + len - 7, "'<eof>'") == 0) { return 1; }

    return 0;
}

int f_repl(lua_State *L)
{
    Factory *f = factory_check(L, 1);

    const char *prompt_base = luaL_optstring(L, 2, "factory:repl");

    char prompt1[128], prompt2[128];

    lua_State *child = f->L;

    snprintf(prompt1, sizeof(prompt1), "%s> ", prompt_base);

    snprintf(prompt2, sizeof(prompt2), "%s>> ", prompt_base);

    fputs("Entering factory REPL (type 'exit' or Ctrl+D to return)\n", stdout);

    fflush(stdout);

    for (;;)
    {
        char *line = factory_repl_readline(prompt1);

        char *chunk;

        int status;

        // EOF - exit REPL
        if (!line)
        {
            fputs("\n", stdout);
            break;
        }

        // "exit" / "quit" command
        if (strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0)
        {
            free(line);
            break;
        }

        // Empty line - skip
        if (line[0] == '\0')
        {
            free(line);
            continue;
        }

        // "= expr" shorthand
        if (line[0] == '=')
        {
            size_t elen = strlen(line + 1);

            chunk = (char *)malloc(7 + elen + 1);

            if (chunk)
            {
                memcpy(chunk, "return ", 7);
                memcpy(chunk + 7, line + 1, elen + 1);
            }

            free(line);

            if (!chunk) { continue; }
        }
        else
        {
            chunk = line;
        }

        // Load the chunk
#ifdef FACTORY_HAS_LOADBUFFERX
        status = luaL_loadbufferx(child, chunk, strlen(chunk), "=repl", NULL);
#else
        status = luaL_loadbuffer(child, chunk, strlen(chunk), "=repl");
#endif

        // Multiline handling
        while (status != 0 && factory_repl_incomplete(child))
        {
            char *more;

            lua_pop(child, 1);

            more = factory_repl_readline(prompt2);

            if (!more)
            {
                fputs("\n", stdout);
                status = -1;
                break;
            }

            chunk = factory_repl_append(chunk, more);

            free(more);

            if (!chunk) { status = -1; break; }

#ifdef FACTORY_HAS_LOADBUFFERX
            status = luaL_loadbufferx(child, chunk, strlen(chunk), "=repl", NULL);
#else
            status = luaL_loadbuffer(child, chunk, strlen(chunk), "=repl");
#endif
        }

        if (status == 0)
        {
            // Execute the loaded chunk
            int base = lua_gettop(child) - 1;

            status = lua_pcall(child, 0, LUA_MULTRET, 0);

            if (status == 0)
            {
                // Print any return values
                int nresults = lua_gettop(child) - base;

                if (nresults > 0)
                {
                    int i;

                    // Use tostring on each result for display
                    for (i = base + 1; i <= lua_gettop(child); i++)
                    {
                        size_t slen;

                        const char *s;

                        if (i > base + 1) { fputs("\t", stdout); }

                        // Try tostring metamethod
                        lua_getglobal(child, "tostring");

                        lua_pushvalue(child, i);

                        if (lua_pcall(child, 1, 1, 0) == 0)
                        {
                            s = lua_tolstring(child, -1, &slen);

                            if (s) { fwrite(s, 1, slen, stdout); }
                        }

                        lua_pop(child, 1);
                    }

                    fputs("\n", stdout);

                    fflush(stdout);

                    // Pop the results
                    lua_settop(child, base);
                }
            }
            else
            {
                // Runtime error
                size_t elen;

                const char *err = lua_tolstring(child, -1, &elen);

                if (err) { fputs(err, stderr); fputs("\n", stderr); fflush(stderr); }

                lua_pop(child, 1);
            }
        }
        else if (status > 0)
        {
            // Syntax error (not incomplete)
            size_t elen;

            const char *err = lua_tolstring(child, -1, &elen);

            if (err) { fputs(err, stderr); fputs("\n", stderr); fflush(stderr); }

            lua_pop(child, 1);
        }
        // status == -1 means we aborted (EOF during multiline)

        free(chunk);
    }

    fputs("Exiting factory REPL\n", stdout);

    fflush(stdout);

    return 0;
}
