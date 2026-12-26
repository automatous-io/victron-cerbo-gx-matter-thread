#!/usr/bin/env bash
#
# Copyright 2026 AUTOMATOUS.IO
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

# run.sh
#
# Host tests, no board needed. Requires g++, Node.js and the managed components
# from a firmware build.

set -euo pipefail
cd "$(dirname "$0")"

CJSON=../managed_components/espressif__cjson/cJSON
if [ ! -f "$CJSON/cJSON.c" ]; then
    echo "cJSON is missing. Run 'idf.py reconfigure' in firmware/ first." >&2
    exit 1
fi

OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
FLAGS=(-std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined)

gcc -c "$CJSON/cJSON.c" -o "$OUT/cjson.o"
for test in readings_test control_test setup_test details_test; do
    g++ "${FLAGS[@]}" -I"$CJSON" "$test.cpp" "$OUT/cjson.o" -lm -o "$OUT/$test"
    "$OUT/$test"
done

g++ "${FLAGS[@]}" setup_board_sim.cpp -o "$OUT/setup_board_sim"
node setup_page_test.mjs "$OUT/setup_board_sim"
