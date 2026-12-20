set -eu
cat main/drivers/hp1020/encode.js tests/large.js | node
cc -O2 tests/large.c main/drivers/hp1020/jbig_ar.c -o tests/large
tests/large <tests/full.raw >tests/board.zjs
cmp tests/web.zjs tests/board.zjs
wc -c tests/board.zjs
