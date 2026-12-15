// Checks 4DyuchiNET end to end through its interface, as the servers use it (#12): a user-side
// echo server, plain TCP clients, a server-side connection to itself, and a timer event.
// Prints each check and exits non-zero if any fails.
//
// Messages on the wire are a 2-byte little-endian length, then the bytes. Each callback runs on
// the network's main thread, as in the servers.
#include <windows.h>
#include <winsock2.h>
#include "../../4DYUCHINET_COMMON/inetwork.h"
#include "../../4DYUCHINET_COMMON/INetwork_GUID.h"
#include <atomic>
#include <string>
#include <thread>
#include <vector>

static int failures;

#define CHECK(expression) \
	do { \
		const bool ok = (expression); \
		printf("%s %s\n", ok ? "ok  " : "FAIL", #expression); \
		if (!ok) ++failures; \
	} while (0)

static I4DyuchiNET* network;
static std::atomic<int> usersAccepted, usersDisconnected, serversAccepted, serversDisconnected;
static std::atomic<int> userMessages, serverMessages, timerTicks, connectSuccesses, connectFailures;
static std::atomic<DWORD> serverConnection;
static const WORD kUserPort = 27901;
static const WORD kServerPort = 27902;
static const WORD kClosedPort = 27903;

// The echo: user messages come back unchanged, except "bye", which makes the server drop the user.
static void __stdcall OnRecvFromUser(DWORD index, char* message, DWORD length)
{
	++userMessages;
	if (length == 3 && memcmp(message, "bye", 3) == 0)
		network->CompulsiveDisconnectUser(index);
	else
		network->SendToUser(index, message, length, 0);
}
static void __stdcall OnRecvFromServer(DWORD index, char* message, DWORD length)
{
	++serverMessages;
	if (length == 4 && memcmp(message, "ping", 4) == 0)
		network->SendToServer(index, (char*)"pong", 4, 0);
}
static void __stdcall OnAcceptUser(DWORD) { ++usersAccepted; }
static void __stdcall OnAcceptServer(DWORD) { ++serversAccepted; }
static void __stdcall OnDisconnectUser(DWORD) { ++usersDisconnected; }
static void __stdcall OnDisconnectServer(DWORD) { ++serversDisconnected; }
static void __stdcall OnTimer(DWORD) { ++timerTicks; }
static void __stdcall OnConnectSuccess(DWORD index, void*) { serverConnection = index; ++connectSuccesses; }
static void __stdcall OnConnectFail(void*) { ++connectFailures; }

static bool WaitFor(const std::atomic<int>& value, int wanted, DWORD milliseconds = 5000)
{
	const DWORD start = GetTickCount();
	while (value.load() < wanted)
	{
		if (GetTickCount() - start > milliseconds)
			return false;
		Sleep(10);
	}
	return true;
}

static SOCKET Connect(WORD port)
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
	sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_port = htons(port);
	address.sin_addr.s_addr = inet_addr("127.0.0.1");
	if (connect(s, (sockaddr*)&address, sizeof(address)) != 0)
	{
		close(s);
		return INVALID_SOCKET;
	}
	timeval timeout = { 10, 0 };
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
	return s;
}

static std::string Frame(const std::string& payload)
{
	std::string frame(2, '\0');
	frame[0] = char(payload.size() & 0xFF);
	frame[1] = char(payload.size() >> 8);
	return frame + payload;
}

static bool SendAll(SOCKET s, const std::string& bytes)
{
	size_t sent = 0;
	while (sent < bytes.size())
	{
		const ssize_t count = send(s, bytes.data() + sent, bytes.size() - sent, MSG_NOSIGNAL);
		if (count <= 0)
			return false;
		sent += size_t(count);
	}
	return true;
}

static bool ReceiveAll(SOCKET s, std::string* bytes, size_t length)
{
	bytes->resize(length);
	size_t received = 0;
	while (received < length)
	{
		const ssize_t count = recv(s, &(*bytes)[received], length - received, 0);
		if (count <= 0)
			return false;
		received += size_t(count);
	}
	return true;
}

static bool ReceiveMessage(SOCKET s, std::string* payload)
{
	std::string header;
	if (!ReceiveAll(s, &header, 2))
		return false;
	const size_t length = size_t((unsigned char)header[0]) | (size_t((unsigned char)header[1]) << 8);
	return ReceiveAll(s, payload, length);
}

static std::string Payload(int client, int message, size_t length)
{
	std::string payload(length, '\0');
	for (size_t i = 0; i < length; ++i)
		payload[i] = char('a' + (client * 7 + message * 3 + int(i)) % 26);
	return payload;
}

// One client: sends messages of varied sizes, some written a byte at a time, and checks that each
// comes back whole and in order.
static bool RunClient(int client, int messages)
{
	SOCKET s = Connect(kUserPort);
	if (s == INVALID_SOCKET)
		return false;

	bool ok = true;
	for (int m = 0; m < messages && ok; ++m)
	{
		const std::string payload = Payload(client, m, size_t(1 + (client * 31 + m * 17) % 900));
		const std::string frame = Frame(payload);
		if (m % 10 == 3)
		{
			for (char c : frame)
				ok = ok && SendAll(s, std::string(1, c));
		}
		else
			ok = SendAll(s, frame);

		std::string echoed;
		ok = ok && ReceiveMessage(s, &echoed) && echoed == payload;
	}
	close(s);
	return ok;
}

int main()
{
	CHECK(SUCCEEDED(Create4DyuchiNET(IID_4DyuchiNET, (void**)&network)) && network);
	if (!network)
		return 1;

	CUSTOM_EVENT events[] = { { 100, OnTimer } };
	DESC_NETWORK desc = {};
	desc.OnAcceptServer = OnAcceptServer;
	desc.OnDisconnectServer = OnDisconnectServer;
	desc.OnAcceptUser = OnAcceptUser;
	desc.OnDisconnectUser = OnDisconnectUser;
	desc.OnRecvFromServerTCP = OnRecvFromServer;
	desc.OnRecvFromUserTCP = OnRecvFromUser;
	desc.dwCustomDefineEventNum = 1;
	desc.pEvent = events;
	desc.dwMainMsgQueMaxBufferSize = 2048000;
	desc.dwMaxServerNum = 10;
	desc.dwMaxUserNum = 100;
	desc.dwServerBufferSizePerConnection = 256000;
	desc.dwServerMaxTransferSize = 65535;
	desc.dwUserBufferSizePerConnection = 128000;
	desc.dwUserMaxTransferSize = 65535;
	desc.dwConnectNumAtSameTime = 100;
	CHECK(network->CreateNetwork(&desc, 0, 0, NULL));
	CHECK(network->StartServerWithUserSide((char*)"127.0.0.1", kUserPort));
	CHECK(network->StartServerWithServerSide((char*)"127.0.0.1", kServerPort));

	// A timer event every 100 ms
	CHECK(WaitFor(timerTicks, 5, 3000));

	// One client, one message
	{
		SOCKET s = Connect(kUserPort);
		CHECK(s != INVALID_SOCKET && WaitFor(usersAccepted, 1));
		std::string echoed;
		CHECK(SendAll(s, Frame("hello")) && ReceiveMessage(s, &echoed) && echoed == "hello");

		// Several messages in one write, and one split across writes
		CHECK(SendAll(s, Frame("one") + Frame("two") + Frame("three").substr(0, 4)));
		CHECK(SendAll(s, Frame("three").substr(4)));
		std::string one, two, three;
		CHECK(ReceiveMessage(s, &one) && ReceiveMessage(s, &two) && ReceiveMessage(s, &three));
		CHECK(one == "one" && two == "two" && three == "three");

		// A large message, sent back in more than one piece
		const std::string large = Payload(1, 1, 60000);
		std::string echoedLarge;
		CHECK(SendAll(s, Frame(large)) && ReceiveMessage(s, &echoedLarge) && echoedLarge == large);

		// The client hangs up: the server sees the disconnect
		close(s);
		CHECK(WaitFor(usersDisconnected, 1));
	}

	// The server drops a client: the client sees the connection close
	{
		SOCKET s = Connect(kUserPort);
		std::string none;
		CHECK(s != INVALID_SOCKET && SendAll(s, Frame("bye")));
		CHECK(!ReceiveMessage(s, &none));
		CHECK(WaitFor(usersDisconnected, 2));
		close(s);
	}

	// Many clients at once
	{
		const int clients = 20;
		const int messages = 100;
		const int messagesBefore = userMessages;
		std::atomic<int> passed(0);
		std::vector<std::thread> threads;
		for (int c = 0; c < clients; ++c)
			threads.emplace_back([c, &passed] { if (RunClient(c, messages)) ++passed; });
		for (std::thread& t : threads)
			t.join();
		CHECK(passed == clients);
		CHECK(userMessages - messagesBefore == clients * messages);
		CHECK(WaitFor(usersDisconnected, 2 + clients));
		// The network counts a connection gone after its disconnect callback returns, so wait.
		const DWORD start = GetTickCount();
		while (network->GetConnectedUserNum() != 0 && GetTickCount() - start < 5000)
			Sleep(10);
		CHECK(network->GetConnectedUserNum() == 0);
	}

	// A server-side connection to ourselves, then one to a closed port
	{
		CHECK(network->ConnectToServerWithServerSide((char*)"127.0.0.1", kServerPort, OnConnectSuccess, OnConnectFail, NULL));
		CHECK(WaitFor(connectSuccesses, 1) && WaitFor(serversAccepted, 1));
		CHECK(network->GetConnectedServerNum() == 2);	// both ends are ours
		CHECK(network->SendToServer(serverConnection, (char*)"ping", 4, 0));
		CHECK(WaitFor(serverMessages, 2));	// the ping, and the pong that answers it

		CHECK(network->ConnectToServerWithServerSide((char*)"127.0.0.1", kClosedPort, OnConnectSuccess, OnConnectFail, NULL));
		CHECK(WaitFor(connectFailures, 1));

		network->CompulsiveDisconnectServer(serverConnection);
		CHECK(WaitFor(serversDisconnected, 2));
	}

	printf("%s\n", failures ? "FAILED" : "all passed");
	fflush(stdout);
	// Exit without releasing the network: the servers never shut it down cleanly either.
	_exit(failures ? 1 : 0);
}
