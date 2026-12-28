# SSDT-PS2K.aml: VoodooPS2 setting (RMCF): wait 500 ms on wake before talking to the keyboard. Other systems ignore it.
# Usage: python3 make-kbd.py DSDT.aml
import struct,sys
def pkg(b):
    n=len(b)
    if n+1<64:return bytes([n+1])+b
    n+=2;assert n<4096;return bytes([0x40|n&15,n>>4])+b
d=open(sys.argv[1],'rb').read();assert d.count(b'PS2K\x08_HID')==1 and b'RMCF' not in d
s=lambda t:b'\x0d'+t+b'\0'
arr=lambda *e:b'\x12'+pkg(bytes([len(e)])+b''.join(e))
b=b'\x10'+pkg(b'\\\x2f\x04_SB_PCI0LPCBPS2K'+b'\x08RMCF'+arr(s(b'Controller'),arr(s(b'WakeDelay'),b'\x0b'+struct.pack('<H',500))))
h=struct.pack('<4sIBB6s8sI4sI',b'SSDT',36+len(b),2,0,b'VJSHAK',b'PS2Wake\0',0,b'INTL',0x20200925)
x=bytearray(h+b);x[9]=(-sum(x))&255;assert sum(x)&255==0;open('SSDT-PS2K.aml','wb').write(x);print(len(x),x[36:].hex(' '))
