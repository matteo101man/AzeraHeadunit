#!/bin/bash
set -euo pipefail
lab=/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab
python3 "$lab/ios-cache-advisor.py" &
advisor=$!
cleanup(){ kill "$advisor" 2>/dev/null || true; wait "$advisor" 2>/dev/null || true; }
trap cleanup EXIT
export VPHONE_MEMORY=${AZERA_IOS_MEMORY:-3G} TB_SIZE=256
if [[ "${1:-}" == --usb ]]; then
 limited=$(python3 "$lab/prepare-ios-usb.py" "${2:-}")
 bash "$limited" rtx
else
 bash /mnt/d/iOS-research/memory-v2/start-limited.sh rtx
fi
