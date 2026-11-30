#pragma once
#ifndef _WIN32
#error These shortcut executables require Windows.
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

// Standalone bootstrap: no ca2 library, CRT, STL, constructors or exceptions.
// Static buffers avoid stack probes and enforce CreateProcessW's command limit.
static wchar_t helper_path[32768];
static wchar_t child_command[32768];
static STARTUPINFOW child_startup;
static PROCESS_INFORMATION child_process;

static DWORD shortcut_error(const char * message, DWORD error)
{
   HANDLE stream = GetStdHandle(STD_ERROR_HANDLE);
   DWORD written;
   WriteFile(stream, message, lstrlenA(message), &written, nullptr);
   if (error)
   {
      char digits[12];
      unsigned count = 0;
      do { digits[count++] = char('0' + error % 10); error /= 10; } while (error);
      while (count) WriteFile(stream, &digits[--count], 1, &written, nullptr);
      WriteFile(stream, "\r\n", 2, &written, nullptr);
   }
   return 1;
}

static bool shortcut_append(wchar_t * buffer, DWORD & used, const wchar_t * text)
{
   while (*text)
   {
      if (used >= 32767) return false;
      buffer[used++] = *text++;
   }
   buffer[used] = 0;
   return true;
}

static const wchar_t * shortcut_architecture()
{
   HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
   // The modern query is optional: never add a newer API to the import table.
   typedef BOOL (WINAPI * query_machine)(HANDLE, USHORT *, USHORT *);
   auto query = reinterpret_cast<query_machine>(GetProcAddress(kernel, "IsWow64Process2"));
   if (query)
   {
      USHORT processMachine, nativeMachine;
      if (query(GetCurrentProcess(), &processMachine, &nativeMachine))
      {
         switch (nativeMachine)
         {
         case 0x014c: return L"x86";
         case 0x8664: return L"x64";
         case 0xaa64: return L"arm64";
         default: return nullptr;
         }
      }
   }
   SYSTEM_INFO info;
   typedef void (WINAPI * query_system)(LPSYSTEM_INFO);
   auto nativeInfo = reinterpret_cast<query_system>(GetProcAddress(kernel, "GetNativeSystemInfo"));
   if (nativeInfo) nativeInfo(&info);
   else GetSystemInfo(&info);
   switch (info.wProcessorArchitecture)
   {
   case PROCESSOR_ARCHITECTURE_INTEL: return L"x86";
   case PROCESSOR_ARCHITECTURE_AMD64: return L"x64";
   case 12: return L"arm64";
   default: return nullptr;
   }
}

static DWORD run_application_build_helper_shortcut(const wchar_t * option)
{
   DWORD length = GetModuleFileNameW(nullptr, helper_path, 32768);
   if (!length || length >= 32768)
      return shortcut_error("Cannot locate shortcut executable. Windows error: ", GetLastError());
   // Remove executable name, then an optional architecture directory.
   while (length && helper_path[length - 1] != L'\\' && helper_path[length - 1] != L'/') --length;
   if (!length) return shortcut_error("Invalid shortcut path.\r\n", 0);
   helper_path[--length] = 0;
   DWORD leaf = length;
   while (leaf && helper_path[leaf - 1] != L'\\' && helper_path[leaf - 1] != L'/') --leaf;
   if (lstrcmpW(helper_path + leaf, L"x64") == 0 || lstrcmpW(helper_path + leaf, L"x86") == 0
      || lstrcmpW(helper_path + leaf, L"arm64") == 0)
   {
      if (!leaf) return shortcut_error("Invalid shortcut directory.\r\n", 0);
      length = leaf - 1;
      helper_path[length] = 0;
   }
   const wchar_t * architecture = shortcut_architecture();
   if (!architecture) return shortcut_error("Unsupported native architecture.\r\n", 0);
   if (!shortcut_append(helper_path, length, L"\\") || !shortcut_append(helper_path, length, architecture)
      || !shortcut_append(helper_path, length, L"\\application_build_helper.exe"))
      return shortcut_error("Helper path is too long.\r\n", 0);
   DWORD overrideLength = GetEnvironmentVariableW(L"APPLICATION_BUILD_HELPER_SOURCE", child_command, 32768);
   if (overrideLength >= 32768) return shortcut_error("Helper override is too long.\r\n", 0);
   if (overrideLength) lstrcpyW(helper_path, child_command);

   // argv[0] follows special CRT rules: skip its quoted/unquoted image token.
   // Forward the original argument tail verbatim, preserving quoting and empty arguments.
   const wchar_t * tail = GetCommandLineW();
   while (*tail == L' ' || *tail == L'\t') ++tail;
   bool quoted = false;
   while (*tail)
   {
      if (*tail == L'"') quoted = !quoted;
      else if (!quoted && (*tail == L' ' || *tail == L'\t')) break;
      ++tail;
   }
   while (*tail == L' ' || *tail == L'\t') ++tail;
   DWORD used = 0;
   child_command[0] = 0;
   if (!shortcut_append(child_command, used, L"\"") || !shortcut_append(child_command, used, helper_path)
      || !shortcut_append(child_command, used, L"\""))
      return shortcut_error("Command line is too long.\r\n", 0);
   if (option && (!shortcut_append(child_command, used, L" \"")
      || !shortcut_append(child_command, used, option) || !shortcut_append(child_command, used, L"\"")))
      return shortcut_error("Command line is too long.\r\n", 0);
   if (*tail && (!shortcut_append(child_command, used, L" ") || !shortcut_append(child_command, used, tail)))
      return shortcut_error("Command line is too long.\r\n", 0);

   child_startup.cb = sizeof(child_startup);
   child_startup.dwFlags = STARTF_USESTDHANDLES;
   child_startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
   child_startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
   child_startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
   if (!CreateProcessW(helper_path, child_command, nullptr, nullptr, TRUE, 0,
      nullptr, nullptr, &child_startup, &child_process))
      return shortcut_error("Cannot start application_build_helper. Windows error: ", GetLastError());
   CloseHandle(child_process.hThread);
   DWORD code = 1;
   DWORD wait = WaitForSingleObject(child_process.hProcess, INFINITE);
   BOOL ok = wait == WAIT_OBJECT_0 && GetExitCodeProcess(child_process.hProcess, &code);
   DWORD error = ok ? 0 : GetLastError();
   CloseHandle(child_process.hProcess);
   if (!ok) return shortcut_error("Cannot wait for application_build_helper. Windows error: ", error);
   return code;
}

extern "C" void shortcut_entry()
{
   ExitProcess(run_application_build_helper_shortcut(SHORTCUT_OPTION));
}
