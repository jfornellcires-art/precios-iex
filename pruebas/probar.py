"""Pruebas con datos inventados: python3 pruebas/probar.py (antes: gcc -O2 -o tops tops.c)"""
import datetime,os,struct,subprocess,sys
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__)));sys.path.insert(0,R)
import dia
def op(s,q,px,i,fl=0,t=b"T"):return t+struct.pack("<BQ8sIqQ",fl,1,s.encode().ljust(8),q,round(px*10000),i)
def ev(e):return b"S"+e+struct.pack("<Q",1)
def seg(seq,ms,ses=7):
    p=b"".join(struct.pack("<H",len(m))+m for m in ms);return struct.pack("<BBHIIHHqQQ",1,0,0x8003,1,ses,len(p),len(ms),0,seq,0)+p
def eth(p,vlan=False):
    u=struct.pack(">HHHH",1,2,len(p)+8,0)+p;ip=struct.pack(">BBHHHBBH4s4s",0x45,0,20+len(u),0,0,64,17,0,b"\0"*4,b"\0"*4)
    return b"\0"*12+(b"\x81\x00\x00\x01" if vlan else b"")+b"\x08\x00"+ip+u
def pcap(P):return struct.pack("<IHHiIII",0xa1b2c3d4,2,4,0,0,65535,1)+b"".join(struct.pack("<IIII",0,0,len(p),len(p))+p for p in P)
def blo(t,b):b+=b"\0"*(-len(b)%4);n=len(b)+12;return struct.pack("<II",t,n)+b+struct.pack("<I",n)
def pcapng(P):return blo(0x0a0d0d0a,struct.pack("<IHHq",0x1a2b3c4d,1,0,-1))+blo(1,struct.pack("<HHI",1,0,65535))+b"".join(blo(6,struct.pack("<IIIII",0,0,0,len(p),len(p))+p) for p in P)
def corre(b):r=subprocess.run([R+"/tops"],input=b,capture_output=True);return r.returncode,r.stdout.decode().splitlines()[1:],r.stderr.decode()
A=[ev(b"O"),op("TSLA",100,99,1,0x40),op("TSLA",100,400.5,2),op("TSLA",5,900,3,0x20)]
B=[op("TSLA",200,410.25,4),op("TSLA",100,1,5),op("TSLA",0,1,5,0,b"B"),op("BRK.B",100,0.0501,6)]
C=[op("TSLA",100,398.1,7,0x80),ev(b"M"),op("TSLA",100,500,8,0x40),op("SOLOLOTE",3,10,9,0x20),ev(b"C")]
P=[eth(seg(1,A)),eth(seg(1,A)),eth(seg(5,B),True),eth(seg(9,[])),eth(seg(9,C))]
OK=["BRK.B,0.0501,0.0501,0.0501,0.0501,100,1","TSLA,400.5000,410.2500,398.1000,398.1000,405,4"]
def igual(n,a,b):
    if a!=b:raise SystemExit(f"FALLA {n}\n  sale   {a}\n  espera {b}")
    print("bien:",n)
for n,h in(("pcap",pcap),("pcapng",pcapng)):
    c,o,e=corre(h(P));igual(n+": precios, odd lot, horario extendido, anulada y repetidos",(c,o),(0,OK));igual(n+": cuenta repetidos","repetidos 4 | faltan 0" in e,True)
igual("archivo cortado da error",corre(pcap(P)[:-7])[0],2)
igual("sin fin de sesión da error",corre(pcap(P[:3]))[0],2)
igual("otro tipo de archivo da error",corre(b"hola que tal")[0],2)
igual("avisa si faltan mensajes","faltan 3" in corre(pcap([eth(seg(1,A)),eth(seg(8,C))]))[2],True)
F=datetime.date(2026,12,23);L=[{"date":"20261223","feed":f,"version":v,"link":"https://storage.googleapis.com/"+v,"size":"9"} for f,v in(("DEEP","1.0"),("TOPS","1.5"),("TOPS","1.6"))]
igual("elige TOPS 1.6",dia.archivo_del_dia(F,L)["version"],"1.6");igual("acepta lista por fecha",dia.archivo_del_dia(F,{"20261223":L})["version"],"1.6");igual("día sin archivo",dia.archivo_del_dia(F,[]),None)
try:dia.archivo_del_dia(F,[dict(L[2],link="https://malo.com/googleapis.com")]);igual("rechaza otro sitio",0,1)
except SystemExit as e:igual("rechaza otro sitio","inesperado" in str(e),True)
