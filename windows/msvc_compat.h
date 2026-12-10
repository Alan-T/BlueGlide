#pragma once
#if !defined(_WIN64) || !defined(_M_X64)
#error Build from the x64 Native Tools Command Prompt for Visual Studio.
#endif

/* The main sources declare Win32 x64 directly and use GCC type spellings. */
#if defined(_MSC_VER) && !defined(__clang__)
#define __WCHAR_TYPE__ unsigned short
#define __INTPTR_TYPE__ signed long long
#define __attribute__(x)
#define __builtin_offsetof(type, member) ((unsigned long long) &(((type *)0)->member))
#endif
