#pragma once

#include <winsock2.h>

BOOL StartAcceptThread(SOCKET sckListen);
void EndAcceptThread();