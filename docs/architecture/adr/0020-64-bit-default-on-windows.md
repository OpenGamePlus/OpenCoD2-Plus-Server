# 0020. 64-bit is the default Windows build

- Status: Accepted
- Date: 2026-12-27

## Context

[ADR 0010](0010-64-bit-default-on-linux.md) left Windows at 32-bit: its `long`
has 4 bytes in both builds, and the script VM assumed a `long` holds a pointer.
That was fixed for the 64-bit Windows client and for script int64 values. Only
the crash handler still cut pointers to 32 bits.

## Decision

`make windows`, and `mingw32-make` on Windows, build `cod2rev_win64.exe` with
the x86-64 MinGW-w64. `make ARCH=x86 windows` builds `cod2rev_win32.exe`, which
stays supported. The names differ, unlike on Linux, because "win32" on a 64-bit
file would mislead; the launcher starts the 64-bit one and falls back to the
other. Crash reports walk the unwind tables, as Windows x64 code does not link
its frames through `rbp`.

## Consequences

- Building needs another package (`gcc-mingw-w64-x86-64-posix`, or MSYS2's
  `mingw-w64-x86_64-gcc`). MSYS2 builds `make` only for 64-bit, so one folder in
  `PATH` is enough now.
- CI cross-builds both for 1.0 and 1.3, and the native job builds the 64-bit
  one only.
- An admin's own shortcut or service that names `cod2rev_win32.exe` must be
  changed to use the 64-bit server.
- `memory_*` builtins return 64-bit addresses, as on 64-bit Linux.
