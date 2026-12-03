////////////////////////////////////////////////
//                                            //
//   Satellite compat header - Lua 5.2          //
//                                            //
//   Targets: 5.2.0 through 5.2.4            //
//                                            //
//   Feature flags and shims for Lua 5.2      //
//                                            //
////////////////////////////////////////////////

#ifndef SILO_COMPAT_LUA52_H
#define SILO_COMPAT_LUA52_H

// =========================================================
// Feature manifest: what Lua 5.2 HAS
// =========================================================

#define SILO_HAS_COPY
#define SILO_HAS_ARITH
#define SILO_HAS_COMPARE
#define SILO_HAS_LEN
#define SILO_HAS_VERSION
#define SILO_HAS_UPVALUEID
#define SILO_HAS_TRACEBACK
#define SILO_HAS_LOADBUFFERX
#define SILO_HAS_COROUTINE_LIB

// =========================================================
// Feature manifest: what Lua 5.2 does NOT have
// =========================================================

// (no SILO_HAS_ROTATE)         -- 5.3+
// (no SILO_HAS_ISINTEGER)      -- 5.3+
// (no SILO_HAS_ISYIELDABLE)    -- 5.3+
// (no SILO_HAS_GETI)           -- 5.3+
// (no SILO_HAS_RAWGETP)        -- 5.3+
// (no SILO_HAS_STRINGTONUMBER) -- 5.3+
// (no SILO_HAS_TOCLOSE)        -- 5.4+
// (no SILO_HAS_CLOSESLOT)      -- 5.4.3+
// (no SILO_HAS_CLOSETHREAD)    -- 5.4.6+
// (no SILO_HAS_WARNING)        -- 5.4+
// (no SILO_HAS_USERDATAUV)     -- 5.4+
// (no SILO_GC_VARIADIC)        -- 5.4+
// (no SILO_HAS_FENV)           -- 5.1 only
// (no SILO_HAS_EQUAL)          -- 5.1 only
// (no SILO_HAS_CPCALL)         -- 5.1 only
// (no SILO_USE_REGISTER)       -- 5.1 only

// =========================================================
// Return type flags
// =========================================================

// 5.2: gettable/getfield/rawget etc still return void
// (no SILO_GETTERS_RETURN_TYPE)

// =========================================================
// Shims
// =========================================================

// luaL_requiref exists natively in 5.2
#define silo_requiref luaL_requiref

#endif // SILO_COMPAT_LUA52_H
