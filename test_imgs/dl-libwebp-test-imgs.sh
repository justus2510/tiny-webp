#!/bin/sh

# It's unclear what the license for the libwebp test images is, so instead of copying them
# into this repo, this script just downloads them.

cd "$(dirname "$0")"
git clone https://chromium.googlesource.com/webm/libwebp-test-data
