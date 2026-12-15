// tchar.h for the Linux server build (#12): the servers build with _MBCS, so TCHAR is char.
#pragma once
#include "luna_compat.h"

// MSVC's struct _tstat is struct _stat; _tstat() takes a Windows path, as luna_stat does.
#ifdef __cplusplus
struct _tstat : stat {};
#endif
#define _tstat(path, status) luna_stat(path, status)
