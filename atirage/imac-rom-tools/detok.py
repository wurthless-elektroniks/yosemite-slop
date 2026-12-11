#!/usr/bin/env python3
"""Minimal IEEE 1275 FCode detokenizer (enough for driver archaeology).

usage: detok.py image.fc > out.fth
Prints one line per token with its byte offset; definitions start a new block.
User tokens are named tNNN (hex) unless named-token/external-token gives a name.
"""
import sys, struct

T1 = {0x00:'end0',0x10:'b(lit)',0x11:"b(')",0x12:'b(")',0x13:'bbranch',0x14:'b?branch',0x15:'b(loop)',
0x16:'b(+loop)',0x17:'b(do)',0x18:'b(?do)',0x19:'i',0x1a:'j',0x1b:'b(leave)',0x1c:'b(of)',0x1d:'execute',
0x1e:'+',0x1f:'-',0x20:'*',0x21:'/',0x22:'mod',0x23:'and',0x24:'or',0x25:'xor',0x26:'invert',0x27:'lshift',
0x28:'rshift',0x29:'>>a',0x2a:'/mod',0x2b:'u/mod',0x2c:'negate',0x2d:'abs',0x2e:'min',0x2f:'max',0x30:'>r',
0x31:'r>',0x32:'r@',0x33:'exit',0x34:'0=',0x35:'0<>',0x36:'0<',0x37:'0<=',0x38:'0>',0x39:'0>=',0x3a:'<',
0x3b:'>',0x3c:'=',0x3d:'<>',0x3e:'u>',0x3f:'u<=',0x40:'u<',0x41:'u>=',0x42:'>=',0x43:'<=',0x44:'between',
0x45:'within',0x46:'drop',0x47:'dup',0x48:'over',0x49:'swap',0x4a:'rot',0x4b:'-rot',0x4c:'tuck',0x4d:'nip',
0x4e:'pick',0x4f:'roll',0x50:'?dup',0x51:'depth',0x52:'2drop',0x53:'2dup',0x54:'2over',0x55:'2swap',
0x56:'2rot',0x57:'2/',0x58:'u2/',0x59:'2*',0x5a:'/c',0x5b:'/w',0x5c:'/l',0x5d:'/n',0x5e:'ca+',0x5f:'wa+',
0x60:'la+',0x61:'na+',0x62:'char+',0x63:'wa1+',0x64:'la1+',0x65:'cell+',0x66:'chars',0x67:'/w*',0x68:'/l*',
0x69:'cells',0x6a:'on',0x6b:'off',0x6c:'+!',0x6d:'@',0x6e:'l@',0x6f:'w@',0x70:'<w@',0x71:'c@',0x72:'!',
0x73:'l!',0x74:'w!',0x75:'c!',0x76:'2@',0x77:'2!',0x78:'move',0x79:'fill',0x7a:'comp',0x7b:'noop',
0x7c:'lwsplit',0x7d:'wljoin',0x7e:'lbsplit',0x7f:'bljoin',0x80:'wbflip',0x81:'upc',0x82:'lcc',0x83:'pack',
0x84:'count',0x85:'body>',0x86:'>body',0x87:'fcode-revision',0x88:'span',0x89:'unloop',0x8a:'expect',
0x8b:'alloc-mem',0x8c:'free-mem',0x8d:'key?',0x8e:'key',0x8f:'emit',0x90:'type',0x91:'(cr',0x92:'cr',
0x93:'#out',0x94:'#line',0x95:'hold',0x96:'<#',0x97:'u#>',0x98:'sign',0x99:'u#',0x9a:'u#s',0x9b:'u.',
0x9c:'u.r',0x9d:'.',0x9e:'.r',0x9f:'.s',0xa0:'base',0xa1:'convert',0xa2:'$number',0xa3:'digit',0xa4:'-1',
0xa5:'0',0xa6:'1',0xa7:'2',0xa8:'3',0xa9:'bl',0xaa:'bs',0xab:'bell',0xac:'bounds',0xad:'here',0xae:'aligned',
0xaf:'wbsplit',0xb0:'bwjoin',0xb1:'b(<mark)',0xb2:'b(>resolve)',0xb3:'set-token-table',0xb4:'set-table',
0xb5:'new-token',0xb6:'named-token',0xb7:'b(:)',0xb8:'b(value)',0xb9:'b(variable)',0xba:'b(constant)',
0xbb:'b(create)',0xbc:'b(defer)',0xbd:'b(buffer:)',0xbe:'b(field)',0xbf:'b(code)',0xc0:'instance',
0xc2:'b(;)',0xc3:'b(to)',0xc4:'b(case)',0xc5:'b(endcase)',0xc6:'b(endof)',0xc7:'#',0xc8:'#s',0xc9:'#>',
0xca:'external-token',0xcb:'$find',0xcc:'offset16',0xcd:'evaluate',0xd0:'c,',0xd1:'w,',0xd2:'l,',0xd3:',',
0xd4:'um*',0xd5:'um/mod',0xd8:'d+',0xd9:'d-',0xda:'get-token',0xdb:'set-token',0xdc:'state',0xdd:'compile,',
0xde:'behavior',0xf0:'start0',0xf1:'start1',0xf2:'start2',0xf3:'start4',0xfc:'ferror',0xfd:'version1',
0xfe:'4-byte-id',0xff:'end1'}
T2 = {0x102:'my-address',0x103:'my-space',0x104:'memmap',0x105:'free-virtual',0x106:'>physical',
0x10f:'my-params',0x110:'property',0x111:'encode-int',0x112:'encode+',0x113:'encode-phys',
0x114:'encode-string',0x115:'encode-bytes',0x116:'reg',0x117:'intr',0x118:'driver',0x119:'model',
0x11a:'device-type',0x11b:'parse-2int',0x11c:'is-install',0x11d:'is-remove',0x11e:'is-selftest',
0x11f:'new-device',0x120:'diagnostic-mode?',0x121:'display-status',0x122:'memory-test-suite',
0x123:'group-code',0x124:'mask',0x125:'get-msecs',0x126:'ms',0x127:'finish-device',0x128:'decode-phys',
0x150:'#lines',0x151:'#columns',0x152:'line#',0x153:'column#',0x154:'inverse?',0x155:'inverse-screen?',
0x156:'frame-buffer-busy?',0x157:'draw-character',0x158:'reset-screen',0x159:'toggle-cursor',
0x15a:'erase-screen',0x15b:'blink-screen',0x15c:'invert-screen',0x15d:'insert-characters',
0x15e:'delete-characters',0x15f:'insert-lines',0x160:'delete-lines',0x161:'draw-logo',
0x162:'frame-buffer-adr',0x163:'screen-height',0x164:'screen-width',0x165:'window-top',0x166:'window-left',
0x16a:'default-font',0x16b:'set-font',0x16c:'char-height',0x16d:'char-width',0x16e:'>font',
0x16f:'fontbytes',0x170:'fb1-draw-character',0x17d:'fb1-install',0x180:'fb8-draw-character',
0x181:'fb8-reset-screen',0x182:'fb8-toggle-cursor',0x183:'fb8-erase-screen',0x184:'fb8-blink-screen',
0x185:'fb8-invert-screen',0x186:'fb8-insert-characters',0x187:'fb8-delete-characters',
0x188:'fb8-insert-lines',0x189:'fb8-delete-lines',0x18a:'fb8-draw-logo',0x18b:'fb8-install',
0x1a4:'mac-address',0x201:'device-name',0x202:'my-args',0x203:'my-self',0x204:'find-package',
0x205:'open-package',0x206:'close-package',0x207:'find-method',0x208:'call-package',0x209:'$call-parent',
0x20a:'my-parent',0x20b:'ihandle>phandle',0x20d:'my-unit',0x20e:'$call-method',0x20f:'$open-package',
0x210:'processor-type',0x211:'firmware-version',0x212:'fcode-version',0x213:'alarm',0x214:'(is-user-word)',
0x215:'suspend-fcode',0x216:'abort',0x217:'catch',0x218:'throw',0x219:'user-abort',
0x21a:'get-my-property',0x21b:'decode-int',0x21c:'decode-string',0x21d:'get-inherited-property',
0x21e:'delete-property',0x21f:'get-package-property',0x220:'cpeek',0x221:'wpeek',0x222:'lpeek',
0x223:'cpoke',0x224:'wpoke',0x225:'lpoke',0x226:'lwflip',0x227:'lbflip',0x228:'lbflips',0x229:'adr-mask',
0x230:'rb@',0x231:'rb!',0x232:'rw@',0x233:'rw!',0x234:'rl@',0x235:'rl!',0x236:'wbflips',0x237:'lwflips',
0x23b:'child',0x23c:'peer',0x23d:'next-property',0x23e:'byte-load',0x23f:'set-args',
0x240:'left-parse-string'}

DEFS = {0xb7:':',0xb8:'value',0xb9:'variable',0xba:'constant',0xbb:'create',0xbc:'defer',0xbd:'buffer:',
        0xbe:'field'}

def detok(d, out=sys.stdout):
    names = {}
    p = 0; off16 = True; depth = 0
    def tok():
        nonlocal p
        b = d[p]; p += 1
        if 1 <= b <= 0x0f:
            b = (b << 8) | d[p]; p += 1
        return b
    def name(t):
        return names.get(t) or T1.get(t) or T2.get(t) or ('t%03x' % t)
    def soff():
        nonlocal p
        if off16:
            v = struct.unpack('>h', d[p:p+2])[0]; p += 2
        else:
            v = struct.unpack('b', d[p:p+1])[0]; p += 1
        return v
    line = []; lstart = 0
    def flush():
        nonlocal line
        if line: out.write('%05x  %s%s\n' % (lstart, '  ' * depth, ' '.join(line)))
        line = []
    while p < len(d):
        at = p
        if not line: lstart = at
        t = tok()
        if t in (0xf0, 0xf1, 0xf2, 0xf3):
            hdr = d[p:p+7]; p += 7
            flush(); out.write('%05x  %s  format=%02x checksum=%04x length=%x\n' % (at, T1[t], hdr[0],
                      struct.unpack('>H', hdr[1:3])[0], struct.unpack('>I', hdr[3:7])[0]))
            continue
        if t == 0xcc:
            off16 = True; line.append('offset16'); continue
        if t == 0x10:
            v = struct.unpack('>I', d[p:p+4])[0]; p += 4
            line.append('h#%x' % v if v > 9 else str(v)); continue
        if t == 0x11:
            line.append("['] " + name(tok())); continue
        if t == 0x12:
            n = d[p]; s = d[p+1:p+1+n]; p += 1 + n
            if all(32 <= c < 127 for c in s): line.append('" %s"' % s.decode())
            else: line.append('"(%s)' % s.hex(' '))
            continue
        if t in (0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1c, 0xc6):
            o = soff(); line.append('%s[->%05x]' % (T1[t], at + 1 + o)); continue
        if t in (0xb5, 0xb6, 0xca):
            nm = None
            if t != 0xb5:
                n = d[p]; nm = d[p+1:p+1+n].decode('latin1'); p += 1 + n
            fc = tok()
            names[fc] = nm or ('t%03x' % fc)
            flush()
            kind = d[p]; p += 1
            kw = DEFS.get(kind, '?%02x' % kind)
            out.write('%05x  %s%s %s%s\n' % (at, '  ' * depth, kw, names[fc],
                      '' if t == 0xb5 else '   \\ ' + T1[t]))
            lstart = p
            if kind == 0xb7: depth = 1
            continue
        if t == 0xc2:
            line.append(';'); flush(); depth = 0; continue
        if t == 0xc3:
            line.append('to ' + name(tok())); continue
        if t in (0x00, 0xff):
            line.append(T1[t]); flush(); out.write('--- end at %05x\n' % p); return p
        line.append(name(t))
        if t in (0x92,):
            pass
    flush()
    return p

if __name__ == '__main__':
    d = open(sys.argv[1], 'rb').read()
    detok(d)
