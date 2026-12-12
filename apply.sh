#!/bin/bash
set -e
here="$(cd "$(dirname "$0")" && pwd)"
target="${1:-.}"
if [ ! -f "$target/src/newb/config.h" ]; then
  echo "run this from the repo root or pass the repo path: ./apply.sh path/to/newb-clarity-main"
  exit 1
fi
cp -r "$here/src" "$target/"
cp -r "$here/assets" "$target/"
echo "applied"
