////////////////////////////////////////////////
//                                            //
//   Factory compat header - Lua 5.2          //
//                                            //
//   Targets: 5.2.0 through 5.2.4            //
//                                            //
//   Feature flags and shims for Lua 5.2      //
//                                            //
////////////////////////////////////////////////

#ifndef FACTORY_COMPAT_LUA52_H
#define FACTORY_COMPAT_LUA52_H

// =========================================================
// Feature manifest: what Lua 5.2 HAS
// =========================================================

#define FACTORY_HAS_COPY
#define FACTORY_HAS_ARITH
#define FACTORY_HAS_COMPARE
#define FACTORY_HAS_LEN
#define FACTORY_HAS_VERSION
#define FACTORY_HAS_UPVALUEID
#define FACTORY_HAS_TRACEBACK
#define FACTORY_HAS_LOADBUFFERX
#define FACTORY_HAS_COROUTINE_LIB

// =========================================================
// Feature manifest: what Lua 5.2 does NOT have
// =========================================================

// (no FACTORY_HAS_ROTATE)         -- 5.3+
// (no FACTORY_HAS_ISINTEGER)      -- 5.3+
// (no FACTORY_HAS_ISYIELDABLE)    -- 5.3+
// (no FACTORY_HAS_GETI)           -- 5.3+
// (no FACTORY_HAS_RAWGETP)        -- 5.3+
// (no FACTORY_HAS_STRINGTONUMBER) -- 5.3+
// (no FACTORY_HAS_TOCLOSE)        -- 5.4+
// (no FACTORY_HAS_CLOSESLOT)      -- 5.4.3+
// (no FACTORY_HAS_CLOSETHREAD)    -- 5.4.6+
// (no FACTORY_HAS_WARNING)        -- 5.4+
// (no FACTORY_HAS_USERDATAUV)     -- 5.4+
// (no FACTORY_GC_VARIADIC)        -- 5.4+
// (no FACTORY_HAS_FENV)           -- 5.1 only
// (no FACTORY_HAS_EQUAL)          -- 5.1 only
// (no FACTORY_HAS_CPCALL)         -- 5.1 only
// (no FACTORY_USE_REGISTER)       -- 5.1 only

// =========================================================
// Return type flags
// =========================================================

// 5.2: gettable/getfield/rawget etc still return void
// (no FACTORY_GETTERS_RETURN_TYPE)

// =========================================================
// Shims
// =========================================================

// luaL_requiref exists natively in 5.2
#define factory_requiref luaL_requiref

#endif // FACTORY_COMPAT_LUA52_H
