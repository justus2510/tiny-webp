#!/bin/sh

# -Dtwp_NO_SIMD
gcc test.c -o test -lwebp -O2 -g3 -Wall -Wextra -std=c99 -pedantic -msse2 -fsanitize=undefined -fsanitize=address
