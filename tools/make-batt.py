# SSDT-BATT.aml: macOS-only _BIF for BAT1 that skips the SMBus name/serial reads macOS cannot do.
# Usage: python3 make-batt.py DSDT.aml
# Pairs with an OpenCore ACPI patch renaming the BIOS's BAT1._BIF to XBIF; other systems still get XBIF.
import struct,sys
def pkg(b):
    n=len(b)
    if n+1<64:return bytes([n+1])+b
    n+=2;assert n<4096;return bytes([0x40|n&15,n>>4])+b
d=open(sys.argv[1],'rb').read()
F=b'\x14\x43\x07_BIF\x00';assert d.count(F)==1 and 0x119e1<d.index(F)<0x119e1+1176 and b'XBIF' not in d
ec=lambda f:b'\\\x2f\x05_SB_PCI0LPCBEC0_'+f
idx=lambda n:b'\x88PBIF'+(bytes([n]) if n<2 else b'\x0a'+bytes([n]))+b'\x00'
mul=lambda f,n:b'\x77'+ec(f)+b'\x0a\x0a\x60'+b'\x70\x60'+idx(n)
txt=lambda s,n:b'\x70\x0d'+s+b'\0'+idx(n)
ok=mul(b'BTDC',1)+mul(b'BFCC',2)+b'\x70'+ec(b'BTDV')+b'\x60\x70\x60'+idx(4)+txt(b'VJS123',9)+txt(b'0',10)+txt(b'LION',11)+txt(b'VAIO',12)
body=b'\xa0'+pkg(b'_OSI\x0dDarwin\0'+b'\xa0'+pkg(b'ECOK'+ok)+b'\xa4PBIF')+b'\xa4XBIF'
b=b'\x10'+pkg(b'\\.'+b'_SB_BAT1'+b'\x14'+pkg(b'_BIF\x00'+body))
h=struct.pack('<4sIBB6s8sI4sI',b'SSDT',36+len(b),2,0,b'VJSHAK',b'Battery\0',0,b'INTL',0x20200925)
x=bytearray(h+b);x[9]=(-sum(x))&255;assert sum(x)&255==0;open('SSDT-BATT.aml','wb').write(x)
