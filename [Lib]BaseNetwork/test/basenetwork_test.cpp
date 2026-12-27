// Checks [Lib]BaseNetwork end to end through its interface, as the client uses it (#87): the
// network connected to itself and to plain TCP sockets, with its events taken by polling
// SocketEventProc, as the client's main loop does. Prints each check and exits non-zero if any
// fails.
//
// Messages on the wire are a 2-byte little-endian length, then the bytes. The callbacks run on
// this thread, inside SocketEventProc.
#include <windows.h>
#include <winsock2.h>
#include "../BaseNetworkInterface.h"
#include <signal.h>
#include <string>
#include <vector>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0	// macOS: SIGPIPE is ignored instead (main)
#endif

static int failures;

#define CHECK(expression) \
	do { \
		const bool ok = (expression); \
		printf("%s %s\n", ok ? "ok  " : "FAIL", #expression); \
		if (!ok) ++failures; \
	} while (0)

static const WORD kNetworkPort = 27911;	// the network's own server
static const WORD kPlainPort = 27912;	// a plain listening socket
static const WORD kClosedPort = 27913;	// nothing listens here

static ISC_BaseNetwork* network;

struct Message
{
	DWORD index;
	std::string bytes;
};
static std::vector<Message> received;
static std::vector<DWORD> connected, disconnected;
static DWORD echoIndex;	// messages arriving on this connection go back where they came from

static void OnRecv(DWORD index, char* message, DWORD length)
{
	received.push_back(Message{ index, std::string(message, length) });
	// The send buffer may be full for a moment; the I/O thread empties it.
	const DWORD start = GetTickCount();
	while (index == echoIndex && !network->Send(index, message, length) && GetTickCount() - start < 5000)
		Sleep(1);
}
static void OnConnect(DWORD index) { connected.push_back(index); }
static void OnDisconnect(DWORD index) { disconnected.push_back(index); }

template <typename Condition>
static bool PollUntil(Condition condition, DWORD milliseconds = 5000)
{
	const DWORD start = GetTickCount();
	for (;;)
	{
		network->SocketEventProc();
		if (condition())
			return true;
		if (GetTickCount() - start > milliseconds)
			return false;
		Sleep(2);
	}
}

// Polls for a while, as frames go by with nothing expected.
static void PollFor(DWORD milliseconds)
{
	PollUntil([] { return false; }, milliseconds);
}

static bool Contains(const std::vector<DWORD>& list, DWORD value)
{
	for (DWORD item : list)
	{
		if (item == value)
			return true;
	}
	return false;
}

static std::vector<std::string> MessagesOn(DWORD index)
{
	std::vector<std::string> result;
	for (const Message& message : received)
	{
		if (message.index == index)
			result.push_back(message.bytes);
	}
	return result;
}

static std::string Payload(int seed, size_t length)
{
	std::string payload(length, '\0');
	for (size_t i = 0; i < length; ++i)
		payload[i] = char('a' + (seed * 7 + int(i) * 3) % 26);
	return payload;
}

static std::string Frame(const std::string& payload)
{
	std::string frame(2, '\0');
	frame[0] = char(payload.size() & 0xFF);
	frame[1] = char(payload.size() >> 8);
	return frame + payload;
}

// Sends a message, waiting while the network's send buffer is full.
static bool Send(DWORD index, const std::string& payload)
{
	const DWORD start = GetTickCount();
	while (!network->Send(index, (char*)payload.data(), DWORD(payload.size())))
	{
		if (GetTickCount() - start > 5000)
			return false;
		network->SocketEventProc();
		Sleep(1);
	}
	return true;
}

static DWORD Connect(WORD port)
{
	char ip[] = "127.0.0.1";
	return network->ConnectToServer(ip, port);
}

// Plain sockets, blocking, with a timeout on receiving.
static SOCKET PlainConnect(WORD port)
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
	sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_port = htons(port);
	address.sin_addr.s_addr = inet_addr("127.0.0.1");
	if (connect(s, (sockaddr*)&address, sizeof(address)) != 0)
	{
		closesocket(s);
		return INVALID_SOCKET;
	}
	timeval timeout = { 10, 0 };
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
	return s;
}

static SOCKET PlainListen(WORD port)
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
	int on = 1;
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
	sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_port = htons(port);
	address.sin_addr.s_addr = inet_addr("127.0.0.1");
	if (bind(s, (sockaddr*)&address, sizeof(address)) != 0 || listen(s, 8) != 0)
	{
		closesocket(s);
		return INVALID_SOCKET;
	}
	return s;
}

static SOCKET PlainAccept(SOCKET listener)
{
	SOCKET s = accept(listener, (sockaddr*)NULL, (int*)NULL);
	if (s != INVALID_SOCKET)
	{
		timeval timeout = { 10, 0 };
		setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
	}
	return s;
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

// The network connected to its own server: messages of many sizes one way, echoed back the other.
static void CheckOwnServer()
{
	CHECK(network->StartServer((char*)"127.0.0.1", kNetworkPort));

	connected.clear();
	const DWORD client = Connect(kNetworkPort);
	CHECK(client != 0);
	CHECK(PollUntil([] { return connected.size() == 1; }));
	if (connected.size() != 1)
		return;
	const DWORD server = connected[0];
	CHECK(server != client);

	received.clear();
	CHECK(Send(client, "hello"));
	CHECK(PollUntil([&] { return MessagesOn(server).size() == 1; }));
	CHECK(MessagesOn(server) == std::vector<std::string>{ "hello" });

	// Many messages, small and large, more than the buffers hold at once, echoed back.
	received.clear();
	echoIndex = server;
	std::vector<std::string> sent;
	for (int i = 0; i < 300; ++i)
	{
		const size_t length = (i % 50 == 49) ? 50000 : size_t((i * 997) % 4000 + 1);
		sent.push_back(Payload(i, length));
		if (!Send(client, sent.back()))
			break;
	}
	CHECK(sent.size() == 300);
	CHECK(PollUntil([&] { return MessagesOn(client).size() >= sent.size(); }, 20000));
	CHECK(MessagesOn(server) == sent);
	CHECK(MessagesOn(client) == sent);
	echoIndex = 0;

	// The client disconnects itself (as CMHNetwork::Disconnect): both ends hear of it, once.
	disconnected.clear();
	network->CompulsiveDisconnect(client);
	CHECK(PollUntil([&] { return Contains(disconnected, client) && Contains(disconnected, server); }));
	PollFor(200);
	CHECK(disconnected.size() == 2);
	CHECK(!network->Send(client, (char*)"late", 4));
}

// Plain TCP clients of the network's server: a message written a byte at a time, two in one write,
// and the client closing.
static void CheckPlainClient()
{
	connected.clear();
	SOCKET s = PlainConnect(kNetworkPort);
	CHECK(s != INVALID_SOCKET);
	CHECK(PollUntil([] { return connected.size() == 1; }));
	if (s == INVALID_SOCKET || connected.size() != 1)
		return;
	const DWORD index = connected[0];

	received.clear();
	const std::string slow = Frame(Payload(1, 300));
	bool sentSlowly = true;
	for (size_t i = 0; i < slow.size(); ++i)
	{
		sentSlowly = sentSlowly && SendAll(s, std::string(1, slow[i]));
		if (i % 50 == 0)
			PollFor(1);
	}
	CHECK(sentSlowly);
	CHECK(SendAll(s, Frame("one") + Frame("two")));
	CHECK(PollUntil([&] { return MessagesOn(index).size() == 3; }));
	CHECK(MessagesOn(index) == (std::vector<std::string>{ Payload(1, 300), "one", "two" }));

	// And to it.
	CHECK(Send(index, "to you"));
	std::string answer;
	CHECK(ReceiveMessage(s, &answer) && answer == "to you");

	disconnected.clear();
	closesocket(s);
	CHECK(PollUntil([&] { return Contains(disconnected, index); }));
}

// The network as a client of a plain server, as the game client is of the Agent: messages both
// ways, the server going away, and connecting again.
static void CheckPlainServer()
{
	SOCKET listener = PlainListen(kPlainPort);
	CHECK(listener != INVALID_SOCKET);
	if (listener == INVALID_SOCKET)
		return;

	for (int round = 0; round < 3; ++round)
	{
		printf("round %d\n", round);
		const DWORD index = Connect(kPlainPort);
		CHECK(index != 0);
		SOCKET s = PlainAccept(listener);
		CHECK(s != INVALID_SOCKET);
		if (!index || s == INVALID_SOCKET)
			break;

		received.clear();
		CHECK(SendAll(s, Frame("welcome") + Frame(Payload(round, 20000))));
		CHECK(PollUntil([&] { return MessagesOn(index).size() == 2; }));
		CHECK(MessagesOn(index) == (std::vector<std::string>{ "welcome", Payload(round, 20000) }));

		CHECK(Send(index, "hi"));
		std::string answer;
		CHECK(ReceiveMessage(s, &answer) && answer == "hi");

		// Late completions of the last round's connection mustn't touch this one, which may have
		// the same index.
		disconnected.clear();
		PollFor(100);
		CHECK(disconnected.empty());

		// The server goes away (a restart): the network says so, once.
		closesocket(s);
		CHECK(PollUntil([&] { return Contains(disconnected, index); }));
		PollFor(100);
		CHECK(disconnected.size() == 1);
		CHECK(!network->Send(index, (char*)"late", 4));
	}
	closesocket(listener);

	CHECK(Connect(kClosedPort) == 0);
}

// Connecting and disconnecting many times: indexes are used again at once.
static void CheckManyConnections()
{
	int rounds = 0;
	for (; rounds < 50; ++rounds)
	{
		connected.clear();
		disconnected.clear();
		received.clear();
		const DWORD client = Connect(kNetworkPort);
		if (!client || !PollUntil([] { return connected.size() == 1; }))
			break;
		const DWORD server = connected[0];
		if (!Send(client, Payload(rounds, 100)) || !PollUntil([&] { return MessagesOn(server).size() == 1; }))
			break;
		if (rounds % 2)
			network->CompulsiveDisconnect(client);
		else
			network->CompulsiveDisconnect(server);
		if (!PollUntil([&] { return Contains(disconnected, client) && Contains(disconnected, server); }))
			break;
	}
	CHECK(rounds == 50);
}

int main()
{
#ifdef SIGPIPE
	signal(SIGPIPE, SIG_IGN);
#endif

	CHECK(CreateBaseNetwork(IID_SC_BASENETWORK_DLL, (void**)&network) == S_OK);
	if (!network)
		return 1;

	DESC_BASENETWORK desc = {};
	desc.ReceivedMsg = OnRecv;
	desc.OnConnect = OnConnect;
	desc.OnDisconnect = OnDisconnect;
	CHECK(network->InitNetwork(5, &desc) != 0);

	// Nothing has happened yet.
	network->SocketEventProc();
	CHECK(received.empty() && connected.empty() && disconnected.empty());

	CheckOwnServer();
	CheckPlainClient();
	CheckPlainServer();
	CheckManyConnections();

	// Closing it ends its threads.
	network->Release();
	network = NULL;
	CHECK(true);

	printf(failures ? "%d check(s) failed\n" : "all checks passed\n", failures);
	return failures ? 1 : 0;
}
