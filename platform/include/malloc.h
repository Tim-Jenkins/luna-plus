// malloc.h for the macOS build (#84). Linux has its own, which this passes on to; macOS has none,
// and declares malloc and the rest in <stdlib.h> and alloca in <alloca.h>.
#pragma once
#if __has_include_next(<malloc.h>)
#include_next <malloc.h>
#else
#include <stdlib.h>
#include <alloca.h>
#endif
