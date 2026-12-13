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

def set_value(name, value):
    global s
    pat = re.compile(
        r'^([ \t]*#define[ \t]+' + re.escape(name) + r'[ \t]+)(.*?)([ \t]*//.*)?$',
        re.M
    )
    m = pat.search(s)
    if not m:
        print("  skipped (not found): " + name)
        return
    comment = m.group(3) or ""
    if comment and not comment.startswith((" ", "\t")):
        comment = " " + comment
    s = s[:m.start()] + m.group(1) + value + comment + s[m.end():]
    print("  set " + name)

set_value("NL_DAY_ZENITH_COL", "vec3(0.769,2.091,3.1)")
set_value("NL_DAY_HORIZON_COL", "vec3(0.89,2.327,2.749)")
set_value("NL_DAY_EDGE_COL", "vec3(1.468,3.06,3.32)")
set_value("NL_WATER_TINT", "vec3(0.2,0.95,1.2)")
set_value("NL_NOON_SUNLIGHT_COL", "vec3(1.3,1.42,1.5)")
set_value("NL_SUN_GLOW_COL", "vec3(2.6,3.0,3.1)")
set_value("NL_CLOUD_DAY_COL", "vec3(2.814,3.626,3.644)")
set_value("NL_DAWN_ZENITH_COL", "vec3(2.421,1.934,2.549)")
set_value("NL_DAWN_HORIZON_COL", "vec3(2.431,1.584,1.366)")
set_value("NL_DAWN_EDGE_COL", "vec3(3.617,2.994,2.32)")
set_value("NL_NIGHT_ZENITH_COL", "vec3(0.172,0.207,0.306)")
set_value("NL_NIGHT_HORIZON_COL", "vec3(0.179,0.214,0.315)")
set_value("NL_NIGHT_EDGE_COL", "vec3(0.274,0.336,0.488)")
set_value("NL_CLOUD_DAWN_COL", "vec3(3.04,2.474,2.061)")
set_value("NL_CLOUD_NIGHT_COL", "vec3(0.515,0.57,0.753)")
set_value("NL_SUN_GLOW_DAWN_COL", "vec3(3.4,2.5,1.5)")
set_value("NL_DAWN_SUNLIGHT_COL", "vec3(1.0,0.6,0.4)")
set_value("NL_NIGHT_MOONLIGHT_COL", "vec3(0.05,0.1,0.26)")
set_value("NL_NIGHT_AMBIENT", "0.45")

m = re.search(r'^([ \t]*#define[ \t]+NL_CLOUD_TYPE[ \t]+)\d+(.*)$', s, re.M)
if m:
    s = (
        s[:m.start()]
        + "#define NL_CLOUD_TYPE 5 // 0:vanilla, 1:soft, 2:rounded, 3:realistic, 4:vibrant, 5:vibrant visuals"
        + s[m.end():]
    )
    print("  set NL_CLOUD_TYPE 5")

new_defs = [
    ("NL_CLOUD5_SCALE", "#define NL_CLOUD5_SCALE 6.0          // 2.0 huge cells ~ 20.0 tiny cells"),
    ("NL_CLOUD5_SPEED", "#define NL_CLOUD5_SPEED 0.05         // 0.0 static ~ 0.5 fast moving"),
    ("NL_CLOUD5_LAYERS", "#define NL_CLOUD5_LAYERS 3           // 1 fastest ~ 5 smoothest edges (slower)"),
    ("NL_CLOUD5_THRESHOLD", "#define NL_CLOUD5_THRESHOLD 0.78     // 0.6 overcast ~ 0.9 few clouds"),
    ("NL_CLOUD5_OPACITY", "#define NL_CLOUD5_OPACITY 0.75       // 0.2 ghostly ~ 1.0 solid"),
    ("NL_CLOUD5_PARALLAX", "#define NL_CLOUD5_PARALLAX 0.02      // 0.0 fixed to the sky ~ 0.1 moves when you walk"),
    ("NL_CLOUD_DAWN_OPACITY", "#define NL_CLOUD_DAWN_OPACITY 0.3    // 0.0 invisible ~ 1.0 same as day (sunrise/sunset)"),
    ("NL_CLOUD_NIGHT_OPACITY", "#define NL_CLOUD_NIGHT_OPACITY 0.25  // 0.0 invisible ~ 1.0 same as day (night)"),
]

hit_defs = [
    ("NL_HIT_RED", "#define NL_HIT_RED 1.3                 // [toggle] 0.5 subtle ~ 2.0 solid red hit flash on entities and armor"),
    ("NL_HIT_COL", "#define NL_HIT_COL vec3(1.0,0.0,0.02)"),
    ("NL_HIT_LIGHT", "#define NL_HIT_LIGHT vec3(1.0,0.12,0.06)"),
]

missing_cloud = [line for name, line in new_defs if not re.search(rf'^[ \t]*#define[ \t]+{re.escape(name)}\b', s, re.M)]
missing_hit = [line for name, line in hit_defs if not re.search(rf'^[ \t]*#define[ \t]+{re.escape(name)}\b', s, re.M)]

block = ""
if missing_cloud:
    block += "/* Vibrant Visuals cloud settings (cloud type 5) */\n" + "\n".join(missing_cloud) + "\n\n"
if missing_hit:
    block += "/* Hit flash on entities and armor */\n" + "\n".join(missing_hit) + "\n\n"

if block:
    marker = "/*\n  NEWB SHADER SUBPACK CONFIG"
    i = s.find(marker)
    if i >= 0:
        s = s[:i] + block + s[i:]
    else:
        endif_matches = list(re.finditer(r'^[ \t]*#endif\b.*$', s, re.M))
        if endif_matches:
            last_endif = endif_matches[-1]
            s = s[:last_endif.start()] + "\n" + block + s[last_endif.start():]
        else:
            s = s.rstrip("\n") + "\n\n" + block
    print("  added cloud type 5 and hit flash settings")

if "#ifdef LITE" in s and not re.search(r'#ifdef LITE[\s\S]*?#define NL_CLOUD_TYPE 4[\s\S]*?#endif', s):
    s = re.sub(
        r'^([ \t]*#ifdef[ \t]+LITE[ \t]*\r?\n)',
        r'\1  #undef NL_CLOUD_TYPE\n  #define NL_CLOUD_TYPE 4\n',
        s,
        count=1,
        flags=re.M
    )
    print("  lite subpack uses the cheaper type 4 clouds")

with open(p, "w", encoding="utf-8") as f:
    f.write(s)
PY

echo "applied"