// mstcpip.h for the Linux server build (#12): TCP keep-alive settings for WSAIoctl.
#pragma once
#include <winsock2.h>

struct tcp_keepalive
{
	ULONG onoff;
	ULONG keepalivetime;		// milliseconds before the first probe
	ULONG keepaliveinterval;	// milliseconds between probes
};
#define SIO_KEEPALIVE_VALS 0x98000004
