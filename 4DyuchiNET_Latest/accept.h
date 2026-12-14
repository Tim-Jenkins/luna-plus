#include "../4DYUCHINET_COMMON/stdafx.h"


class CNetwork;

BOOL StartAcceptThread( CNetwork* pNetwork );
BOOL EndAcceptThread( SOCKET socketListen, HANDLE hAcceptThread );