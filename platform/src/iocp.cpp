// Completion ports and overlapped socket I/O, on epoll on Linux (the servers, #12) and kqueue on
// macOS (the client, #87).
//
// 4DyuchiNET and the client's BaseNetwork do their socket I/O through a Windows I/O completion
// port: they start a receive or a send with WSARecv or WSASend, and worker threads pick up the
// results with GetQueuedCompletionStatus. This file gives those calls the same behaviour:
//
// - A completion port is a queue of completions, with a lock and a condition variable.
// - CreateIoCompletionPort(socket, ...) makes the socket non-blocking and adds it to one epoll or
//   kqueue instance (the poller), watched by one I/O thread for the whole process.
// - WSARecv and WSASend try the operation at once. If it can't finish yet, it stays pending, and
//   the I/O thread finishes it when the poller says the socket is ready. Either way, one
//   completion goes to the port, as on Windows.
// - closesocket aborts the operations still pending on a socket.
//
// epoll and kqueue are used the same way: edge-triggered (EPOLLET; EV_CLEAR), for reading and
// writing at once, so the poller reports a socket only when it becomes ready again.
//
// The socket table and every socket's operations share one lock, held across the system calls.
// That keeps an operation from being started, finished and aborted at the same time, and the
// servers' traffic is light enough for it.
#include <windows.h>
#include <winsock2.h>
#include <mstcpip.h>
#include "objects.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>
#include <errno.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#ifdef __APPLE__
#include <sys/event.h>
#else
#include <sys/epoll.h>
#endif
#include <sys/socket.h>
#include <sys/uio.h>
#include <unistd.h>

#ifndef MSG_NOSIGNAL
// Older macOS SDKs have no MSG_NOSIGNAL; CreateIoCompletionPort sets SO_NOSIGPIPE as well.
#define MSG_NOSIGNAL 0
#endif

namespace
{
	struct Completion
	{
		DWORD bytes;
		ULONG_PTR key;
		LPOVERLAPPED overlapped;
		DWORD error;	// 0, or what GetLastError gives after GetQueuedCompletionStatus fails
	};

	struct Port : luna_platform::Object
	{
		std::mutex lock;
		std::condition_variable ready;
		std::deque<Completion> queue;

		bool IsSignaled() const override { return false; }

		void Post(const Completion& completion)
		{
			std::lock_guard<std::mutex> hold(lock);
			queue.push_back(completion);
			ready.notify_one();
		}
	};

	struct Operation
	{
		bool pending = false;
		LPOVERLAPPED overlapped = nullptr;
		std::vector<iovec> buffers;	// what is left to receive into or send from
		DWORD done = 0;				// bytes sent so far
	};

	struct Socket
	{
		Port* port;	// a port outlives the sockets attached to it
		ULONG_PTR key;
		Operation read;
		Operation write;
	};

	std::mutex lock;
	std::unordered_map<int, Socket> sockets;
	int poller = -1;

	void Complete(Socket& socket, Operation& operation, DWORD bytes, DWORD error)
	{
		operation.pending = false;
		operation.buffers.clear();
		socket.port->Post(Completion{ bytes, socket.key, operation.overlapped, error });
	}

	std::vector<iovec> ToIovecs(LPWSABUF buffers, DWORD count)
	{
		std::vector<iovec> result;
		for (DWORD i = 0; i < count; ++i)
		{
			if (buffers[i].len)
				result.push_back(iovec{ buffers[i].buf, buffers[i].len });
		}
		return result;
	}

	bool WouldBlock(int error)
	{
		return error == EAGAIN || error == EWOULDBLOCK;
	}

	// One read attempt: returns the bytes read (0: the peer closed), or -1 with errno.
	ssize_t Read(int fd, Operation& operation)
	{
		for (;;)
		{
			const ssize_t count = readv(fd, operation.buffers.data(), int(operation.buffers.size()));
			if (count >= 0 || errno != EINTR)
				return count;
		}
	}

	// Sends as much as the socket takes. Returns 1 when all is sent, 0 when the rest must wait,
	// and -1 with errno on an error.
	int Write(int fd, Operation& operation)
	{
		while (!operation.buffers.empty())
		{
			msghdr message = {};
			message.msg_iov = operation.buffers.data();
			message.msg_iovlen = operation.buffers.size();
			const ssize_t count = sendmsg(fd, &message, MSG_NOSIGNAL);
			if (count < 0)
			{
				if (errno == EINTR)
					continue;
				return WouldBlock(errno) ? 0 : -1;
			}

			operation.done += DWORD(count);
			size_t left = size_t(count);
			size_t first = 0;
			while (first < operation.buffers.size() && left >= operation.buffers[first].iov_len)
				left -= operation.buffers[first++].iov_len;
			operation.buffers.erase(operation.buffers.begin(), operation.buffers.begin() + first);
			if (left)
			{
				operation.buffers[0].iov_base = (char*)operation.buffers[0].iov_base + left;
				operation.buffers[0].iov_len -= left;
			}
		}
		return 1;
	}

	// Finishes what can be finished of a socket's pending operations (with the lock held).
	void Advance(int fd, Socket& socket)
	{
		if (socket.read.pending)
		{
			const ssize_t count = Read(fd, socket.read);
			if (count >= 0)
				Complete(socket, socket.read, DWORD(count), 0);
			else if (!WouldBlock(errno))
				Complete(socket, socket.read, 0, ERROR_NETNAME_DELETED);
		}
		if (socket.write.pending)
		{
			const int result = Write(fd, socket.write);
			if (result > 0)
				Complete(socket, socket.write, socket.write.done, 0);
			else if (result < 0)
				Complete(socket, socket.write, 0, ERROR_NETNAME_DELETED);
		}
	}

#ifdef __APPLE__
	typedef struct kevent PollEvent;

	int Wait(PollEvent* events, int size)
	{
		return kevent(poller, NULL, 0, events, size, NULL);
	}

	int EventSocket(const PollEvent& event)
	{
		return int(event.ident);
	}

	int CreatePoller()
	{
		const int created = kqueue();
		if (created >= 0)
			fcntl(created, F_SETFD, FD_CLOEXEC);
		return created;
	}

	bool Watch(int fd)
	{
		struct kevent changes[2];
		EV_SET(&changes[0], fd, EVFILT_READ, EV_ADD | EV_CLEAR, 0, 0, NULL);
		EV_SET(&changes[1], fd, EVFILT_WRITE, EV_ADD | EV_CLEAR, 0, 0, NULL);
		return kevent(poller, changes, 2, NULL, 0, NULL) == 0;
	}

	void Unwatch(int fd)
	{
		struct kevent changes[2];
		EV_SET(&changes[0], fd, EVFILT_READ, EV_DELETE, 0, 0, NULL);
		EV_SET(&changes[1], fd, EVFILT_WRITE, EV_DELETE, 0, 0, NULL);
		kevent(poller, changes, 2, NULL, 0, NULL);
	}
#else
	typedef epoll_event PollEvent;

	int Wait(PollEvent* events, int size)
	{
		return epoll_wait(poller, events, size, -1);
	}

	int EventSocket(const PollEvent& event)
	{
		return event.data.fd;
	}

	int CreatePoller()
	{
		return epoll_create1(EPOLL_CLOEXEC);
	}

	bool Watch(int fd)
	{
		epoll_event event = {};
		event.events = EPOLLIN | EPOLLOUT | EPOLLRDHUP | EPOLLET;
		event.data.fd = fd;
		return epoll_ctl(poller, EPOLL_CTL_ADD, fd, &event) == 0;
	}

	void Unwatch(int fd)
	{
		epoll_ctl(poller, EPOLL_CTL_DEL, fd, NULL);
	}
#endif

	void WatchSockets()
	{
		PollEvent events[64];
		for (;;)
		{
			const int count = Wait(events, 64);
			if (count < 0)
			{
				if (errno == EINTR)
					continue;
				return;
			}

			std::lock_guard<std::mutex> hold(lock);
			for (int i = 0; i < count; ++i)
			{
				// A socket closed since the event, or a new one with the same descriptor, is
				// harmless: its operations are only tried, and wait again if they can't finish.
				// kqueue reports reading and writing as two events; each tries both.
				const auto socket = sockets.find(EventSocket(events[i]));
				if (socket != sockets.end())
					Advance(socket->first, socket->second);
			}
		}
	}

	bool StartWatching()
	{
		static std::once_flag once;
		std::call_once(once, []
		{
			poller = CreatePoller();
			if (poller >= 0)
				std::thread(WatchSockets).detach();
		});
		return poller >= 0;
	}

	void SetCloseOnExec(int fd)
	{
		const int flags = fcntl(fd, F_GETFD);
		if (flags >= 0)
			fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
	}

	Port* ToPort(HANDLE handle)
	{
		return dynamic_cast<Port*>(luna_platform::FindHandle(handle));
	}
}

HANDLE CreateIoCompletionPort(HANDLE file, HANDLE existing, ULONG_PTR key, DWORD)
{
	if (file == INVALID_HANDLE_VALUE)
	{
		if (existing)
		{
			SetLastError(ERROR_INVALID_PARAMETER);
			return NULL;
		}
		return luna_platform::OpenHandle(new Port);
	}

	// Attach a socket to a port.
	Port* const port = ToPort(existing);
	const int fd = int(intptr_t(file));
	if (!port || fd < 0 || !StartWatching())
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return NULL;
	}

	const int flags = fcntl(fd, F_GETFL);
	if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
		return NULL;
#ifdef __APPLE__
	// A send to a socket the peer has closed fails with EPIPE, instead of raising SIGPIPE.
	const int on = 1;
	setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif

	std::lock_guard<std::mutex> hold(lock);
	if (sockets.count(fd))
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return NULL;
	}
	Socket& socket = sockets[fd];
	socket.port = port;
	socket.key = key;

	// Edge-triggered: an operation is always tried when it starts, so only readiness that comes
	// after a try that had to wait matters.
	if (!Watch(fd))
	{
		sockets.erase(fd);
		return NULL;
	}
	return existing;
}

BOOL GetQueuedCompletionStatus(HANDLE handle, LPDWORD bytes, PULONG_PTR key, LPOVERLAPPED* overlapped, DWORD milliseconds)
{
	Port* const port = ToPort(handle);
	if (!port)
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return FALSE;
	}

	std::unique_lock<std::mutex> held(port->lock);
	const auto any = [port] { return !port->queue.empty(); };
	if (milliseconds == INFINITE)
		port->ready.wait(held, any);
	else if (!port->ready.wait_for(held, std::chrono::milliseconds(milliseconds), any))
	{
		*overlapped = NULL;
		SetLastError(WAIT_TIMEOUT);
		return FALSE;
	}

	const Completion completion = port->queue.front();
	port->queue.pop_front();
	held.unlock();

	*bytes = completion.bytes;
	*key = completion.key;
	*overlapped = completion.overlapped;
	SetLastError(completion.error);
	return completion.error == 0;
}

BOOL PostQueuedCompletionStatus(HANDLE handle, DWORD bytes, ULONG_PTR key, LPOVERLAPPED overlapped)
{
	Port* const port = ToPort(handle);
	if (!port)
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	port->Post(Completion{ bytes, key, overlapped, 0 });
	return TRUE;
}

int WSARecv(SOCKET s, LPWSABUF buffers, DWORD count, LPDWORD bytes, LPDWORD flags,
	LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE routine)
{
	std::lock_guard<std::mutex> hold(lock);
	const auto found = sockets.find(s);
	if (!overlapped || routine || found == sockets.end() || found->second.read.pending)
	{
		WSASetLastError(WSAEINVAL);
		return SOCKET_ERROR;
	}

	Socket& socket = found->second;
	socket.read.overlapped = overlapped;
	socket.read.buffers = ToIovecs(buffers, count);
	if (flags)
		*flags = 0;

	const ssize_t received = Read(s, socket.read);
	if (received >= 0)
	{
		if (bytes)
			*bytes = DWORD(received);
		Complete(socket, socket.read, DWORD(received), 0);
		return 0;
	}
	if (WouldBlock(errno))
	{
		socket.read.pending = true;
		WSASetLastError(WSA_IO_PENDING);
		return SOCKET_ERROR;
	}
	socket.read.buffers.clear();
	return SOCKET_ERROR;	// errno says why; nothing is queued
}

int WSASend(SOCKET s, LPWSABUF buffers, DWORD count, LPDWORD bytes, DWORD,
	LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE routine)
{
	std::lock_guard<std::mutex> hold(lock);
	const auto found = sockets.find(s);
	if (!overlapped || routine || found == sockets.end() || found->second.write.pending)
	{
		WSASetLastError(WSAEINVAL);
		return SOCKET_ERROR;
	}

	Socket& socket = found->second;
	socket.write.overlapped = overlapped;
	socket.write.buffers = ToIovecs(buffers, count);
	socket.write.done = 0;

	const int result = Write(s, socket.write);
	if (result > 0)
	{
		if (bytes)
			*bytes = socket.write.done;
		Complete(socket, socket.write, socket.write.done, 0);
		return 0;
	}
	if (result == 0)
	{
		socket.write.pending = true;
		WSASetLastError(WSA_IO_PENDING);
		return SOCKET_ERROR;
	}
	socket.write.buffers.clear();
	return SOCKET_ERROR;	// errno says why; nothing is queued
}

int closesocket(SOCKET s)
{
	{
		std::lock_guard<std::mutex> hold(lock);
		const auto found = sockets.find(s);
		if (found != sockets.end())
		{
			Socket& socket = found->second;
			if (socket.read.pending)
				Complete(socket, socket.read, 0, ERROR_OPERATION_ABORTED);
			if (socket.write.pending)
				Complete(socket, socket.write, 0, ERROR_OPERATION_ABORTED);
			Unwatch(s);
			sockets.erase(found);
		}
	}

	// shutdown wakes a thread blocked in accept() or recv() on the socket, as closing it does
	// on Windows; close alone wouldn't.
	shutdown(s, SHUT_RDWR);
	return close(s);
}

SOCKET WSASocketA(int family, int type, int protocol, LPWSAPROTOCOL_INFOA, GROUP, DWORD)
{
#ifdef __APPLE__
	const SOCKET created = socket(family, type, protocol);	// no SOCK_CLOEXEC
	if (created != INVALID_SOCKET)
		SetCloseOnExec(created);
	return created;
#else
	return socket(family, type | SOCK_CLOEXEC, protocol);
#endif
}

SOCKET WSAAccept(SOCKET s, struct sockaddr* address, int* length, LPCONDITIONPROC condition, DWORD_PTR)
{
	if (condition)
	{
		WSASetLastError(WSAEINVAL);
		return INVALID_SOCKET;
	}
	for (;;)
	{
		socklen_t size = length ? socklen_t(*length) : 0;
#ifdef __APPLE__
		const SOCKET accepted = ::accept(s, address, length ? &size : NULL);	// no accept4
		if (accepted != INVALID_SOCKET)
			SetCloseOnExec(accepted);
#else
		const SOCKET accepted = accept4(s, address, length ? &size : NULL, SOCK_CLOEXEC);
#endif
		if (accepted == INVALID_SOCKET && errno == EINTR)
			continue;
		if (length)
			*length = int(size);
		return accepted;
	}
}

int WSAIoctl(SOCKET s, DWORD code, void* in, DWORD inSize, void*, DWORD, LPDWORD bytesReturned,
	LPWSAOVERLAPPED, LPWSAOVERLAPPED_COMPLETION_ROUTINE)
{
	if (code != SIO_KEEPALIVE_VALS || !in || inSize < sizeof(tcp_keepalive))
	{
		WSASetLastError(WSAEINVAL);
		return SOCKET_ERROR;
	}

	const tcp_keepalive* const settings = (const tcp_keepalive*)in;
	const int on = settings->onoff ? 1 : 0;
#ifdef __APPLE__
	const int idleOption = TCP_KEEPALIVE;	// macOS's name for it
#else
	const int idleOption = TCP_KEEPIDLE;
#endif
	// Linux and macOS count in whole seconds, Windows in milliseconds.
	const int idle = int(max(1u, unsigned((settings->keepalivetime + 999) / 1000)));
	const int interval = int(max(1u, unsigned((settings->keepaliveinterval + 999) / 1000)));
	if (setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, &on, sizeof(on)) < 0
		|| (on && setsockopt(s, IPPROTO_TCP, idleOption, &idle, sizeof(idle)) < 0)
		|| (on && setsockopt(s, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval)) < 0))
		return SOCKET_ERROR;
	if (bytesReturned)
		*bytesReturned = 0;
	return 0;
}
