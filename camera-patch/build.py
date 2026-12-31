import subprocess,struct,sys,os
B=0x80B75000; Z=[sys.executable,'-m','ziglang']
HK,CV,ST=0x3C46280,0x3C46BF8,0x4E9EFB0
open('l.ld','w').write(f'''ENTRY(oot_hook_rates)
oot_mcam_state = {B+ST:#x}; _ZN2nn3hid14GetMouseStatesEPNS0_10MouseStateEi = {B+0x3C44800:#x};
SECTIONS {{ . = {B+HK:#x}; .hook : {{ *(.hook) }} . = {B+CV:#x}; .cave : {{ *(.text .text.*) *(.rodata .rodata.*) }} /DISCARD/ : {{ *(.comment) *(.note*) *(.eh_frame*) *(.ARM*) }} }}''')
r=subprocess.run(Z+['cc','-target','aarch64-freestanding-none','-mcpu=cortex_a78','-Oz','-ffreestanding','-fno-builtin','-fno-stack-protector','-fno-pic','-fno-sanitize=all','-fno-asynchronous-unwind-tables','-fno-unwind-tables','-mno-outline-atomics','-nostdlib','-static','-T','l.ld','-Wl,-e,oot_hook_rates','-Wl,--build-id=none','-o','c.elf','hooks.S','cave.c'],capture_output=True,text=True); print(r.stderr[-1500:]); assert r.returncode==0
e=open('c.elf','rb').read(); so,=struct.unpack_from('<Q',e,0x28); n,si=struct.unpack_from('<HH',e,0x3C); S=[struct.unpack_from('<IIQQQQIIQQ',e,so+i*64) for i in range(n)]
nm=lambda s:e[S[si][4]+s[0]:].split(b'\0')[0].decode(); sec={}
for s in S:
    if s[2]&2 and s[5] and nm(s) not in('.ARM.exidx',): print(nm(s),hex(s[3]-B),s[5],'type',s[1]); sec[nm(s)]=(s[3]-B,e[s[4]:s[4]+s[5]])
assert set(sec)=={'.hook','.cave'}
assert HK+len(sec['.hook'][1])<=0x3C463A0 and CV+len(sec['.cave'][1])<=0x3C46DC0
off=HK-0x625370; bl=struct.pack('<I',0x94000000|((off//4)&0x3FFFFFF))
out=b'IPS32'
for o,d in [sec['.hook'],sec['.cave'],(0x625370,bl)]: out+=struct.pack('>IH',o+0x100,len(d))+d
out+=b'EEOF'; assert out.count(b'OOTMCAM1')==1; open('new.ips','wb').write(out); print('ips',len(out))
