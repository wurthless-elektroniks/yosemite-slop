# Port of the Rage Pro DirectDraw HAL texture tiler (MACXDD32.DLL, ATI 1998 driver, routine at 0xb00b3d80, tile direction)
# Compared against the SDK Knight demo tiler. The original port of that (ragepro_tile_check.py) is not
# in the repository, so tile() below rebuilds it from the bit tables in rage-pro-3dcif-sdk.md.
# Run: python3 ragepro_tile_driver.py
S8=[0x1,0x2,0x8,0x40,0x100,0x400,0x1000,0x4000,0x10000,0x40000]
T8=[0x4,0x10,0x20,0x80,0x200,0x800,0x2000,0x8000,0x20000,0x80000]
S16=[0x1,0x2,0x10,0x40,0x100,0x400,0x1000,0x4000,0x10000,0x40000]
T16=[0x4,0x8,0x20,0x80,0x200,0x800,0x2000,0x8000,0x20000,0x80000]
S32=[0x1,0x4,0x10,0x40,0x100,0x400,0x1000,0x4000,0x10000,0x40000]
T32=[0x2,0x8,0x20,0x80,0x200,0x800,0x2000,0x8000,0x20000,0x80000]
MS=[0xffffffff,0xfffffffe,0xfffffffc,0xfffffff8,0xfffffff0,0xffffffe0,0xffffffc0,0xffffff80,0xffffff00,0xfffffe00,0xfffffc00,0]
MT=[0xffffffff,0xfffffffe,0xfffffff8,0xffffffe0,0xffffff80,0xfffffe00,0xfffff800,0xffffe000,0xffff8000,0xfffe0000,0xfff80000,0]
def lut(b): return [sum(b[j] for j in range(10) if i>>j&1) for i in range(1024)]
TAB={1:(lut(S8),lut(T8),2,4,lambda lw,lh:lw>6 and lh>5),2:(lut(S16),lut(T16),1,2,lambda lw,lh:lw>5 and lh>5),4:(lut(S32),lut(T32),0,1,lambda lw,lh:lw>5 and lh>4)}
def drv_tile(B,lw,lh):
    SL,TL,ash,tpd,gf=TAB[B]
    side=min(lw,lh); esi=(1<<side)-1; ebx=(1<<lw)-1; total=(1<<lw)<<lh
    edi=esi; k=side; shift= lh if lh<lw else 0; grey=gf(lw,lh)
    if lh<lw:
        if B==1 and esi<7:
            k=min(lw,3); edi=min(ebx,7)
        elif B==2 and esi<3:
            k=min(lw,2); edi=min(ebx,3)
        hem=MS[k]&ebx
    else:
        esi>>=1; hem=MT[side]
    out={}
    for i in range(0,total,tpd):
        a=TL[(i>>lw)&esi] | SL[i&edi] | (((hem&i)<<shift)&0xffffffff)
        a>>=ash
        if grey: a^=(a&0x400)>>1
        out[i]=a
    return out,total//tpd
# Knight demo tiler (SDK sample Ati3dTile.cpp), rebuilt from the bit tables in rage-pro-3dcif-sdk.md.
# Returns {texel index: dword address} for the first texel of each dword, like drv_tile().
def tile(bpp,lw,lh):
    B=bpp//8; f={1:0,2:1,4:2}[B]; tpd=4//B
    sb=([0,1,3,6,8,10,12,14,16,18],[0,1,4,6,8,10,12,14,16,18],[0,2,4,6,8,10,12,14,16,18])[f]
    tb=([2,4,5,7,9,11,13,15,17,19],[2,3,5,7,9,11,13,15,17,19],[1,3,5,7,9,11,13,15,17,19])[f]
    side=min(lw,lh); W=1<<lw; out={}
    for i in range(0,W<<lh,tpd):
        s=i&(W-1); t=i>>lw; idx=0
        for j in range(side): idx|=((s>>j)&1)<<sb[j] | ((t>>j)&1)<<tb[j]
        if lw>lh: idx|=(s>>side)<<(2*side)
        elif lh>lw: idx|=(t>>side)<<(2*side)
        off=idx*B
        if TAB[B][4](lw,lh): off^=((off>>12)&1)<<11
        out[i]=off>>2
    return out,(W<<lh)//tpd
bad=[];diff=[];same=0
for B,bpp in ((1,8),(2,16),(4,32)):
    for lw in range(11):
        for lh in range(11):
            if (1<<lw)*(1<<lh)*B<4: continue
            o,n=drv_tile(B,lw,lh)
            if len(set(o.values()))!=n or max(o.values())>=n: bad.append((bpp,1<<lw,1<<lh))
            k,_=tile(bpp,lw,lh)
            if k!=o: diff.append((bpp,1<<lw,1<<lh))
            else: same+=1
print('driver tiler non-bijective sizes:',bad)
print('identical to Knight demo:',same,' different:',len(diff))
print(diff)

# Closed form of the driver rule, checked against drv_tile() for every size
SB={1:[0,1,3,6,8,10,12,14,16,18],2:[0,1,4,6,8,10,12,14,16,18],4:[0,2,4,6,8,10,12,14,16,18]}
TBt={1:[2,4,5,7,9,11,13,15,17,19],2:[2,3,5,7,9,11,13,15,17,19],4:[1,3,5,7,9,11,13,15,17,19]}
def closed(B,lw,lh,s,t):
    side=min(lw,lh); idx=0
    if lw>lh:
        ks=side
        if B==1 and side<3: ks=min(lw,3)
        if B==2 and side<2: ks=min(lw,2)
        for j in range(ks): idx|=((s>>j)&1)<<SB[B][j]
        for j in range(side): idx|=((t>>j)&1)<<TBt[B][j]
        idx|=(s>>ks)<<(ks+lh)
    else:
        kt=max(side-1,0)
        for j in range(side): idx|=((s>>j)&1)<<SB[B][j]
        for j in range(kt): idx|=((t>>j)&1)<<TBt[B][j]
        idx|=(t>>kt)<<(kt+lw)
    off=idx*B
    if TAB[B][4](lw,lh): off^=((off>>12)&1)<<11
    return off
bad=0
for B in (1,2,4):
    for lw in range(11):
        for lh in range(11):
            if (1<<lw)*(1<<lh)*B<4: continue
            o,_=drv_tile(B,lw,lh); W=1<<lw
            for i,a in o.items():
                if closed(B,lw,lh,i&(W-1),i>>lw)//4!=a: bad+=1; print('mismatch',B,lw,lh,i); break
print('closed form mismatching sizes:',bad)
