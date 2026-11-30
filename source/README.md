# Native Windows shortcut launchers

Run `application_build_helper --create-shortcut-executables` to compile the
sources in the shared `~/code/operating_system/tool/source` checkout with the
pinned `C:/mingw32/bin/g++.exe` toolchain in C++20 mode.
An optional `[TOOL_CHECKOUT | --root TOOL_CHECKOUT]` selects another tool checkout.

The general dispatcher is installed as `bin/application_build_helper.exe`.
It selects the native Windows architecture (x64, arm64, or x86) and launches
`bin/<architecture>/application_build_helper.exe` directly. All five x86
bootstrap launchers are installed together in `bin`, independently of the
architecture used to build application_build_helper.
Arguments, inherited terminal handles, working directory, and exit status are
preserved. No helper copies or runtime directories are created.

The full helper in `bin/<architecture>` is updated separately through Git;
use `bin/_pull` to update the shared tools without running the helper.
The Bash `bin/application_build_helper` entry point provides equivalent dispatch.

`APPLICATION_BUILD_HELPER_SOURCE` optionally overrides the full executable for
launcher development and tests. `APPLICATION_BUILD_HELPER_CHECKOUT` is no longer
used because launchers no longer create checkout-local runtime state.

## Minimal bootstrap compatibility requirements

These requirements apply to all five launchers: `application_build_helper`,
`initialize_project_root`, `initialize_project_root_instance`, `launch_shell`,
and `new_release_time`.

- Build the bootstrap executables as 32-bit x86 with an XP-compatible baseline.
  The same bootstrap binaries should run on 32-bit Windows and ReactOS/XP,
  Windows x64 through WOW64, and Windows ARM64 through x86 emulation. Native
  architecture builds of the full helper remain in `bin/x86`, `bin/x64`, and
  `bin/arm64`; the bootstrap must select the native host architecture rather
  than its own process architecture. ARM64 support here assumes Windows with
  x86 application emulation, not arbitrary ARM operating systems.
- Keep the launchers small and standalone. Do not link ca2 libraries or depend
  on installed Visual C++ redistributables, CRT/UCRT DLLs, or STL facilities.
  Prefer a CRT-free implementation using baseline Win32 APIs. An alternative
  toolchain must preserve the same runtime compatibility and small footprint.
- Do not introduce imports unavailable on XP/ReactOS or raise the minimum OS
  version. Resolve optional newer APIs dynamically and provide a working
  baseline fallback. When OS-specific behavior is necessary, guard the
  ReactOS/XP implementation with the exact `__REACTOS__` macro; distinguish
  compiler and architecture checks from OS compatibility checks.
- Preserve Windows argument quoting, inserted shortcut options, inherited
  terminal handles, the caller's working directory, process-handle ownership,
  error handling, and the child's exit status.
- Launch the full helper directly. Do not create intermediate executable copies
  or `.project-root-instance` runtime directories. Update the shared tool
  checkout using `bin/_pull`, which does not run application_build_helper.

Windows on ARM x86 emulation is described in
[Microsoft's documentation](https://learn.microsoft.com/en-us/windows/arm/apps-on-arm-x86-emulation).
Microsoft's [XP targeting guidance](https://learn.microsoft.com/en-us/cpp/build/configuring-programs-for-windows-xp)
explains the need for compatible build tools and runtime support.

## Current implementation and validation

The launcher sources now use Win32 APIs only, with a custom `shortcut_entry`
entry point, static bounded UTF-16 buffers, and no CRT/STL or ca2 library linkage.
The original command-line argument tail is forwarded verbatim, preserving
Windows quoting and empty arguments. Optional `IsWow64Process2` is resolved with
`GetProcAddress` to distinguish the native ARM64 host under x86 emulation.
If unavailable, dynamically resolved `GetNativeSystemInfo` or baseline
`GetSystemInfo` supplies the architecture. These shared APIs require no
ReactOS-specific replacement.

`create_shortcut_executables` reads `source/mingw32-toolchain-lock.json`,
requires the exact WinLibs/GCC/MinGW-w64/binutils release identity, verifies every
recorded selected-file SHA-256 fingerprint through baseline Windows CryptoAPI, and
checks the compiler target and version. Missing or mismatched inputs fail before
any installed launcher is changed. There is no PATH, Strawberry, or MSVC fallback.
The standalone helper has no configured ca2 SHA-256 provider, so this Windows-only
build action uses CryptoAPI for hashing while keeping file access and buffers
in ca2 facilities. This does not add imports to the generated launchers.
It uses the pinned compiler flags and kernel32-only linkage below, and `-B`
selects the validated assembler/linker directory explicitly. All five binaries
are compiled successfully in a temporary build directory before being copied
into the shared `bin` directory. This action creates no build scripts.

The full ca2 executable may itself be built with MSVC; that does not select the
compiler used by its launcher-generation action. Generation requires a recent
Windows host with this pinned installation. The generated launchers retain the
XP baseline; this does not require running modern GCC itself on XP/ReactOS.

On 2026-11-29, the updated ca2 executable was rebuilt with MSVC x64 and its
`--create-shortcut-executables` action generated all five shared launchers.
Each resulting executable was 4,608 bytes, with PE machine x86 and OS/subsystem
version 5.1. Import inspection confirmed only baseline KERNEL32 imports and no
CRT/UCRT DLL dependencies. Newer architecture APIs occur only as lookup names,
not load-time imports.

Windows x64 runtime checks covered every launcher, including native x64 helper
selection from an x86 bootstrap, arguments with spaces, quotes, backslashes,
empty strings and Unicode, inserted options, stdin/stdout/stderr, inherited
working directory, child exit status, missing-helper errors, and absence of
intermediate runtime copies. The available MinGW-w64 compiler also passed an
x86 syntax check with `__REACTOS__` and the XP API baseline; this is not a full
ReactOS toolchain build or a ReactOS runtime test.

Execution on 32-bit Windows, ReactOS/XP, and Windows ARM64 remains unverified.
Before claiming runtime compatibility, run these checks on each target and
record the actual toolchain and OS results. A successful recent-Windows build
and baseline import table do not establish ReactOS/XP runtime compatibility.

## Verified GCC toolchain pin

For GCC builds of these launchers, use the standalone WinLibs installation at
`C:/mingw32` explicitly, not a `g++` discovered on PATH and not Strawberry Perl.
The verified release is `gcc-15.3.0-mingw-w64msvcrt-14.0.0-r1`:

- Target: `i686-w64-mingw32` (32-bit x86).
- GCC/G++: 15.3.0; MinGW-w64 headers/import libraries: 14.0.0.
- GNU binutils: 2.46.1; package revision: r1.
- Package flavor: MSVCRT, POSIX threads, DWARF exceptions. The launcher build
  disables exceptions and omits default libraries; resulting launchers do not
  import MSVCRT, UCRT, libstdc++, libgcc, or winpthread.

The package's "14.0.0" is the MinGW-w64 version, not the GCC version. Neither a
matching installation directory nor GCC version alone is a sufficient pin.
`mingw32-toolchain-lock.json` records the complete release identity, tested
flags, selected installed-file SHA-256 fingerprints, and reference output hashes.
The fingerprints cover key tools and inputs; they are not a checksum of the
complete distribution. When provisioning another machine or CI, acquire the
same release and additionally record and verify the downloaded archive's SHA-256.
The original archive was not available during this verification, so no archive
checksum is claimed here. Do not silently substitute a newer package.

Use the following command for each of the five source files, replacing SOURCE
and OUTPUT with quoted paths. No standard-library or CRT dependencies are added
merely by selecting C++20; language features that require runtime support must
still be avoided in the bootstrap.

```text
C:/mingw32/bin/g++.exe -std=c++20 -Os -march=i686 -mtune=generic -mno-sse -mno-sse2
  -fno-exceptions -fno-rtti -fno-stack-protector
  -fno-asynchronous-unwind-tables -fno-unwind-tables
  -D_WIN32_WINNT=0x0501 -DWINVER=0x0501 -nostdlib -s
  -Wl,--entry,_shortcut_entry,--subsystem,console:5.01,--major-os-version,5,--minor-os-version,1,--no-insert-timestamp,--dynamicbase,--nxcompat
  SOURCE -o OUTPUT -lkernel32
```

The line breaks above are for readability; pass these as one command or use the
structured argument list in the lock file. The explicit i686/no-SSE options
avoid inheriting this distribution's Pentium 4 build configuration. Disabling
PE timestamps makes repeated linking reproducible for the tested inputs.

On 2026-11-29 all five sources compiled and linked in C++20 mode with this pin.
C++20 concepts/requires, consteval, and designated initializers were separately
compiled successfully, including a build with `__REACTOS__`. This is a check of
representative language features, not a claim of complete C++20 conformance or
modules/standard-library runtime support.

Every GCC-built launcher was 5,120 bytes, PE x86, OS/subsystem version 5.1, with
a zero PE timestamp and only baseline KERNEL32 imports. Two builds in separate
output directories produced byte-for-byte identical executables. All five
passed Windows x64 execution checks for native helper dispatch, argument
quoting and Unicode, inserted options, stdin/stdout/stderr, working directory,
exit status, and missing-helper errors. No intermediate copies were created.
ReactOS/XP, 32-bit Windows, and Windows ARM64 execution remain unverified.

The launcher-generation action now enforces this GCC pin and installs its five
outputs directly in `bin`. The selected-file fingerprint set is intentionally
limited; it does not verify every header, tool DLL, or compiler support file in
the installation. Provisioning should additionally verify the complete release
archive checksum as described above. Reference launcher hashes are verification
results for the current sources, not a restriction against future source edits.

The updated ca2 executable's `--create-shortcut-executables` action was run on
2026-11-29 and installed all five GCC-built launchers in the shared `bin`.
Every installed output matched its 5,120-byte reference SHA-256 in the lock
file. Windows x64 argument/option forwarding, Unicode, standard streams, working
directory, and exit-status checks passed against the installed outputs.
Negative tests for a mismatched toolchain identity and compiler fingerprint
returned failure and left an existing launcher unchanged. This validates pin
rejection without modifying the actual compiler installation.

## Portable shell and native instances

The portable environment entry point is `../posix/shell`, shared through the
first-party posix submodule. `OPERATING_SYSTEM_TOOL_FOLDER` selects the shared
tool checkout; `PROJECT_ROOT_FOLDER` selects the project. Project initialization
is host/target neutral and copies no native executables. Native shortcuts are
instance artifacts and require the repository OS to match the running host.
See `../posix/README.md` for the declaration and mismatch policy.

## Visual Studio solution deployment

The application_build_helper project deploys eligible self-contained outputs to
`bin/<target-architecture>/application_build_helper.exe` in this shared checkout.
Win32 maps to x86, x64 to x64, and ARM64 to arm64. StaticMetaRelease also runs the
build-tree executable directly to regenerate all five bootstrap launchers in
`bin`, using the pinned GCC toolchain. No embedded tool collection or temporary
runtime copy is used. `HelperToolDirectory` overrides the destination; otherwise
`OPERATING_SYSTEM_TOOL_FOLDER` or `$(USERPROFILE)/code/operating_system/tool` is
used. See the console_build_tools README for configuration eligibility.
