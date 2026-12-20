from pathlib import Path
import gzip,re
p=Path('main')
s=(p/'index.html').read_text().replace('/*QR*/',(p/'qr.min.js').read_text()).replace('/*ENCODER*/',(p/'drivers/hp1020/encode.js').read_text())
for name in ('plugin','panel'):
 s=s.replace('/*'+name.upper()+'*/',((p/'drivers/hp1020' if name=='plugin' else p)/(name+'.js')).read_text())
version=re.search(r'set\(PROJECT_VER "([0-9.]+)"\)',Path('CMakeLists.txt').read_text()).group(1)
s=s.replace('{{PROJECT_VER}}',version)
(p/'web.gz').write_bytes(gzip.compress(s.encode(),mtime=0))
