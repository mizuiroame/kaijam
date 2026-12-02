#!/bin/sh
# What can be checked without building: the vendored files' sums, the
# translation, and that the code the microphone's sound goes through opens no
# file and no connection.
set -eu
cd "$(dirname "$0")/.."
sh third_party/verify.sh
for f in data/lang_*.txt; do
    python3 tools/lang_check.py "$f" | tail -1
    python3 tools/lang_check.py "$f" >/dev/null
done
# The update check (the only network code) has nothing to do with the microphone.
if grep -nE '#include "(mic|micring|pitch|pluck|tuner)\.h"' source/net.c source/update*.c source/app_update.c; then
    echo "the network code reaches the microphone's" >&2
    exit 1
fi
if grep -nE '\b(fopen|open|fwrite|write|fprintf|socket|connect|send|curl_[a-z_]+) *\(' \
    source/mic_switch.c source/micring.c source/pitch.c source/pluck.c source/tuner.c; then
    echo "the microphone's code opens or writes something" >&2
    exit 1
fi
echo "the microphone's code opens no file and no connection"
