// winsock2.h for the Linux server build (#12): BSD sockets under Winsock's names.
#pragma once
#include <windows.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <errno.h>

typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
typedef struct sockaddr SOCKADDR;
typedef struct sockaddr* LPSOCKADDR;
typedef struct sockaddr* PSOCKADDR;
typedef struct sockaddr_in SOCKADDR_IN;
typedef struct sockaddr_in* LPSOCKADDR_IN;
typedef struct sockaddr_in* PSOCKADDR_IN;
typedef struct hostent HOSTENT;
typedef struct hostent* LPHOSTENT;
typedef struct in_addr IN_ADDR;

typedef struct WSAData { WORD wVersion; WORD wHighVersion; char szDescription[257]; char szSystemStatus[129]; } WSADATA, *LPWSADATA;
// Winsock's error names. Errors are errno values here (WSAGetLastError returns errno), so these
// are the matching errno codes. The overlapped calls below also set ERROR_IO_PENDING there.
#define WSAEINTR EINTR
#define WSAEWOULDBLOCK EWOULDBLOCK
#define WSAEINPROGRESS EINPROGRESS
#define WSAEALREADY EALREADY
#define WSAENOTSOCK ENOTSOCK
#define WSAEINVAL EINVAL
#define WSAEMSGSIZE EMSGSIZE
#define WSAEADDRINUSE EADDRINUSE
#define WSAENETDOWN ENETDOWN
#define WSAENETUNREACH ENETUNREACH
#define WSAECONNABORTED ECONNABORTED
#define WSAECONNRESET ECONNRESET
#define WSAENOBUFS ENOBUFS
#define WSAENOTCONN ENOTCONN
#define WSAETIMEDOUT ETIMEDOUT
#define WSAECONNREFUSED ECONNREFUSED
#define WSAEHOSTUNREACH EHOSTUNREACH
#define WSA_IO_PENDING ERROR_IO_PENDING

typedef struct _WSABUF { ULONG len; CHAR* buf; } WSABUF, *LPWSABUF;
typedef OVERLAPPED WSAOVERLAPPED;
typedef LPOVERLAPPED LPWSAOVERLAPPED;
typedef void (*LPWSAOVERLAPPED_COMPLETION_ROUTINE)(DWORD error, DWORD bytes, LPWSAOVERLAPPED overlapped, DWORD flags);
typedef int (*LPCONDITIONPROC)(void*, void*, void*, void*, void*, void*, unsigned int*, DWORD_PTR);
typedef unsigned int GROUP;
typedef struct _WSAPROTOCOL_INFOA* LPWSAPROTOCOL_INFOA;
#define WSA_FLAG_OVERLAPPED 0x01

#ifdef __cplusplus
extern "C" {
#endif
static inline int WSAStartup(WORD version, LPWSADATA data) { (void)version; (void)data; return 0; }
static inline int WSACleanup(void) { return 0; }
int WSAGetLastError(void);
void WSASetLastError(int error);

// Closes a socket. As on Windows, overlapped operations still pending on it complete with
// ERROR_OPERATION_ABORTED, and a thread blocked in accept() on it returns.
int closesocket(SOCKET socket);

SOCKET WSASocketA(int family, int type, int protocol, LPWSAPROTOCOL_INFOA info, GROUP group, DWORD flags);
#define WSASocket WSASocketA
// The condition function isn't supported: pass NULL.
SOCKET WSAAccept(SOCKET socket, struct sockaddr* address, int* length, LPCONDITIONPROC condition, DWORD_PTR data);
// Only SIO_KEEPALIVE_VALS (mstcpip.h).
int WSAIoctl(SOCKET socket, DWORD code, void* in, DWORD inSize, void* out, DWORD outSize, LPDWORD bytesReturned,
	LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE routine);

// Overlapped receive and send, on a socket attached to a completion port with
// CreateIoCompletionPort. Each queues one completion to the port when done, even when it finishes
// at once (then it returns 0; otherwise SOCKET_ERROR with WSA_IO_PENDING). A failure found at once
// returns SOCKET_ERROR with its error and queues nothing. A receive of 0 bytes means the peer
// closed the connection. No completion routines, and one receive and one send at a time per socket.
int WSARecv(SOCKET socket, LPWSABUF buffers, DWORD count, LPDWORD bytes, LPDWORD flags,
	LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE routine);
int WSASend(SOCKET socket, LPWSABUF buffers, DWORD count, LPDWORD bytes, DWORD flags,
	LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE routine);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
// Winsock passes address lengths as int; these take them as Windows code does.
static inline int getpeername(SOCKET s, struct sockaddr* address, int* length)
{
	socklen_t size = (socklen_t)*length;
	const int result = getpeername(s, address, &size);
	*length = (int)size;
	return result;
}
static inline int getsockname(SOCKET s, struct sockaddr* address, int* length)
{
	socklen_t size = (socklen_t)*length;
	const int result = getsockname(s, address, &size);
	*length = (int)size;
	return result;
}
static inline SOCKET accept(SOCKET s, struct sockaddr* address, int* length)
{
	socklen_t size = length ? (socklen_t)*length : 0;
	const SOCKET result = accept(s, address, length ? &size : NULL);
	if (length)
		*length = (int)size;
	return result;
}
static inline int getsockopt(SOCKET s, int level, int name, char* value, int* length)
{
	socklen_t size = (socklen_t)*length;
	const int result = getsockopt(s, level, name, value, &size);
	*length = (int)size;
	return result;
}
static inline int recvfrom(SOCKET s, char* buffer, int length, int flags, struct sockaddr* from, int* fromLength)
{
	socklen_t size = fromLength ? (socklen_t)*fromLength : 0;
	const int result = (int)recvfrom(s, buffer, (size_t)length, flags, from, fromLength ? &size : NULL);
	if (fromLength)
		*fromLength = (int)size;
	return result;
}
#endif
