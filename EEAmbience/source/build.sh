#!/bin/sh
# Linux with mingw-w64. Copy the folder AL (include/AL) of OpenAL Soft 1.24.3 next to this file first.
x86_64-w64-mingw32-gcc -O2 -DAL_BUILD_LIBRARY -I. -shared -static -s -o OpenAL32.dll bghall.c bghall.def
