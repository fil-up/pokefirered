"""Headless mGBA (libretro) harness for the FireRed quiz hack. Scratch test tool."""
import ctypes as C, struct, subprocess, os, zlib
CORE='/usr/lib/x86_64-linux-gnu/libretro/mgba_libretro.so'
import os
GAME=os.environ.get('QUIZ_GAME_DIR') or os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..','..'))
BTN=dict(B=0,SELECT=2,START=3,UP=4,DOWN=5,LEFT=6,RIGHT=7,A=8,L=10,R=11)
class GameInfo(C.Structure): _fields_=[('path',C.c_char_p),('data',C.c_void_p),('size',C.c_size_t),('meta',C.c_char_p)]
class MemDesc(C.Structure): _fields_=[('flags',C.c_uint64),('ptr',C.c_void_p),('offset',C.c_size_t),('start',C.c_size_t),('select',C.c_size_t),('disconnect',C.c_size_t),('len',C.c_size_t),('addrspace',C.c_char_p)]
class MemMap(C.Structure): _fields_=[('descriptors',C.POINTER(MemDesc)),('num',C.c_uint)]
class Var(C.Structure): _fields_=[('key',C.c_char_p),('value',C.c_char_p)]
ENVCB=C.CFUNCTYPE(C.c_bool,C.c_uint,C.c_void_p)
VIDCB=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_size_t)
AUDCB=C.CFUNCTYPE(None,C.c_int16,C.c_int16)
AUDBCB=C.CFUNCTYPE(C.c_size_t,C.c_void_p,C.c_size_t)
POLLCB=C.CFUNCTYPE(None)
INCB=C.CFUNCTYPE(C.c_int16,C.c_uint,C.c_uint,C.c_uint,C.c_uint)

CHARMAP={0x00:' ',0xAB:'!',0xAC:'?',0xAD:'.',0xAE:'-',0xB0:'…',0xB1:'“',0xB2:'”',0xB3:'‘',0xB4:"'",0xB5:'♂',0xB6:'♀',0xB7:'$',0xB8:',',0xB9:'×',0xBA:'/',0xF0:':',0x5B:'%',0x5C:'(',0x5D:')',0x2D:'&',0x2E:'+',0x35:'=',0x36:';',0x1B:'é',0x85:'<',0x86:'>',0xFA:'\\l',0xFB:'\\p',0xFE:'\\n'}
for i in range(10): CHARMAP[0xA1+i]=str(i)
for i in range(26): CHARMAP[0xBB+i]=chr(65+i); CHARMAP[0xD5+i]=chr(97+i)
def decode(b):
    out=[];i=0
    while i<len(b):
        c=b[i]
        if c==0xFF: break
        if c==0xFC:
            # control code; skip args roughly
            if i+1<len(b):
                k=b[i+1]; n={1:1,2:1,3:1,4:3,5:1,6:1,8:1,0xB:2,0xC:1,0x10:2,0x11:1,0x12:1,0x13:1,0x14:1}.get(k,0)
                i+=2+n; continue
        if c==0xFD: out.append('{%d}'%b[i+1] if i+1<len(b) else ''); i+=2; continue
        out.append(CHARMAP.get(c,'~')); i+=1
    return ''.join(out)

class Emu:
    def __init__(self,rom=GAME+'/pokefirered.gba',elf=None):
        self.rom=rom; self.keys=set(); self.frame=None; self.fmt=0; self.maps={}
        self.core=C.CDLL(CORE); c=self.core
        self._env=ENVCB(self.env); self._vid=VIDCB(self.vid); self._aud=AUDCB(lambda l,r:None)
        self._audb=AUDBCB(lambda d,n:n); self._poll=POLLCB(lambda:None); self._in=INCB(self.inp)
        c.retro_set_environment(self._env); c.retro_init()
        c.retro_set_video_refresh(self._vid); c.retro_set_audio_sample(self._aud); c.retro_set_audio_sample_batch(self._audb)
        c.retro_set_input_poll(self._poll); c.retro_set_input_state(self._in)
        self.romdata=open(rom,'rb').read()
        gi=GameInfo(rom.encode(),C.cast(C.c_char_p(self.romdata),C.c_void_p),len(self.romdata),None)
        c.retro_load_game.argtypes=[C.POINTER(GameInfo)]; c.retro_load_game.restype=C.c_bool
        assert c.retro_load_game(C.byref(gi))
        c.retro_serialize_size.restype=C.c_size_t
        c.retro_get_memory_data.restype=C.c_void_p; c.retro_get_memory_size.restype=C.c_size_t
        self.sym={}
        elf=elf or rom.replace('.gba','.elf')
        for l in subprocess.run(['arm-none-eabi-nm',elf],capture_output=True,text=True).stdout.splitlines():
            p=l.split()
            if len(p)==3: self.sym[p[2]]=int(p[0],16)
        self.nframes=0
    def env(self,cmd,data):
        cmd&=0xFFFF
        if cmd==10: self.fmt=C.cast(data,C.POINTER(C.c_int))[0]; return True
        if cmd==(36): 
            mm=C.cast(data,C.POINTER(MemMap))[0]
            for i in range(mm.num):
                d=mm.descriptors[i]; self.maps[d.start]=(d.ptr,d.len)
            return True
        return False
    def vid(self,data,w,h,pitch):
        if data: self.frame=(C.string_at(data,pitch*h),w,h,pitch)
    def inp(self,port,dev,idx,id):
        if port==0 and dev==1:
            if id==256: return sum(1<<BTN[k] for k in self.keys)
            for k in self.keys:
                if BTN[k]==id: return 1
        return 0
    def run(self,n=1):
        for _ in range(n): self.core.retro_run()
        self.nframes+=n
    def press(self,key,hold=6,after=10):
        ks=key.split('+') if isinstance(key,str) else key
        self.keys=set(ks); self.run(hold); self.keys=set(); self.run(after)
    def seq(self,s,hold=6,after=14):
        for k in s.split(): self.press(k,hold,after)
    # memory
    def _p(self,addr,n):
        base=addr&0xFF000000
        if base==0x08000000 or base==0x09000000: return None
        ptr,ln=self.maps[base]; off=addr-base
        assert off+n<=ln,(hex(addr),n)
        return ptr+off
    def rd(self,addr,n):
        if (addr>>24) in (8,9): o=addr-0x08000000; return self.romdata[o:o+n]
        return C.string_at(self._p(addr,n),n)
    def wr(self,addr,b): C.memmove(self._p(addr,len(b)),bytes(b),len(b))
    def r8(self,a): return self.rd(a,1)[0]
    def r16(self,a): return struct.unpack('<H',self.rd(a,2))[0]
    def r32(self,a): return struct.unpack('<I',self.rd(a,4))[0]
    def w8(self,a,v): self.wr(a,bytes([v&255]))
    def w16(self,a,v): self.wr(a,struct.pack('<H',v))
    def w32(self,a,v): self.wr(a,struct.pack('<I',v))
    def s(self,name): return self.sym[name]
    def text(self,addr,n=400): return decode(self.rd(addr,n))
    # state
    def save(self):
        n=self.core.retro_serialize_size(); buf=C.create_string_buffer(n)
        assert self.core.retro_serialize(buf,C.c_size_t(n)); return buf.raw
    def load(self,st):
        assert self.core.retro_unserialize(st,C.c_size_t(len(st)))
    def sram(self):
        p=self.core.retro_get_memory_data(0); n=self.core.retro_get_memory_size(0); return C.string_at(p,n)
    def set_sram(self,b):
        p=self.core.retro_get_memory_data(0); C.memmove(p,b,len(b))
    def shot(self,path,scale=2):
        data,w,h,pitch=self.frame; rows=[]
        for y in range(h):
            row=bytearray()
            for x in range(w):
                if self.fmt==2:
                    v=struct.unpack_from('<H',data,y*pitch+x*2)[0]; r=(v>>11)&31;g=(v>>5)&63;b=v&31
                    px=bytes([r*255//31,g*255//63,b*255//31])
                elif self.fmt==1:
                    b_,g_,r_,_=data[y*pitch+x*4:y*pitch+x*4+4]; px=bytes([r_,g_,b_])
                else:
                    v=struct.unpack_from('<H',data,y*pitch+x*2)[0]; px=bytes([((v>>10)&31)*8,((v>>5)&31)*8,(v&31)*8])
                row+=px*scale
            for _ in range(scale): rows.append(b'\0'+bytes(row))
        raw=b''.join(rows); W=w*scale;H=h*scale
        def ch(t,d): return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
        open(path,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',W,H,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,1))+ch(b'IEND',b''))
