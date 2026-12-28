# Builds SSDT-TPDX.aml: a macOS-only copy of the VAIO's own TPD0 touchpad device.
# Usage: python3 make-touch.py DSDT.aml   (offsets match the BIOS this was built on; it stops if they do not)
import struct,sys
def pkg(b):
    n=len(b)
    if n+1<64:return bytes([n+1])+b
    n+=2;assert n<4096;return bytes([0x40|n&15,n>>4])+b
d=open(sys.argv[1],'rb').read();o=0x18357;t=bytearray(d[o:o+633]);assert t[:8]==b'\x5b\x82\x47\x27TPD0'
def rep(a,b):
    global t
    assert t.count(a)==1 and len(a)==len(b),a;t=bytearray(bytes(t).replace(a,b))
rep(b'TPD0',b'TPDX')
rep(b'\xa0\x12\x95OSYS\x0b\xdc\x07SRXO',b'\xa0\x12\x95OSYS\x0b\x00\x00SRXO')
rep(b'\xa0\x0e\x95OSYS\x0b\xdc\x07\xa4SBFI',b'\xa0\x0e\x95OSYS\x0b\x00\x00\xa4SBFI')
dar=b'\xa0'+pkg(b'_OSI\x0dDarwin\0\xa4\x0a\x0f')+b'\xa4\x00'
i=t.index(b'\x14\x1c_STA\x00')
body=bytes(t[i+7:i+29]);assert body.startswith(b'\xa0\x13\x90\x92\x93TPDT') and body.endswith(b'\xa4\x00'),body
t[i+7:i+29]=dar+b'\xa3'*(22-len(dar));assert len(t)==633
b=b'\x10'+pkg(b'\\\x2f\x03_SB_PCI0I2C0'+bytes(t))
h=struct.pack('<4sIBB6s8sI4sI',b'SSDT',36+len(b),2,0,b'VJSHAK',b'TouchPad',0,b'INTL',0x20200925)
x=bytearray(h+b);x[9]=(-sum(x))&255;assert sum(x)&255==0
open('SSDT-TPDX.aml','wb').write(x)
