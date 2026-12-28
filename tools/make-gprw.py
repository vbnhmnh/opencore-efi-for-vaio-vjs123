# SSDT-GPRW.aml: on macOS, devices on GPE 0x6D (XHC, XDCI, HDAS, GLAN, CNVW) may not wake the machine; it woke at once otherwise.
# Pairs with an OpenCore ACPI patch renaming the BIOS's GPRW to XPRW; other systems and other GPEs still get XPRW.
# Usage: python3 make-gprw.py DSDT.aml
import struct,sys
def pkg(b):
    n=len(b)
    if n+1<64:return bytes([n+1])+b
    n+=2;assert n<4096;return bytes([0x40|n&15,n>>4])+b
d=open(sys.argv[1],'rb').read();assert d.count(b'\x14\x40\x06GPRW\x02')==1 and d.count(b'GPRW\x02')==1 and b'XPRW' not in d
no=b'\xa0'+pkg(b'\x93\x68\x0a\x6d'+b'\xa4\x12'+pkg(b'\x02\x0a\x6d\x00'))
body=b'\xa0'+pkg(b'_OSI\x0dDarwin\0'+no)+b'\xa4XPRW\x68\x69'
b=b'\x10'+pkg(b'\\\x00'+b'\x14'+pkg(b'GPRW\x02'+body))
h=struct.pack('<4sIBB6s8sI4sI',b'SSDT',36+len(b),2,0,b'VJSHAK',b'GPRW\0\0\0\0',0,b'INTL',0x20200925)
x=bytearray(h+b);x[9]=(-sum(x))&255;assert sum(x)&255==0;open('SSDT-GPRW.aml','wb').write(x);print(len(x),x[36:].hex(' '))
