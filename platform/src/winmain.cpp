// main() for the Linux server build (#12): calls the server's WinMain as Windows would, with
// the command line after the program name.
#include <windows.h>
#include <string>

int main(int argc, char** argv)
{
	std::string commandLine;
	for (int i = 1; i < argc; ++i)
	{
		if (i > 1)
			commandLine += ' ';
		commandLine += argv[i];
	}
	return WinMain(NULL, NULL, &commandLine[0], 1);
}
