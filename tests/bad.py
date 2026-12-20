import http.client,struct,pathlib
def attr(tag,key,v):
    return struct.pack('>BH',tag,len(key))+key+struct.pack('>H',len(v))+v
def request(fmt,payload,code):
    c=http.client.HTTPConnection('127.0.0.1',18632,timeout=6)
    body=struct.pack('>HHIB',0x200,2,7,1)+attr(71,b'attributes-charset',b'utf-8')+attr(72,b'attributes-natural-language',b'en')+attr(69,b'printer-uri',b'ipp://127.0.0.1:18632/ipp/print')+attr(73,b'document-format',fmt)+bytes([3])+payload
    c.request('POST','/ipp/print',body,{'Content-Type':'application/ipp'})
    data=c.getresponse().read()
    assert struct.unpack('>HHI',data[:8])==(512,code,7),data[:8]
    c.close()
p=pathlib.Path('tests/input.pwg').read_bytes()
request(b'application/pdf',b'%PDF-1.4',0x40a)
request(b'image/pwg-raster',p[:1804],0x411)
request(b'image/pwg-raster',p[:376]+bytes([255])*4+p[380:],0x411)
request(b'image/urf',b'UNIRAST',0x411)
print('Rejected PDF, truncated PWG, invalid dimensions and short URF')
