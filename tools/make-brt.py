# SSDT-BRT.aml: brightness keys (Fn+F5/F6) on macOS. The BIOS reports them only to Windows 8 or newer.
# Pairs with OpenCore ACPI patches renaming EC0._Q8E/_Q8F/_Q94 to XQ8E/XQ8F/XQ94; other systems still get those.
# VoodooPS2 turns Notify(PS2K,0x0405/0x0406) into brightness down/up. _Q94 is used only if _Q8E/_Q8F never fire.
# Usage: python3 make-brt.py DSDT.aml
import struct,sys
def pkg(b):
    n=len(b)
    if n+1<64:return bytes([n+1])+b
    n+=2;assert n<4096;return bytes([0x40|n&15,n>>4])+b
d=open(sys.argv[1],'rb').read()
for m in (b'_Q8E\0',b'_Q8F\0',b'_Q94\0'):assert d.count(m)==1 and b'X'+m[1:4] not in d
assert b'BKSN' not in d and d.count(b'HKDA')==2
note=lambda v:b'\x86\\\x2f\x04_SB_PCI0LPCBPS2K\x0b'+struct.pack('<H',v)
darwin=lambda b:b'\xa0'+pkg(b'_OSI\x0dDarwin\0'+b)
meth=lambda n,b:b'\x14'+pkg(n+b'\0'+b)
seen=b'\x70\x01BKSN'
key=lambda c,v:b'\xa0'+pkg(b'\x93\x60\x0a'+bytes([c])+note(v))
q94=darwin(b'\x70HKDA\x60'+b'\xa0'+pkg(b'\x92BKSN'+key(0x85,0x405)+key(0x86,0x406)))+b'\xa4XQ94'
body=b'\x08BKSN\x00'+meth(b'_Q8E',darwin(seen+note(0x406)+b'\xa4\x00')+b'XQ8E')+meth(b'_Q8F',darwin(seen+note(0x405)+b'\xa4\x00')+b'XQ8F')+meth(b'_Q94',q94)
b=b'\x10'+pkg(b'\\\x2f\x04_SB_PCI0LPCBEC0_'+body)
h=struct.pack('<4sIBB6s8sI4sI',b'SSDT',36+len(b),2,0,b'VJSHAK',b'BRT\0\0\0\0\0',0,b'INTL',0x20200925)
x=bytearray(h+b);x[9]=(-sum(x))&255;assert sum(x)&255==0;open('SSDT-BRT.aml','wb').write(x);print(len(x));print(x[36:].hex(' '))
