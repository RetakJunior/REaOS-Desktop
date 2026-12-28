#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export REAOS_PROFILE=Desktop
mode=${1:-bios}
case "$mode" in bios|efi) ;; *) echo "bios | efi"; exit 2;; esac
if [[ ! -d out/REaOS-Desktop-$mode ]]; then
    python3 tools/vm.py "$mode" create
fi
case "${2:-open}" in
    installed) python3 tools/vm.py "$mode" eject ;;
    live) python3 tools/vm.py "$mode" insert ;;
    open) ;;
    *) exit 2 ;;
esac
python3 tools/vm.py "$mode" gui
