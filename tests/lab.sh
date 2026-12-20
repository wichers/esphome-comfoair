#!/bin/sh
# Run from any directory with the project's Python environment active. Never upload.
set -eu
export ESPHOME_NOGITIGNORE=1
cd "$(dirname "$0")/.."
py=${PYTHON:-python}
fixtures='esp32-s3 esp32 esp32-arduino esp8266 minimal'
mode=${1:-check}
case "$mode" in
  check|config|native|diagnose) [ "$#" -le 1 ] || { echo "Unexpected arguments" >&2; exit 2; } ;;
  compile)
    case "${2:-esp32-s3}" in esp32-s3|esp32|esp32-arduino|esp8266|minimal) ;; *) echo "Unknown fixture; choose: $fixtures" >&2; exit 2 ;; esac
    [ "$#" -le 2 ] || { echo "Unexpected arguments" >&2; exit 2; } ;;
  *) echo "Usage: sh tests/lab.sh [check|config|native|diagnose|compile [fixture]]" >&2; exit 2 ;;
esac
"$py" -m esphome version
if [ "$mode" = check ] || [ "$mode" = config ]; then
  "$py" -m unittest discover -s tests -v
  for fixture in $fixtures; do "$py" -m esphome config "tests/$fixture.yaml" >/dev/null; done
fi
if [ "$mode" = compile ]; then
  exec "$py" -m esphome compile "tests/${2:-esp32-s3}.yaml"
fi
if [ "$mode" != config ]; then
  "$py" -m esphome compile tests/protocol.yaml
  cd tests/.esphome/build/comfoair-protocol
  export ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1
  if [ "$mode" = diagnose ]; then export COMFOAIR_LAB_DIAGNOSTICS=1; else unset COMFOAIR_LAB_DIAGNOSTICS; fi
  exec .pioenvs/comfoair-protocol/program
fi
