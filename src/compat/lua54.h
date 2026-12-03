////////////////////////////////////////////////
//                                            //
//   Factory compat header - Lua 5.4          //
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

#ifndef FACTORY_COMPAT_LUA54_H
#define FACTORY_COMPAT_LUA54_H

// =========================================================
// Feature manifest: what ALL of 5.4.x HAS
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
#define FACTORY_HAS_WARNING
#define FACTORY_HAS_USERDATAUV
#define FACTORY_GC_VARIADIC
#define FACTORY_HAS_COROUTINE_LIB
#define FACTORY_HAS_UTF8_LIB
#define FACTORY_VERSION_RETURNS_VALUE
#define FACTORY_HAS_RIDX_GLOBALS

// =========================================================
// Sub-version features: lua_closeslot (5.4.3+)
//
// 5.4.0-5.4.2: no lua_closeslot
// 5.4.3:       has lua_closeslot, but reports RELEASE_NUM=50400
// 5.4.4+:      has lua_closeslot, correct RELEASE_NUM
//
// Conservative: only enable for 5.4.4+ by default.
// Override with -DFACTORY_HAS_CLOSESLOT for 5.4.3.
// =========================================================

#if LUA_VERSION_RELEASE_NUM >= 50404
#define FACTORY_HAS_CLOSESLOT
#endif

// =========================================================
// Sub-version features: lua_closethread (5.4.6+)
//
// 5.4.0-5.4.5: no lua_closethread (use lua_resetthread)
// 5.4.6+:      has lua_closethread
// =========================================================

#if LUA_VERSION_RELEASE_NUM >= 50406
#define FACTORY_HAS_CLOSETHREAD
#endif

// =========================================================
// NOT in 5.4
// =========================================================

// (no FACTORY_HAS_FENV)       -- 5.1 only
// (no FACTORY_HAS_EQUAL)      -- 5.1 only
// (no FACTORY_HAS_CPCALL)     -- 5.1 only
// (no FACTORY_USE_REGISTER)   -- 5.1 only

// =========================================================
// Shims
// =========================================================

#define factory_requiref luaL_requiref

#endif // FACTORY_COMPAT_LUA54_H
