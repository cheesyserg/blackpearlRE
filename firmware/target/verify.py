"""Reject layout changes outside the fixed C slots, then seal the CPU record."""
from pathlib import Path
import struct
import hashlib
import sys

target=Path(__file__).resolve().parent
standalone=sys.argv[1:]==['--standalone']
stock=None if standalone else (target.parent/'stock.bin').read_bytes()
image=bytearray((target/'unsealed.bin').read_bytes())
def require(ok,msg):
    if not ok: raise ValueError(msg)
require(len(image)==0x40000,'image size')
if not standalone: require(hashlib.sha256(stock).hexdigest()=='5a5582b20275d0f77f2ca8f36a9056e0a5fe28f35a44a96eaca4e92214a8c531','wrong reference assembly')
from layout import slots
unchanged=hashlib.sha256()
pos=0
for start,end in slots+[(len(image),len(image))]:
    require(pos<=start<=end,'overlapping slots')
    unchanged.update(image[pos:start])
    if not standalone and image[pos:start]!=stock[pos:start]:
        raise ValueError('unexpected byte at %#x'%next(i for i in range(pos,start) if stock[i]!=image[i]))
    pos=end
require(unchanged.hexdigest()=='186806803c05137146db0d40351adbcae7b0fb01a381ded711df8c9cff4cbe19','fixed bytes differ from Black Pearl 0.5')
vectors=struct.unpack_from('<43I',image,0x1500)
require(vectors[24]==0x480036d8 and vectors[34]==0x480035e4,'interrupt table')
def word(p):return struct.unpack_from('<I',image,p)[0]
require(word(0x24)==0x48000000 and word(0x28)==0x1f0d0,'CPU layout')
require(sum(image[0x37000:0x37047])==word(0x5c),'EXT checksum')
struct.pack_into('<I',image,0x2c,0)
struct.pack_into('<I',image,0x2c,sum(image[:word(0x28)]))
require(sum(image[:44])+sum(image[48:word(0x28)])==word(44),'CPU checksum')
(target/'black-pearl-hybrid.bin').write_bytes(image)
print('Verified reset, vectors, retained ranges, CPU and EXT. CPU sum %#x'%word(44))
print('SHA256',hashlib.sha256(image).hexdigest())
