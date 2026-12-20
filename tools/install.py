"""Wired install, ESP32-S3 N16R8 only. Run from the unpacked release."""
import argparse, hashlib, os, pathlib, struct, subprocess, sys, time, re

BASE=pathlib.Path(__file__).resolve().parent.parent
def check_layout(data):
    found=[]
    for magic,t,s,addr,size,name,flags in struct.iter_unpack('<HBBII16sI',data[0x8000:0x8c00]):
        if magic!=0x50aa:break
        found.append((name.rstrip(b'\0'),addr,size,t,s))
    prev=[(b'factory',0x10000,0x3f0000,0,0),(b'nvs',0x500000,0x6000,1,2),(b'phy_init',0x506000,0x1000,1,1)]
    v22=prev[:1]+[(b'hpdata',0x410000,0x20000,1,0x40)]+prev[1:]
    if data[0x10050:0x1005c].split(b'\0')[0]!=b'hp1020lan' or found not in (prev,v22):
        raise SystemExit('分区或工程不匹配。仅迁移本项目 V2.1 / V2.2 的标准布局。')
def verify():
    expected={}
    for line in (BASE/'SHA256SUMS').read_text().splitlines():
        sha,name=line.split('  ',1)
        expected[name]=sha
    for name in files.values():
        if hashlib.sha256((BASE/name).read_bytes()).hexdigest()!=expected.get(name):
            raise SystemExit('文件校验失败，请重新下载 '+name)
def run(*args,log=False):
    cmd=[sys.executable,'-m','esptool','--chip','esp32s3','--port',opts.port,'--baud',str(opts.baud),*args]
    if log:return subprocess.check_output(cmd,text=True)
    subprocess.run(cmd,check=True)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description='PrintBridge USB 安装。需要 esptool 4.14.0。')
    parser.add_argument('--port',required=True)
    parser.add_argument('--baud',type=int,default=460800)
    parser.add_argument('--mode',choices=['new','migrate'],required=True)
    opts=parser.parse_args()
    files={'0x0':'images/bootloader.bin','0x8000':'images/partition-table.bin','0x10000':'images/app.bin'}
    if (BASE/'images/ota_data_initial.bin').exists():files['0x507000']='images/ota_data_initial.bin'
    verify()
    info=run('flash_id',log=True)
    if 'ESP32-S3' not in info or not re.search(r'Detected flash size:\s*16MB',info,re.I):
        raise SystemExit('请确认 ESP32-S3、16MB Flash 和 8MB 八线 PSRAM。未写入。')
    print('请先确认使用 N16R8 且未启用 Flash 加密、Secure Boot。')
    if opts.mode=='new':
        print('新装模式将清空整块开发板，原程序、Wi-Fi 和数据都会丢失。')
        if input('仅限可清空的新板，输入 ERASE 确认 > ')!='ERASE':raise SystemExit(1)
        run('erase_flash')
    else:
        backup=pathlib.Path.cwd()/time.strftime('private-backup-%Y%m%d-%H%M%S.bin')
        if backup.exists():raise SystemExit('备份文件已存在')
        os.umask(0o077)
        run('read_flash','0x0','0x1000000',str(backup))
        if backup.stat().st_size!=16777216:raise SystemExit('备份不完整，未写入')
        print('备份可能含有密码，请勿分享。',backup)
        check_layout(backup.read_bytes())
        if input('已检查分区。输入 INSTALL 更换固件并保留配网区域 > ')!='INSTALL':raise SystemExit(1)
    pairs=[value for addr,name in files.items() for value in (addr,str(BASE/name))]
    run('write_flash','--flash_mode','dio','--flash_freq','80m','--flash_size','16MB',*pairs)
    print('写入完成。打开 tools/setup.html 读取热点和网页访问码。')
