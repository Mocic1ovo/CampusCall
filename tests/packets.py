"""Wireshark Upper PDU. No invented IP/UDP headers or checksums."""
import struct,sys
from pathlib import Path
from itertools import count
r=Path(__file__).parent/'results'
def datagrams(file):
    with file.open('rb') as fp:
        while header:=fp.read(14):
            ts,src,dst,n=struct.unpack('!QHHH',header)
            payload=fp.read(n)
            assert len(payload)==n
            yield ts,src,dst,payload
def tag(k,data):
    pad=data+b'\0'*(-len(data)%4)
    return struct.pack('!HH',k,len(pad))+pad
def meta(src,dst,kind):
    ip=b'\x7f\0\0\1'
    return tag(12,kind)+tag(20,ip)+tag(21,ip)+tag(24,struct.pack('!I',3))+tag(25,struct.pack('!I',src))+tag(26,struct.pack('!I',dst))+bytes(4)
for mode in sys.argv[1:] or ['voice','video','ice','reject']:
    records=[]
    for name in 'AB':records.extend(datagrams(r/f'{mode}-{name}.udp'))
    records.sort(key=lambda x:x[0])
    assert records
    counts={}
    with (r/f'{mode}.pcap').open('wb') as fp:
        fp.write(struct.pack('<IHHIIII',0xa1b2c3d4,2,4,0,0,262144,252))
        for t,src,dst,p in records:
            if src in [15060,15062]:kind=b'sip'
            elif p[4:8]==b'\x21\x12\xa4\x42' and p[0]<4:kind=b'stun-udp'
            elif 192<=p[1]<=223:kind=b'rtcp'
            else:kind=b'rtp'
            packet=meta(src,dst,kind)+p
            counts[kind]=counts.get(kind,0)+1
            fp.write(struct.pack('<IIII',t//1000,t%1000*1000,len(packet),len(packet))+packet)
    print(mode,counts)
