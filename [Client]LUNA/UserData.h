#pragma once

// Files the client changes while it runs (options, key settings, UI layout, screenshots, crash
// dumps, logs) live in the user's folder, %LOCALAPPDATA%\LunaPlus, not in the install folder,
// which may not be writable (Program Files) (#7). Paths are given relative to that folder, the
// way the install folder used them before, e.g. "system\\GameOption.opt".
// On macOS the folder is ~/Library/Application Support/LunaPlus, and the logs (Log\\..., debug.txt)
// go to ~/Library/Logs/LunaPlus (#89).
namespace UserData
{
	// Full path to write relativePath to; its folders are created. If %LOCALAPPDATA% can't be
	// found, relativePath is returned as it is (the install folder, as before).
	void GetWritePath(char* out, size_t outSize, const char* relativePath);

	// Full path to read relativePath from: the user's copy if there is one, otherwise the
	// install folder's (so settings saved before #7 still load until they are next saved).
	// installFolder, if given, is prefixed to that fallback; otherwise it stays relative.
	void GetReadPath(char* out, size_t outSize, const char* relativePath, const char* installFolder = 0);
}
