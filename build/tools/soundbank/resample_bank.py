#!/usr/bin/env python3
"""Resample the mono sounds of CombinedAudio.bin above TARGET Hz to TARGET Hz DSP-ADPCM (Old 3DS sound bank).

usage: resample_bank.py IN.bin OUT.bin DSP_TOOL [TARGET=22050]   (needs ffmpeg with soxr and numpy)
"""
import sys, struct, subprocess, os, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fsb import *
BANK, OUT, DSP = sys.argv[1], sys.argv[2], os.path.abspath(sys.argv[3])
TARGET = int(sys.argv[4]) if len(sys.argv) > 4 else 22050
T = tempfile.mkdtemp(prefix='soundbank')
d = open(BANK, 'rb').read(); ents, base = parse_bank(d)
def run(*a): subprocess.run([DSP if x == './dsp' else x for x in a], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
def pad32(b): return b+b'\0'*((-len(b))%32)
stats=dict(conv=0,keep=0,saved=0)
newblobs={}
for idx,(h,o,sz) in enumerate(ents):
    b=d[base+o:base+o+sz]; i=parse_fsb(b)
    if i['ch']!=1 or i['mode'] not in (2,6) or i['rate']<=TARGET:
        newblobs[idx]=b; stats['keep']+=1; continue
    # decode to pcm
    if i['mode']==6:
        coef=[c for ty,c in i['chunks'] if ty==7][0]
        open(T+'/a.bin','wb').write(i['data']); open(T+'/c.bin','wb').write(coef[:32])
        run('./dsp','dec',T+'/a.bin',T+'/c.bin',str(i['samples']),T+'/p.pcm')
    else:
        open(T+'/p.pcm','wb').write(i['data'][:i['samples']*2])
    run('ffmpeg','-y','-f','s16le','-ar',str(i['rate']),'-ac','1','-i',T+'/p.pcm','-af','aresample=resampler=soxr:precision=28','-ar',str(TARGET),'-f','s16le',T+'/r.pcm')
    pcm=open(T+'/r.pcm','rb').read(); n=len(pcm)//2
    if n<1: newblobs[idx]=b; stats['keep']+=1; continue
    run('./dsp','enc',T+'/r.pcm',T+'/e.bin',T+'/ec.bin',T+'/ps.bin')
    adp=open(T+'/e.bin','rb').read(); cf=open(T+'/ec.bin','rb').read(); ps=open(T+'/ps.bin','rb').read()[0]
    ratio=n/i['samples']; chunks=[]; havefreq=False; loopstart=0
    for ty,c in i['chunks']:
        if ty==2: chunks.append([2,struct.pack('<I',TARGET)]); havefreq=True
        elif ty==3:
            ls,le=struct.unpack('<2I',c); nls=min(n-1,int(round(ls*ratio))); nle=min(n-1,int(round((le+1)*ratio))-1) if le>0 else 0
            chunks.append([3,struct.pack('<2I',nls,max(nle,nls))]); loopstart=nls
        elif ty==7: pass
        else: chunks.append([ty,c])
    lps=adp[(loopstart//14)*8] if loopstart//14*8<len(adp) else ps
    coefchunk=cf+struct.pack('>7h',0,ps,0,0,lps,0,0)
    # keep chunk ordering: freq(2), loop(3), coef(7)
    chunks=[c for c in chunks if c[0]<7]+[[7,coefchunk]]
    chunks.sort(key=lambda c:c[0])
    ni=dict(i); ni['mode']=6; ni['samples']=n; ni['chunks']=chunks; ni['data']=pad32(adp); ni['rest']=b''
    if not havefreq: ni['freqcode']=RF[TARGET]
    # align header region to 32 by padding names
    blob=build_fsb(ni)
    hdrlen=len(blob)-len(ni['data'])
    if hdrlen%32:
        ni['names']=ni['names']+b'\0'*((-hdrlen)%32); blob=build_fsb(ni)
    assert len(blob)%32==0
    chk=parse_fsb(blob); assert chk['samples']==n and chk['rate']==TARGET and chk['mode']==6
    newblobs[idx]=blob; stats['conv']+=1; stats['saved']+=len(b)-len(blob)
# assemble preserving original physical order
order=sorted(range(len(ents)),key=lambda k:ents[k][1])
off=0; newents=[None]*len(ents); body=b''
parts=[]
for k in order:
    blob=newblobs[k]; newents[k]=(ents[k][0],off,len(blob)); parts.append(blob); off+=len(blob)
hdr=struct.pack('<I',len(ents))+b''.join(struct.pack('<3I',*e) for e in newents)
out=hdr+b''.join(parts)
open(OUT,'wb').write(out)
print(stats,'old',len(d),'new',len(out))
