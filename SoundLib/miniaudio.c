/* miniaudio's implementation (#86), from vcpkg's miniaudio.h. Built on its own, with the
   compiler's usual settings rather than the game code's; see CMakeLists.txt, which also leaves
   out encoding (MA_NO_ENCODING): SoundLib plays files, never writes them. */
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
