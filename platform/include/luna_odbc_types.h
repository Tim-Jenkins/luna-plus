// The ODBC types unixODBC leaves to windows.h when ALREADY_HAVE_WINDOWS_TYPE is set, at the
// sizes Windows' sqltypes.h gives them (#12). Included by platform's sql.h, sqlext.h, sqltypes.h.
#pragma once
#include <windows.h>
#ifndef ALREADY_HAVE_WINDOWS_TYPE
#define ALREADY_HAVE_WINDOWS_TYPE
#define SQL_API
typedef signed char SCHAR;
typedef SCHAR SQLSCHAR;
typedef LONG SDWORD;
typedef ULONG UDWORD;
typedef short SWORD;
typedef unsigned short UWORD;
typedef LONG SLONG;
typedef short SSHORT;
typedef double SDOUBLE;
typedef double LDOUBLE;
typedef float SFLOAT;
typedef void* PTR;
typedef short RETCODE;
typedef HWND SQLHWND;
#endif
