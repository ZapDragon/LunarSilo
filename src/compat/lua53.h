////////////////////////////////////////////////
//                                            //
//   Factory compat header - Lua 5.3          //
//                                            //
//   Targets: 5.3.0 through 5.3.6            //
//                                            //
//   Feature flags and shims for Lua 5.3      //
//                                            //
////////////////////////////////////////////////

#ifndef FACTORY_COMPAT_LUA53_H
#define FACTORY_COMPAT_LUA53_H

// =========================================================
// Feature manifest: what Lua 5.3 HAS
// =========================================================

#define FACTORY_HAS_COPY
#define FACTORY_HAS_ROTATE
#define FACTORY_HAS_ARITH
#define FACTORY_HAS_COMPARE
#define FACTORY_HAS_ISINTEGER
#define FACTORY_HAS_ISYIELDABLE
#define FACTORY_HAS_GETI
#define FACTORY_HAS_RAWGETP
#define FACTORY_HAS_LEN
#define FACTORY_HAS_STRINGTONUMBER
#define FACTORY_HAS_VERSION
#define FACTORY_HAS_UPVALUEID
#define FACTORY_HAS_TRACEBACK
#define FACTORY_HAS_LOADBUFFERX
#define FACTORY_GETTERS_RETURN_TYPE
#define FACTORY_HAS_COROUTINE_LIB
#define FACTORY_HAS_UTF8_LIB

// =========================================================
// Feature manifest: what Lua 5.3 does NOT have
// =========================================================

// (no FACTORY_HAS_TOCLOSE)      -- 5.4+
// (no FACTORY_HAS_CLOSESLOT)    -- 5.4.3+
// (no FACTORY_HAS_CLOSETHREAD)  -- 5.4.6+
// (no FACTORY_HAS_WARNING)      -- 5.4+
// (no FACTORY_HAS_USERDATAUV)   -- 5.4+
// (no FACTORY_GC_VARIADIC)      -- 5.4+
// (no FACTORY_HAS_FENV)         -- 5.1 only
// (no FACTORY_HAS_EQUAL)        -- 5.1 only
// (no FACTORY_HAS_CPCALL)       -- 5.1 only
// (no FACTORY_USE_REGISTER)     -- 5.1 only

// =========================================================
// Shims
// =========================================================

#define factory_requiref luaL_requiref

#endif // FACTORY_COMPAT_LUA53_H
