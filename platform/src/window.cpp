// Window messages for the Linux server build (#12): one queue in place of the console window.
// See the notes in windows.h.
#include <windows.h>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <unistd.h>

// Any non-null value would do: there is one "window", and nothing dereferences it.
struct HWND__ {};

namespace
{
	std::mutex lock;
	std::condition_variable posted;
	std::deque<MSG> queue;
	HWND__ console;
	std::string title;	// guarded by lock
}

HWND GetActiveWindow(void)
{
	return &console;
}

BOOL PostMessageA(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	MSG entry = {};
	entry.hwnd = window;
	entry.message = message;
	entry.wParam = wParam;
	entry.lParam = lParam;
	entry.time = GetTickCount();

	std::lock_guard<std::mutex> hold(lock);
	queue.push_back(entry);
	posted.notify_one();
	return TRUE;
}

LRESULT SendMessageA(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	PostMessageA(window, message, wParam, lParam);
	return 0;
}

void PostQuitMessage(int exitCode)
{
	PostMessageA(NULL, WM_QUIT, WPARAM(exitCode), 0);
}

BOOL GetMessageA(LPMSG message, HWND, UINT, UINT)
{
	std::unique_lock<std::mutex> held(lock);
	posted.wait(held, [] { return !queue.empty(); });
	*message = queue.front();
	queue.pop_front();
	return message->message != WM_QUIT;
}

BOOL SetWindowTextA(HWND, LPCSTR text)
{
	{
		std::lock_guard<std::mutex> hold(lock);
		title = text ? text : "";
	}
	if (isatty(STDOUT_FILENO))
	{
		printf("\033]0;%s\007", text ? text : "");
		fflush(stdout);
	}
	return TRUE;
}

int GetWindowTextA(HWND, LPSTR text, int size)
{
	if (!text || size <= 0)
		return 0;
	std::lock_guard<std::mutex> hold(lock);
	const int length = int(title.copy(text, size_t(size - 1)));
	text[length] = 0;
	return length;
}
