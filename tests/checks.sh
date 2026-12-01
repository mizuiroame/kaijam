#!/bin/sh
# What can be checked without building: the vendored files' sums, the
# translation, and that the code the microphone's sound goes through opens no
# file and no connection.
set -eu
cd "$(dirname "$0")/.."
sh third_party/verify.sh
python3 tools/lang_check.py data/lang_es.txt
if grep -nE '\b(fopen|open|fwrite|write|fprintf|socket|connect|send|curl_[a-z_]+) *\(' \
    source/mic_switch.c source/micring.c source/pitch.c source/pluck.c source/tuner.c; then
    echo "the microphone's code opens or writes something" >&2
    exit 1
fi
echo "the microphone's code opens no file and no connection"
