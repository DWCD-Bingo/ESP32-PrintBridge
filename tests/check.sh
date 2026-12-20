#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 package.py
cc -Wall -Wextra -Werror tests/identity.c -o tests/identity
tests/identity
for unit in known portal;do
 cc -Wall -Wextra -Werror "tests/$unit.c" -o "tests/$unit"
 "tests/$unit"
done
node tests/web.cjs "$@"
node tests/panel.cjs "$@"
python3 tests/regressions.py "$@"
bash tests/run.sh
bash tests/large.sh
