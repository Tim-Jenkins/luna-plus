// conio.h for the Linux server build (#12): the console calls the servers use.
#pragma once
#include <stdio.h>

// cprintf writes to the console; on Linux that is the terminal.
#define cprintf printf
#define _cprintf printf
