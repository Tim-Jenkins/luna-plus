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

typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define closesocket close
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
#ifdef __cplusplus
extern "C" {
#endif
static inline int WSAStartup(WORD version, LPWSADATA data) { (void)version; (void)data; return 0; }
static inline int WSACleanup(void) { return 0; }
int WSAGetLastError(void);
#ifdef __cplusplus
}
#endif
