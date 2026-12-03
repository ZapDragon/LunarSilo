////////////////////////////////////////////////
//                                            //
//   Satellite compat header - Lua 5.5          //
//                                            //
//   Targets: 5.5.0+                          //
//                                            //
//   Feature flags and shims for Lua 5.5      //
//                                            //
////////////////////////////////////////////////

#ifndef SILO_COMPAT_LUA55_H
#define SILO_COMPAT_LUA55_H

// =========================================================
// Feature manifest: what Lua 5.5 HAS
//
// 5.5 has everything 5.4.8 has, plus potentially new APIs.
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
#define SILO_HAS_TOCLOSE
#define SILO_HAS_CLOSESLOT
#define SILO_HAS_CLOSETHREAD
#define SILO_HAS_WARNING
#define SILO_HAS_USERDATAUV
#define SILO_GC_VARIADIC
#define SILO_HAS_COROUTINE_LIB
#define SILO_HAS_UTF8_LIB
#define SILO_VERSION_RETURNS_VALUE
#define SILO_HAS_RIDX_GLOBALS

// =========================================================
// NOT in 5.5
// =========================================================

// (no SILO_HAS_FENV)       -- 5.1 only
// (no SILO_HAS_EQUAL)      -- 5.1 only
// (no SILO_HAS_CPCALL)     -- 5.1 only
// (no SILO_USE_REGISTER)   -- 5.1 only

// =========================================================
// Shims
// =========================================================

#define silo_requiref luaL_requiref

#endif // SILO_COMPAT_LUA55_H
