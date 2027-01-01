#!/bin/bash
# Golden test: cluster the 12-point matrix of make_matrix.py and compare the
# outputs with tests/expected.sha256.
# Usage: tests/check.sh <path to clust executable> [work dir]
H=$(cd "$(dirname "$0")" && pwd)
EXE=$1; [ -x "$EXE" ] || { echo "Usage: $0 <clust executable> [work dir]"; exit 2; }
W=${2:-$(mktemp -d)}; mkdir -p "$W"; cd "$W" || exit 2
python3 "$H/make_matrix.py" sim.bin scores.txt
rc=0
"$EXE" sim.bin r1.txt -r 1.0 --score_file scores.txt > r1.out 2>&1 || rc=1
"$EXE" sim.bin n3.txt -n 3 --score_file scores.txt > n3.out 2>&1 || rc=1
sha256sum sim.bin scores.txt r1.txt r1.out n3.txt n3.out > actual.sha256
if diff "$H/expected.sha256" actual.sha256; then
  [ $rc = 0 ] || { echo "Outputs match, but clust exited non-zero"; exit 1; }
  echo "GOLDEN OK: $(wc -l < actual.sha256) files match ($W)"
else
  echo "GOLDEN MISMATCH ($W)"; exit 1
fi
