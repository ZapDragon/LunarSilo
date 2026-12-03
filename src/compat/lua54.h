////////////////////////////////////////////////
//                                            //
//   Satellite compat header - Lua 5.4          //
//                                            //
//   Targets: 5.4.0 through 5.4.8            //
//                                            //
//   Feature flags and shims for Lua 5.4      //
//                                            //
//   NOTE: The 5.4.x series has API changes   //
//   across patch versions. Specifics:        //
//                                            //
//   lua_closeslot:    added in 5.4.3         //
//   lua_closethread:  added in 5.4.6         //
//                                            //
//   LUA_VERSION_RELEASE_NUM is BROKEN for    //
//   5.4.0-5.4.3 (all report 50400).          //
//   5.4.4+ has correct release numbers.      //
//                                            //
////////////////////////////////////////////////

#ifndef SILO_COMPAT_LUA54_H
#define SILO_COMPAT_LUA54_H

// =========================================================
// Feature manifest: what ALL of 5.4.x HAS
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
#define SILO_HAS_WARNING
#define SILO_HAS_USERDATAUV
#define SILO_GC_VARIADIC
#define SILO_HAS_COROUTINE_LIB
#define SILO_HAS_UTF8_LIB
#define SILO_VERSION_RETURNS_VALUE
#define SILO_HAS_RIDX_GLOBALS

// =========================================================
// Sub-version features: lua_closeslot (5.4.3+)
//
// 5.4.0-5.4.2: no lua_closeslot
// 5.4.3:       has lua_closeslot, but reports RELEASE_NUM=50400
// 5.4.4+:      has lua_closeslot, correct RELEASE_NUM
//
// Conservative: only enable for 5.4.4+ by default.
// Override with -DSILO_HAS_CLOSESLOT for 5.4.3.
// =========================================================

#if LUA_VERSION_RELEASE_NUM >= 50404
#define SILO_HAS_CLOSESLOT
#endif

// =========================================================
// Sub-version features: lua_closethread (5.4.6+)
//
// 5.4.0-5.4.5: no lua_closethread (use lua_resetthread)
// 5.4.6+:      has lua_closethread
// =========================================================

#if LUA_VERSION_RELEASE_NUM >= 50406
#define SILO_HAS_CLOSETHREAD
#endif

// =========================================================
// NOT in 5.4
// =========================================================

// (no SILO_HAS_FENV)       -- 5.1 only
// (no SILO_HAS_EQUAL)      -- 5.1 only
// (no SILO_HAS_CPCALL)     -- 5.1 only
// (no SILO_USE_REGISTER)   -- 5.1 only

// =========================================================
// Shims
// =========================================================

#define silo_requiref luaL_requiref

#endif // SILO_COMPAT_LUA54_H
