#pragma once 

#include "../4DYUCHINET_COMMON/stdafx.h"
#include "../4DYUCHINET_COMMON/typedef.h"

BOOL StartConnectThread(DWORD dwMaxConnectNumAtSameTime);
BOOL Connect(char* szIP,WORD wPort,CONNECTSUCCESSFUNC SuccessFunc,CONNECTFAILFUNC FailFunc,CNetwork* pNetwork,void* pExt);
void EndConnectThread();
