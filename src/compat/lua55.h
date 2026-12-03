////////////////////////////////////////////////
//                                            //
//   Factory compat header - Lua 5.5          //
//                                            //
//   Targets: 5.5.0+                          //
//                                            //
//   Feature flags and shims for Lua 5.5      //
//                                            //
////////////////////////////////////////////////

#ifndef FACTORY_COMPAT_LUA55_H
#define FACTORY_COMPAT_LUA55_H

// =========================================================
// Feature manifest: what Lua 5.5 HAS
//
// 5.5 has everything 5.4.8 has, plus potentially new APIs.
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
#define FACTORY_HAS_TOCLOSE
#define FACTORY_HAS_CLOSESLOT
#define FACTORY_HAS_CLOSETHREAD
#define FACTORY_HAS_WARNING
#define FACTORY_HAS_USERDATAUV
#define FACTORY_GC_VARIADIC
#define FACTORY_HAS_COROUTINE_LIB
#define FACTORY_HAS_UTF8_LIB
#define FACTORY_VERSION_RETURNS_VALUE
#define FACTORY_HAS_RIDX_GLOBALS

// =========================================================
// NOT in 5.5
// =========================================================

// (no FACTORY_HAS_FENV)       -- 5.1 only
// (no FACTORY_HAS_EQUAL)      -- 5.1 only
// (no FACTORY_HAS_CPCALL)     -- 5.1 only
// (no FACTORY_USE_REGISTER)   -- 5.1 only

// =========================================================
// Shims
// =========================================================

#define factory_requiref luaL_requiref

#endif // FACTORY_COMPAT_LUA55_H
