#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 package.py
cc -Wall -Wextra -Werror tests/identity.c -o tests/identity
tests/identity
node tests/web.cjs "$@"
node tests/panel.cjs "$@"
bash tests/run.sh
bash tests/large.sh
