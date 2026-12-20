#!/bin/bash
set -eu
cc -O2 -Wall main/ipp.c main/drivers/hp1020/{raster,jbig_ar}.c -o tests/server
cc tests/make.c -lcups -o tests/make
tests/make 0 sgray_8 >tests/input.pwg
tests/make 1 sgray_8 >tests/input.urf
tests/server & pid=$!
trap 'kill $pid' EXIT
python3 - <<'PY'
import socket,time
deadline=time.monotonic()+10
while True:
    try:
        with socket.create_connection(('127.0.0.1',18632),timeout=.5):break
    except OSError:
        if time.monotonic()>deadline:raise
        time.sleep(.1)
PY
kill -0 "$pid"
url=ipp://127.0.0.1:18632/ipp/print
t=/usr/share/cups/ipptool
ipptool -t "$url" "$t/get-printer-attributes.test"
for f in urf pwg;do
 ipptool -T 8 -C -t -f tests/input.$f "$url" "$t/print-job-and-wait.test"
 ipptool -T 8 -L -t -f tests/input.$f "$url" "$t/create-job.test"
done
for i in 3 5 7;do cmp tests/job-1.zjs tests/job-$i.zjs; cmp tests/job-2.zjs tests/job-$((i+1)).zjs;done
echo "Matched both pages in all four submissions"
tests/make 0 black_1 >tests/mono.pwg
ipptool -T 8 -t -f tests/mono.pwg "$url" "$t/print-job-and-wait.test"
cmp tests/job-1.zjs tests/job-9.zjs
cmp tests/job-2.zjs tests/job-10.zjs
echo "Matched monochrome PWG"
python3 tests/bad.py
cc -O2 tests/golden.c main/drivers/hp1020/jbig_ar.c -o tests/golden
tail -c 89600 tests/pattern.pbm | tests/golden >tests/out
cmp tests/out tests/pattern.foo2zjs.zjs
echo "Golden bytes matched"
