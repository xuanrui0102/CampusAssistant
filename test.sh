#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
if [[ "${OSTYPE:-}" == msys* || "${OSTYPE:-}" == cygwin* ]]; then export PATH="/ucrt64/bin:/usr/bin:$PATH"; fi
gcc -std=c11 -Wall -Wextra -Wpedantic -I. tests/test_core.c schedule.c route.c reminder.c -lm -o test_core
./test_core
gcc -std=c11 -Wall -Wextra -Wpedantic -I. tests/test_weather.c weather.c vendor/cJSON.c $(pkg-config --cflags --libs libcurl) -lm -o test_weather
./test_weather "${1:-}"
