import struct,random
from unicorn import *; from unicorn.arm64_const import *
B=0x80B75000; u=Uc(UC_ARCH_ARM64,UC_MODE_ARM); 
for a,s in((B+0x625000,0x1000),(B+0x3C44000,0x4000),(B+0x4E9E000,0x1000),(0x10000000,0x100000)): u.mem_map(a,s)
d=open('new.ips','rb').read(); p=5
while d[p:p+4]!=b'EEOF':
    o,n=struct.unpack('>IH',d[p:p+6]); u.mem_write(B+o-0x100,d[p+6:p+6+n]); p+=6+n
u.reg_write(UC_ARM64_REG_CPACR_EL1,3<<20)
hist=[];conn=2
def api(uc,a,s,x):
    out,c=uc.reg_read(UC_ARM64_REG_X0),uc.reg_read(UC_ARM64_REG_X1); L=hist[::-1][:c]
    for i,(q,X,Y,dx,dy) in enumerate(L): uc.mem_write(out+i*40,struct.pack('<qiiiiiiII',q,X,Y,dx,dy,0,0,0,conn))
    for r in range(1,19): uc.reg_write(UC_ARM64_REG_X0+r,random.getrandbits(64))
    for r in list(range(0,8))+list(range(16,32)): uc.reg_write(UC_ARM64_REG_Q0+r,random.getrandbits(128))
    uc.reg_write(UC_ARM64_REG_X0,len(L)); uc.reg_write(UC_ARM64_REG_PC,uc.reg_read(UC_ARM64_REG_X30))
u.hook_add(UC_HOOK_CODE,api,begin=B+0x3C44800,end=B+0x3C44800)
f=lambda v:struct.unpack('<I',struct.pack('<f',v))[0]; g=lambda i:struct.unpack('<f',struct.pack('<I',i&0xffffffff))[0]
XR=[UC_ARM64_REG_X0+i for i in range(29)]+[UC_ARM64_REG_X29]
def frame(yaw,pitch):
    c0=struct.unpack('<I',u.mem_read(B+0x4E9EFBC,4))[0]; r=frame_(yaw,pitch)
    assert struct.unpack('<I',u.mem_read(B+0x4E9EFBC,4))[0]==c0+1 and u.mem_read(B+0x4E9EFC0,4)==b'ZCX1'; assert not any(u.mem_read(B+0x4E9EFC4,0x3C)) and not any(u.mem_read(B+0x4E9EF00,0xB0)); return r
def frame_(yaw,pitch):
    X={r:random.getrandbits(64) for r in XR}; Q={i:random.getrandbits(128) for i in range(32)}; Q[9]=f(yaw);Q[0]=f(pitch)
    for r,v in X.items():u.reg_write(r,v)
    for i,v in Q.items():u.reg_write(UC_ARM64_REG_Q0+i,v)
    sp=0x10080000; u.reg_write(UC_ARM64_REG_SP,sp); u.reg_write(UC_ARM64_REG_NZCV,0x60000000); guard=random.randbytes(64); u.mem_write(sp,guard)
    u.emu_start(B+0x625370,B+0x625374,count=20000); assert u.reg_read(UC_ARM64_REG_PC)==B+0x625374
    for r,v in X.items(): assert u.reg_read(r)==v,r
    for i,v in Q.items():
        if i not in(0,1,9): assert u.reg_read(UC_ARM64_REG_Q0+i)==v,i
    assert u.reg_read(UC_ARM64_REG_SP)==sp and u.reg_read(UC_ARM64_REG_NZCV)==0x60000000
    m=u.mem_read(sp,64); assert m[:12]==guard[:12] and m[16:]==guard[16:]
    y,pt=g(u.reg_read(UC_ARM64_REG_Q9)),g(u.reg_read(UC_ARM64_REG_Q0)); assert abs(g(u.reg_read(UC_ARM64_REG_Q1))-y*y)<1e-2*max(1,y*y); assert abs(struct.unpack('<f',m[12:16])[0]-pt)<1e-6; return y,pt
seq=0;px,py=640,360
def hand(hx,hy):
    global seq,px,py
    x,y=px+hx,py+hy
    while x-640>512:x-=1024
    while x-640<-512:x+=1024
    while y-360>288:y-=576
    while y-360<-288:y+=576
    seq+=1; hist.append((seq,x,y,x-px,y-py)); px,py=x,y
near=lambda a,b,e=2e-2:abs(a-b)<=e
hand(0,0); assert frame(0,0)==(0,0)
hand(4,2);hand(6,3); r=frame(0,0); assert near(r[0],-1.5) and near(r[1],.65),r
r=frame(1.25,-.5); assert near(r[0],1.25) and near(r[1],-.5),r
hand(10,0); r=frame(2,0); assert near(r[0],.5),r
for v in(1,20,120,300,500):
    t=0
    for _ in range(60):
        hand(v,v//3);hand(v,v//3);t+=frame(0,0)[0]
    assert near(t,-120*v*.15,.5+v*.01),(v,t); print('speed',v,'turn',round(t,1),'want',round(-18.0*v,1))
for _ in range(30):hand(5,0)
assert frame(0,0)==(0,0); hand(3,0); assert near(frame(0,0)[0],-.45)
conn=0; hand(50,50); assert frame(.3,.2)[0]==g(f(.3)); print('ALL SIM CHECKS PASS')
