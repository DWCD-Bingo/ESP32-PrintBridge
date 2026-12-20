from pathlib import Path
import gzip
p=Path('main')
s=(p/'index.html').read_text().replace('/*ENCODER*/',(p/'drivers/hp1020/encode.js').read_text())
for name in ('plugin','panel'):
 s=s.replace('/*'+name.upper()+'*/',((p/'drivers/hp1020' if name=='plugin' else p)/(name+'.js')).read_text())
(p/'web.gz').write_bytes(gzip.compress(s.encode(),mtime=0))
