#!/bin/sh
# Both smoke tests (their random-button soaks) again and again on new seeds, until a run fails or this is stopped
# (Ctrl-C, or kill it: its children go too): duke3d/tools/smoke_test.sh one run at a time (its runs share
# build/duke3d-pc-asan and build/duke3d-src), alongside DOOM_WORKERS (4) loops of tools/smoke_test.sh (each run builds
# in its own temp folder). Seeds step by 1000 (a run seeds its sessions SOAK_SEED + 1, + 2, ...), the Doom workers
# 10 million apart. A loop ends at its first failure and keeps that run's log; one line per run, and the SOAK_SEED
# that repeats a failure, go to <log dir>/summary.
#   tools/soak_forever.sh [<log dir>]   (default build/soak)
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
DOOM_WORKERS=${DOOM_WORKERS:-4}
LOG=$(mkdir -p "${1:-$ROOT/build/soak}" && cd "${1:-$ROOT/build/soak}" && pwd)
trap 'trap - INT TERM; kill 0' INT TERM

# loop <name> <script> <first seed>
loop() {
	seed=$3 n=0
	while :; do
		n=$((n + 1))
		if SOAK_SEED=$seed "$ROOT/$2" >"$LOG/$1.log" 2>&1; then
			echo "$(date '+%F %T') $1 run $n passed (SOAK_SEED=$seed)" >>"$LOG/summary"
		else
			echo "$(date '+%F %T') $1 run $n FAILED: SOAK_SEED=$seed $2 repeats it; log: $LOG/$1.log" >>"$LOG/summary"
			return
		fi
		seed=$((seed + 1000))
	done
}

base=$(date +%s)
echo "$(date '+%F %T') started: Duke and $DOOM_WORKERS Doom workers, logs in $LOG" | tee -a "$LOG/summary"
loop duke duke3d/tools/smoke_test.sh "$base" &
w=0
while [ "$w" -lt "$DOOM_WORKERS" ]; do
	w=$((w + 1))
	loop "doom$w" tools/smoke_test.sh $((base + w * 10000000)) &
done
wait
echo "$(date '+%F %T') every loop has ended: see $LOG/summary" | tee -a "$LOG/summary"
