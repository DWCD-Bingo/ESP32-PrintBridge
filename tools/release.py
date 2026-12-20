"""Build release artifacts from an existing clean ESP-IDF build."""
from pathlib import Path
from shutil import copy2,copytree
import re,hashlib,subprocess,sys,argparse
from zipfile import ZipFile
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--out',type=Path,required=True)
p.add_argument('--key',type=Path)
a=p.parse_args()
ver=re.search(r'set\(PROJECT_VER "([0-9.]+)"\)',(root/'CMakeLists.txt').read_text()).group(1)
name='PrintBridge-v'+ver
dst=a.out.resolve()/name
dst.mkdir(exist_ok=True,parents=True)
for f in ('images','tools','docs','licenses','compatibility'): (dst/f).mkdir(exist_ok=True)
b=root/'build'
if (b/'hp1020lan.bin').read_bytes()[48:80].split(b'\0')[0].decode()!=ver:raise ValueError("Build version mismatch")
pairs={'0x0':('bootloader/bootloader.bin','bootloader.bin'),'0x8000':('partition_table/partition-table.bin','partition-table.bin'),'0x10000':('hp1020lan.bin','app.bin')}
if (root/'sign.py').is_file():
    if not a.key:raise SystemExit('Specify --key outside the source tree')
    pairs['0x507000']=('ota_data_initial.bin','ota_data_initial.bin')
    subprocess.run([sys.executable,str(root/'sign.py'),str(a.key),str(b/'hp1020lan.bin'),str(dst/(name+'.ota'))],check=True)
args=[]
for addr,(src,tgt) in pairs.items():
    copy2(b/src,dst/'images'/tgt)
    args += [addr,str(b/src)]
subprocess.run([sys.executable,'-m','esptool','--chip','esp32s3','merge_bin','-o',str(dst/(name+'-factory.bin')),'--flash_mode','dio','--flash_freq','80m','--flash_size','16MB',*args],check=True)
for path in ['LICENSE','NOTICE.md','tools/install.py','tools/setup.html','docs/INSTALL.md','docs/UPGRADE.md','compatibility/README.md','CHANGELOG.md']:
    copy2(root/path,dst/path)
copytree(root/'licenses',dst/'licenses',dirs_exist_ok=True)
(dst/'START-HERE.txt').write_text('PrintBridge '+ver+' · 试用版\n先读 docs/INSTALL.md，新板和迁移步骤不同。\\n仅适用 ESP32-S3 N16R8。\\n安装助手 tools/setup.html。请勿公开本机串口信息。\\n'.replace('\\n','\n'),encoding='utf-8')
files=sorted(x for x in dst.rglob('*') if x.is_file() and x.name!='SHA256SUMS')
(dst/'SHA256SUMS').write_text(''.join(hashlib.sha256(x.read_bytes()).hexdigest()+'  '+x.relative_to(dst).as_posix()+'\n' for x in files))
with ZipFile(dst.parent/(name+'.zip'),'w',compression=8) as z:
    for x in files+[dst/'SHA256SUMS']:z.write(x,x.relative_to(dst.parent).as_posix())
print(dst)
