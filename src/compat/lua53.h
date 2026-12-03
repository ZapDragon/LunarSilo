////////////////////////////////////////////////
//                                            //
//   Satellite compat header - Lua 5.3          //
//                                            //
//   Targets: 5.3.0 through 5.3.6            //
//                                            //
//   Feature flags and shims for Lua 5.3      //
//                                            //
////////////////////////////////////////////////

#ifndef SILO_COMPAT_LUA53_H
#define SILO_COMPAT_LUA53_H

// =========================================================
// Feature manifest: what Lua 5.3 HAS
// =========================================================

#define SILO_HAS_COPY
#define SILO_HAS_ROTATE
#define SILO_HAS_ARITH
#define SILO_HAS_COMPARE
#define SILO_HAS_ISINTEGER
#define SILO_HAS_ISYIELDABLE
#define SILO_HAS_GETI
#define SILO_HAS_RAWGETP
#define SILO_HAS_LEN
#define SILO_HAS_STRINGTONUMBER
#define SILO_HAS_VERSION
#define SILO_HAS_UPVALUEID
#define SILO_HAS_TRACEBACK
#define SILO_HAS_LOADBUFFERX
#define SILO_GETTERS_RETURN_TYPE
#define SILO_HAS_COROUTINE_LIB
#define SILO_HAS_UTF8_LIB

// =========================================================
// Feature manifest: what Lua 5.3 does NOT have
// =========================================================

// (no SILO_HAS_TOCLOSE)      -- 5.4+
// (no SILO_HAS_CLOSESLOT)    -- 5.4.3+
// (no SILO_HAS_CLOSETHREAD)  -- 5.4.6+
// (no SILO_HAS_WARNING)      -- 5.4+
// (no SILO_HAS_USERDATAUV)   -- 5.4+
// (no SILO_GC_VARIADIC)      -- 5.4+
// (no SILO_HAS_FENV)         -- 5.1 only
// (no SILO_HAS_EQUAL)        -- 5.1 only
// (no SILO_HAS_CPCALL)       -- 5.1 only
// (no SILO_USE_REGISTER)     -- 5.1 only

// =========================================================
// Shims
// =========================================================

#define silo_requiref luaL_requiref

#endif // SILO_COMPAT_LUA53_H
