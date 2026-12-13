#!/bin/bash
set -e

here="$(cd "$(dirname "$0")" && pwd)"
target="$(cd "${1:-.}" 2>/dev/null && pwd)" || {
  echo "target directory does not exist: ${1:-.}"
  exit 1
}

cfg="$target/src/newb/config.h"
if [ ! -f "$cfg" ]; then
  echo "run this from the repo root or pass the repo path: ./apply.sh path/to/newb-clarity-main"
  exit 1
fi

if [ "$here" != "$target" ]; then
  if [ ! -d "$here/src" ]; then
    echo "missing patch folder: $here/src"
    exit 1
  fi
  mkdir -p "$target/src"
  cp -r "$here/src/." "$target/src/"
  if [ -d "$here/assets" ]; then
    mkdir -p "$target/assets"
    cp -r "$here/assets/." "$target/assets/"
  fi
fi

rm -f "$target/src/newb/defaults.h"

python3 - "$cfg" <<'PY'
import re, sys

p = sys.argv[1]
with open(p, "r", encoding="utf-8") as f:
    s = f.read()

def set_value(name, value, only_if=None):
    global s
    pat = re.compile(
        r'^([ \t]*#define[ \t]+' + re.escape(name) + r'[ \t]+)(.*?)([ \t]*//.*)?$',
        re.M
    )
    m = pat.search(s)
    if not m:
        print("  skipped (not found): " + name)
        return
    if only_if is not None and m.group(2).strip() != only_if:
        print("  kept your value: " + name + " = " + m.group(2).strip())
        return
    comment = m.group(3) or ""
    if comment and not comment.startswith((" ", "\t")):
        comment = " " + comment
    s = s[:m.start()] + m.group(1) + value + comment + s[m.end():]
    print("  set " + name)

set_value("NL_DAWN_ZENITH_COL", "vec3(1.785,1.451,1.87)")
set_value("NL_DAWN_HORIZON_COL", "vec3(1.685,1.135,1.041)")
set_value("NL_DAWN_EDGE_COL", "vec3(2.611,2.135,1.743)")
set_value("NL_CLOUD_DAWN_COL", "vec3(2.342,1.927,1.619)")
set_value("NL_DAWN_SUNLIGHT_COL", "vec3(0.8,0.62,0.55)")
set_value("NL_DAWN_AMBIENT", "2.2")
set_value("NL_SUN_GLOW_DAWN_COL", "vec3(2.6,2.1,1.6)")
set_value("NL_CLOUD5_LAYERS", "2", only_if="3")

with open(p, "w", encoding="utf-8") as f:
    f.write(s)
PY

echo "applied"
