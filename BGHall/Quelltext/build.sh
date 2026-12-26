#!/bin/sh
# Linux mit mingw-w64. Der Ordner AL kommt aus dem OpenAL-Soft-Paket (include/AL), Version 1.24.3.
x86_64-w64-mingw32-gcc -O2 -DAL_BUILD_LIBRARY -I. -shared -static -s -o OpenAL32.dll bghall.c bghall.def
