// ConsoleTerminal.cpp: the server console in a terminal, for the Linux build (#12). See Console.h;
// Console.cpp is the Windows window.
//
// Log lines go to standard output. Each line typed on standard input is a command, as typed in
// the window's command box; "menu" lists the window's menu items and "menu N" runs one; "exit"
// closes the server, as the window's File > Exit does. SIGINT and SIGTERM (Ctrl+C, docker stop)
// close it too. With no input (a service, or a container without -i), only signals do.
//
// Closing works as on Windows: WM_CLOSE reaches WaitMessage(), which returns, and the server
// shuts down. The servers post WM_CLOSE themselves to quit (see GetActiveWindow in windows.h).

// The C++ library headers come first: CommonDefine.h, which StdAfx.h includes, defines abs()
// as a macro.
#include <string>
#include <thread>
#include <vector>
#include "StdAfx.h"
#include "Console.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <unistd.h>

CConsole g_Console;

namespace
{
	const char* const kLogDirectory = "./Log";
	const char* const kLogFileName = "./Log/ConsoleLog.txt";
	const size_t kMessageSize = 1024;
	const size_t kCommandSize = 256;	// the window's command box held this much
	const UINT kCommandMessage = WM_USER + 100;	// lParam: a line from new[], freed by WaitMessage

	int signalPipe[2] = { -1, -1 };

	void OnSignal(int)
	{
		const char byte = 0;
		const ssize_t written = write(signalPipe[1], &byte, 1);
		(void)written;
	}

	void Format(char* buffer, size_t size, const char* format, va_list arguments)
	{
		vsnprintf(buffer, size, format, arguments);
		buffer[size - 1] = 0;
	}

	void PostCommand(const std::string& line)
	{
		char* const command = new char[kCommandSize];
		strncpy(command, line.c_str(), kCommandSize - 1);
		command[kCommandSize - 1] = 0;
		PostMessageA(GetActiveWindow(), kCommandMessage, 0, LPARAM(command));
	}

	// Reads commands from standard input and signals from the pipe, until the process ends.
	void ReadInput()
	{
		bool inputOpen = true;
		std::string line;

		for(;;)
		{
			pollfd sources[2] = {};
			sources[0].fd = signalPipe[0];
			sources[0].events = POLLIN;
			sources[1].fd = inputOpen ? STDIN_FILENO : -1;
			sources[1].events = POLLIN;

			if(poll(sources, 2, -1) < 0)
			{
				if(EINTR == errno)
				{
					continue;
				}
				return;
			}

			if(sources[0].revents & POLLIN)
			{
				char bytes[16];
				const ssize_t count = read(signalPipe[0], bytes, sizeof(bytes));
				(void)count;
				printf("Closing the server\n");
				fflush(stdout);
				PostMessageA(GetActiveWindow(), WM_CLOSE, 0, 0);
			}

			if(sources[1].revents & (POLLIN | POLLHUP | POLLERR))
			{
				char bytes[512];
				const ssize_t count = read(STDIN_FILENO, bytes, sizeof(bytes));

				if(count <= 0)
				{
					inputOpen = false;
					continue;
				}

				for(ssize_t i = 0; i < count; ++i)
				{
					if('\n' == bytes[i])
					{
						if(!line.empty() && '\r' == line[line.size() - 1])
						{
							line.erase(line.size() - 1);
						}
						if(!line.empty())
						{
							PostCommand(line);
						}
						line.clear();
					}
					else
					{
						line += bytes[i];
					}
				}
			}
		}
	}
}

struct ConsoleState
{
	cbRetrnFunc command;
	std::vector<MENU_CUSTOM_INFO> menu;

	CRITICAL_SECTION lock;
	FILE* logFile;

	ConsoleState() : command(0), logFile(0)
	{
		InitializeCriticalSection(&lock);
	}
};

CConsole::CConsole() : m_pState(new ConsoleState)
{
}

// As in Console.cpp: other threads may still log while static objects are destroyed, so the
// state is never freed.
CConsole::~CConsole()
{
}

BOOL CConsole::Init(int MaxButton,MENU_CUSTOM_INFO* pMenuInfo,void (*CommandFunc)(char* szCommand))
{
	ConsoleState& state = *m_pState;
	state.command = CommandFunc;
	state.menu.assign(pMenuInfo, pMenuInfo + (pMenuInfo ? MaxButton : 0));

	// Once only: the reader thread lasts until the process ends.
	if(signalPipe[0] < 0)
	{
		if(0 != pipe2(signalPipe, O_CLOEXEC))
		{
			return FALSE;
		}

		struct sigaction action = {};
		action.sa_handler = OnSignal;
		sigemptyset(&action.sa_mask);
		action.sa_flags = SA_RESTART;
		sigaction(SIGINT, &action, 0);
		sigaction(SIGTERM, &action, 0);
		// A closed peer must not end the process; send() reports it instead.
		signal(SIGPIPE, SIG_IGN);

		std::thread(ReadInput).detach();
	}

	printf("Type a command, \"menu\" for the menu, or \"exit\" to close the server.\n");
	fflush(stdout);
	return TRUE;
}

void CConsole::Release()
{
	ConsoleState& state = *m_pState;

	EnterCriticalSection(&state.lock);
	if(state.logFile)
	{
		fclose(state.logFile);
		state.logFile = 0;
	}
	LeaveCriticalSection(&state.lock);
}

void CConsole::WaitMessage()
{
	ConsoleState& state = *m_pState;
	MSG message;

	while(GetMessageA(&message, 0, 0, 0))
	{
		if(WM_CLOSE == message.message)
		{
			break;
		}
		else if(kCommandMessage != message.message)
		{
			continue;
		}

		char* const command = (char*)message.lParam;

		if(0 == strcmp(command, "exit"))
		{
			delete[] command;
			break;
		}
		else if(0 == strcmp(command, "menu"))
		{
			for(size_t i = 0; i < state.menu.size(); ++i)
			{
				printf("menu %u: %s\n", unsigned(i + 1), state.menu[i].szMenuName);
			}
			fflush(stdout);
		}
		else if(0 == strncmp(command, "menu ", 5))
		{
			const size_t item = size_t(atoi(command + 5));

			if(item >= 1 && item <= state.menu.size() && state.menu[item - 1].cbMenuCommand)
			{
				state.menu[item - 1].cbMenuCommand();
			}
			else
			{
				printf("No menu item %s\n", command + 5);
				fflush(stdout);
			}
		}
		else if(state.command)
		{
			state.command(command);
		}

		delete[] command;
	}
}

void CConsole::Log(int LogType,int MsgLevel,char* LogMsg,...)
{
	char buffer[kMessageSize];

	va_list vl;
	va_start(vl, LogMsg);
	Format(buffer, sizeof(buffer), LogMsg, vl);
	va_end(vl);

	switch(LogType)
	{
	case eLogDisplay:
		{
			ConsoleState& state = *m_pState;
			SYSTEMTIME time;
			GetLocalTime(&time);

			EnterCriticalSection(&state.lock);
			if(0 == state.logFile)
			{
				CreateDirectoryA(kLogDirectory, 0);
				state.logFile = fopen(kLogFileName, "a");
			}
			if(state.logFile)
			{
				fprintf(
					state.logFile,
					"%04d-%02d-%02d %02d:%02d:%02d %s\n",
					time.wYear, time.wMonth, time.wDay,
					time.wHour, time.wMinute, time.wSecond,
					buffer);
				fflush(state.logFile);
			}
			LeaveCriticalSection(&state.lock);
			break;
		}
	case eLogFile:
		break;
	default:
		MessageBox(NULL,"Not Defined LogType",0,0);
	}
}

void CConsole::LOG(int MsgLevel,char* LogMsg,...)
{
	char buffer[kMessageSize];

	va_list vl;
	va_start(vl, LogMsg);
	Format(buffer, sizeof(buffer), LogMsg, vl);
	va_end(vl);

	SYSTEMTIME time;
	GetLocalTime(&time);

	ConsoleState& state = *m_pState;
	EnterCriticalSection(&state.lock);
	printf("%02d:%02d:%02d %s\n", time.wHour, time.wMinute, time.wSecond, buffer);
	fflush(stdout);
	LeaveCriticalSection(&state.lock);
}
