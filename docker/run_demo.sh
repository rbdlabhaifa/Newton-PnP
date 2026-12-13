#!/bin/bash
# Runs the upstream example (build/NPnP) and the synthetic benchmark.
set -o pipefail
echo "[demo] === upstream example: /npnp/build/NPnP ==="
/npnp/build/NPnP || { echo "[demo] upstream NPnP example failed"; echo "[demo] RESULT: FAIL"; exit 1; }
echo "[demo] === synthetic benchmark: Newton-PnP vs OpenCV solvePnP ==="
exec /npnp/docker/build/npnp_bench "${TRIALS:-100}" "${NPTS:-12}" "${SEED:-42}"
