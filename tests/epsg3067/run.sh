#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

"$ROOT/tippecanoe" --force --projection=EPSG:3067 --minimum-zoom=0 --maximum-zoom=3 \
  --layer=merisuunnittelualueet --output="$TMP/source.mbtiles" "$ROOT/tests/epsg3067/input.json"
"$ROOT/tile-join" --force --projection=EPSG:3067 \
  --output="$TMP/joined.mbtiles" "$TMP/source.mbtiles"
"$ROOT/tippecanoe-decode" --projection=EPSG:3067 "$TMP/joined.mbtiles" > "$TMP/decoded.json"

python3 - "$TMP/joined.mbtiles" "$TMP/decoded.json" <<'PY'
import json
import sqlite3
import sys

mbtiles, decoded_path = sys.argv[1:]
con = sqlite3.connect(mbtiles)
metadata = dict(con.execute("SELECT name, value FROM metadata"))
assert metadata["crs"] == "EPSG:3067"
assert metadata["tile_origin_upper_left_x"] == "-548576"
assert metadata["tile_origin_upper_left_y"] == "8388608"
assert metadata["tile_dimension_zoom_0"] == "2097152"
assert metadata["minzoom"] == "0"
assert metadata["maxzoom"] == "3"
assert con.execute("SELECT count(*) FROM tiles").fetchone()[0] > 0

with open(decoded_path, encoding="utf-8") as stream:
    decoded = stream.read()
assert 'urn:ogc:def:crs:EPSG::3067' in decoded
assert 'Merisuunnittelualue:1' in decoded
print("EPSG:3067 MBTiles integration test passed")
PY
