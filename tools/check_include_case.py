#!/usr/bin/env python3
"""Check that the servers' (and the client network's) #include lines match the case of their files.

Windows ignores case in file names, so the code was written with includes such as "stdafx.h"
for StdAfx.h and "../4DyuchiNET_Common/typedef.h" for 4DYUCHINET_COMMON/typedef.h. A Linux build
(#12) needs them exact. This follows each server target's sources the way MSVC looks for an
include: the including file's folder, then the folders of the files that included it, then the
target's include directories. Windows SDK headers (windows.h, winsock2.h and so on) must be in
lowercase, as MinGW and the Linux platform headers name them.

  python3 tools/check_include_case.py          report mismatches; exit 1 if any
  python3 tools/check_include_case.py --fix    rewrite them in place

Includes it can't find (C/C++ library headers, or headers only another target has) are skipped.
"""

import argparse
import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

# Targets to check: their CMakeLists, plus the include directories that linked libraries add.
TARGETS = {
    "[Lib]YHLibrary": [],
    "4DyuchiNET_Latest": [],
    "[Lib]BaseNetwork": [],
    "[Lib]DBThread": [],
    "4DyuchiGXGFunc": [],
    "[Server]Distribute": ["[Lib]YHLibrary", "4DyuchiGXGFunc"],
    "[Server]Agent": ["[Lib]YHLibrary", "4DyuchiGXGFunc"],
    "[Server]Map": ["[Lib]YHLibrary", "4DyuchiGXGFunc"],
}

# Windows SDK and MSVC CRT headers the server code includes, spelled as they must be.
SYSTEM_HEADERS = [
    "windows.h", "winsock2.h", "ws2tcpip.h", "mswsock.h", "mstcpip.h", "mmsystem.h", "initguid.h",
    "objbase.h", "ole2.h", "unknwn.h", "dbghelp.h", "crtdbg.h", "process.h", "conio.h", "tchar.h",
    "io.h", "direct.h", "malloc.h", "sql.h", "sqlext.h", "sqltypes.h", "odbcss.h", "mbstring.h",
    "winbase.h", "wininet.h", "shlwapi.h", "shellapi.h", "commctrl.h", "richedit.h", "atlbase.h",
    "afx.h", "afxwin.h", "imagehlp.h", "psapi.h", "tlhelp32.h", "winnt.h", "windef.h",
]
SYSTEM_LOWER = {h.lower(): h for h in SYSTEM_HEADERS}

INCLUDE_RE = re.compile(rb'^([ \t]*#[ \t]*include[ \t]*)([<"])([^>"\r\n]+)([>"])', re.M)
SOURCE_RE = re.compile(r'"([^"]+\.(?:cpp|c|cc))"', re.I)


def listdir_map(path, cache={}):
    """Lower-case name -> real name for a folder, or None if it isn't one."""
    if path not in cache:
        try:
            cache[path] = {n.lower(): n for n in os.listdir(path)}
        except (FileNotFoundError, NotADirectoryError):
            cache[path] = None
    return cache[path]


def resolve(base, include):
    """Find include under base, ignoring case. Returns (real path, corrected spelling) or None.

    The corrected spelling keeps the include's separators and fixes each component's case."""
    parts = re.split(r"([\\/])", include.strip())
    path = base
    out = []
    for part in parts:
        if part in ("/", "\\", ""):
            out.append(part)
            continue
        if part in (".", ".."):
            path = os.path.normpath(os.path.join(path, part))
            out.append(part)
            continue
        names = listdir_map(path)
        if names is None or part.lower() not in names:
            return None
        real = names[part.lower()]
        out.append(real)
        path = os.path.join(path, real)
    if not os.path.isfile(path):
        return None
    return os.path.normpath(path), "".join(out)


SOURCE_PROBLEMS = []


def target_info(target):
    text = open(os.path.join(ROOT, target, "CMakeLists.txt"), encoding="latin-1").read()
    here = os.path.join(ROOT, target)

    def expand(p):
        p = p.replace("${LUNA_ROOT}", ROOT).replace("${CMAKE_CURRENT_SOURCE_DIR}", here)
        return os.path.normpath(p if os.path.isabs(p) else os.path.join(here, p))

    sources = [expand(s) for s in SOURCE_RE.findall(text)]
    # A source path's case must match too: CMake on Linux can't find it otherwise.
    for raw in SOURCE_RE.findall(text):
        rel = raw.replace("${LUNA_ROOT}", os.path.relpath(ROOT, here)).replace("${CMAKE_CURRENT_SOURCE_DIR}", ".")
        found = resolve(here if not os.path.isabs(rel) else "/", rel)
        if found and found[1] != rel:
            SOURCE_PROBLEMS.append(f"{target}/CMakeLists.txt: \"{raw}\" -> \"{found[1]}\"")
    dirs = [here]
    for block in re.findall(r"target_include_directories\([^)]*\)", text, re.S):
        dirs += [expand(d) for d in re.findall(r'"([^"]+)"', block)]
    return sources, dirs


def check(fix):
    problems = {}  # file -> {original include text: corrected}
    conflicts = set()  # includes whose spelling depends on the target
    for target, linked in TARGETS.items():
        sources, dirs = target_info(target)
        dirs += [os.path.join(ROOT, d) for d in linked]
        seen = set()

        def visit(path, stack):
            key = (path, tuple(stack[-3:]))
            if key in seen:
                return
            seen.add(key)
            data = open(path, "rb").read()
            for m in INCLUDE_RE.finditer(data):
                inc = m.group(3).decode("latin-1")
                here = os.path.dirname(path)
                search = [here] + [os.path.dirname(s) for s in reversed(stack)] + dirs
                if m.group(2) == b"<":
                    search = dirs
                found = None
                for base in search:
                    found = resolve(base, inc)
                    if found:
                        break
                if not found:
                    name = re.split(r"[\\/]", inc.strip())[-1].lower()
                    want = SYSTEM_LOWER.get(name)
                    if want and inc.strip() != want and inc.strip().lower() == want:
                        problems.setdefault(path, {})[inc] = want
                    continue
                real, spelled = found
                if spelled != inc.strip():
                    earlier = problems.setdefault(path, {}).setdefault(inc, spelled)
                    if earlier != spelled:
                        conflicts.add(f"{os.path.relpath(path, ROOT)}: \"{inc}\" is {earlier} or {spelled}")
                if real not in stack and len(stack) < 40:
                    visit(real, stack + [path])

        for src in sources:
            if os.path.isfile(src):
                visit(src, [])

    for line in sorted(set(SOURCE_PROBLEMS)):
        print(line)
    if SOURCE_PROBLEMS:
        print("source paths in CMakeLists.txt don't match their file's case (fix by hand)")
        return 1
    for line in sorted(conflicts):
        print(f"conflict: {line}")
    if conflicts:
        return 1
    count = sum(len(v) for v in problems.values())
    for path in sorted(problems):
        for inc, good in sorted(problems[path].items()):
            print(f"{os.path.relpath(path, ROOT)}: #include \"{inc}\" -> \"{good}\"")
    if fix:
        for path, fixes in problems.items():
            data = open(path, "rb").read()

            def repl(m):
                inc = m.group(3).decode("latin-1")
                if inc in fixes:
                    return m.group(1) + m.group(2) + fixes[inc].encode("latin-1") + m.group(4)
                return m.group(0)

            open(path, "wb").write(INCLUDE_RE.sub(repl, data))
        print(f"fixed {count} includes in {len(problems)} files")
        return 0
    print(f"{count} includes don't match their file's case" if count else "all includes match")
    return 1 if count else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--fix", action="store_true", help="rewrite the includes in place")
    sys.exit(check(parser.parse_args().fix))


if __name__ == "__main__":
    main()
