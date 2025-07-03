#!/bin/sh
# This script generates the documentation at the top of tiny_webp.h
glow README.md -w 100 | sed 's/•/*/g; s/[[:space:]]*$//'
printf '\n'
cat LICENSE | sed 's/^/  /'
