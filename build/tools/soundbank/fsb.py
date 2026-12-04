import struct
FR={1:8000,2:11000,3:11025,4:16000,5:22050,6:24000,7:32000,8:44100,9:48000}
RF={v:k for k,v in FR.items()}
BANK=None  # set by the caller
def parse_bank(d):
    n=struct.unpack_from('<I',d,0)[0]; base=4+12*n
    ents=[list(struct.unpack_from('<3I',d,4+12*k)) for k in range(n)]
    return ents,base
def parse_fsb(b):
    magic,ver,ns,shs,nts,ds,mode=struct.unpack_from('<4s6I',b,0); assert magic==b'FSB5' and ns==1
    hdr=0x3c if ver==1 else 0x40
    s=struct.unpack_from('<Q',b,hdr)[0]
    info=dict(ver=ver,mode=mode,hdrbytes=b[:hdr],freqcode=(s>>1)&0xf,ch=((s>>5)&1)+1,dataoff=(s>>6)&0xfffffff,samples=s>>34,chunks=[])
    p=hdr+8; nxt=s&1
    while nxt:
        c=struct.unpack_from('<I',b,p)[0]; nxt=c&1; sz=(c>>1)&0xffffff; ty=c>>25
        info['chunks'].append([ty,b[p+4:p+4+sz]]); p+=4+sz
    assert p==hdr+shs, (p,hdr,shs)
    info['names']=b[hdr+shs:hdr+shs+nts]
    info['data']=b[hdr+shs+nts:hdr+shs+nts+ds]
    info['rest']=b[hdr+shs+nts+ds:]
    f=FR.get(info['freqcode'],0)
    for ty,c in info['chunks']:
        if ty==2: f=struct.unpack('<I',c)[0]
    info['rate']=f
    return info
def build_fsb(info):
    chunks=info['chunks']; fc=info['freqcode']
    s=(1 if chunks else 0)|(fc<<1)|((info['ch']-1)<<5)|(info['dataoff']<<6)|(info['samples']<<34)
    sh=struct.pack('<Q',s)
    for i,(ty,c) in enumerate(chunks):
        sh+=struct.pack('<I',(1 if i<len(chunks)-1 else 0)|(len(c)<<1)|(ty<<25))+c
    h=bytearray(info['hdrbytes']); struct.pack_into('<4I',h,12,len(sh),len(info['names']),len(info['data']),info['mode'])
    return bytes(h)+sh+info['names']+info['data']+info['rest']
