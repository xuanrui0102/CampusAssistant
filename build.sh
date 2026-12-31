#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
if [[ "${OSTYPE:-}" == msys* || "${OSTYPE:-}" == cygwin* ]]; then
  export PATH="/ucrt64/bin:/usr/bin:$PATH"
fi
if ! pkg-config --exists gtk+-3.0 libcurl; then
  echo 'Missing GTK 3 or libcurl. In MSYS2 UCRT64, run:'
  echo 'pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gtk3 mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-curl'
  exit 1
fi
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic \
  main.c ui.c reminder.c schedule.c route.c weather.c vendor/cJSON.c \
  -o campus.exe $(pkg-config --cflags --libs gtk+-3.0 libcurl) -lm
echo 'Build successful: campus.exe'
if [[ "${1:-}" == --run ]]; then
  ./campus.exe
fi
