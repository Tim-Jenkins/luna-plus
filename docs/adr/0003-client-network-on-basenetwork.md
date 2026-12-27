# 3. The client keeps its own network library, on completion ports

Date: 2026-12-28
Status: Accepted

## Context

The client talks to the servers through `[Lib]BaseNetwork` (`Network.dll`). It did its socket I/O with overlapped Winsock calls, one event per receive and send, waited on with `WaitForMultipleObjects`, and a second thread posted a window message (`WM_SOCKEVENTMSG`) to the client when messages had arrived. The window message had to go, and the network had to build on macOS (#87).

The servers use another library, 4DyuchiNET (`INetwork.dll`), which already runs on Linux: its completion port calls come from the platform layer (`platform/src/iocp.cpp`), on epoll. Both libraries put the same bytes on the wire: a 2-byte length, then the message.

There were two ways to do it (#83):
- **BaseNetwork on the platform layer:** its I/O thread waits on a completion port instead of the events, and the client takes the queued events when it polls. The rest of the library (the connection table, the send and receive buffers, the double message queue, the interface the client calls) stays as it is.
- **The client on 4DyuchiNET:** 4DyuchiNET is a server library: about 5,700 lines, with user and server sides, timers, custom events, asynchronous connects, and a thread of its own that runs every callback. The client would need a queue between that thread and its main loop anyway, a new wrapper in place of `CMHNetwork`'s calls, and all of 4DyuchiNET's global state in the client's process.

## Decision

**The client keeps BaseNetwork, rewritten onto completion ports**, which the platform layer provides on Linux (epoll) and macOS (kqueue). It is less code: the change is BaseNetwork's I/O thread and the function that dispatches the queue, a few hundred lines, against a new wrapper and a queue for 4DyuchiNET.

- The I/O thread waits on one completion port for every connection, and commands (disconnect, accept, stop) come to it as packets on the same port.
- Events wait in the double message queue, as before. The client's main loop calls `SocketEventProc` once a frame (`CMHNetwork::Process`); it swaps the queues and calls the client's functions if anything has arrived. Nothing posts a window message, and the hidden window from #85 is gone.
- The client links `Network.dll`'s import library and calls `CreateBaseNetwork`, as the servers call `Create4DyuchiNET`, instead of loading it by name.

## Consequences

- The client and the servers keep two network libraries. Both are on completion ports, so the platform layer's port code serves both, and `network_test` and `basenetwork_test` check each on Linux and macOS.
- Network events reach the client only in its main loop. Before, the modal loops of message boxes dispatched them too, in the middle of whatever had opened the box.
- A frame that takes long (loading a map) delays the client's messages until it ends, as the window message did. While the client doesn't poll, the I/O thread keeps filling one queue (1.28 MB); what doesn't fit is dropped, as before.
- The wire format is unchanged.
