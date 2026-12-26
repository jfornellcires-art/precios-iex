#!/usr/bin/env python3
"""Arma los precios de un día con el archivo TOPS de IEX, sin guardarlo en disco.
Uso: python3 dia.py AAAA-MM-DD   (deja datos/AAAA/AAAA-MM-DD.csv.gz y datos/AAAA/AAAA-MM-DD.json)
Data provided for free by IEX. By accessing or using IEX Historical Data, you agree to the IEX Historical Data Terms of Use."""
import datetime,gzip,json,os,re,subprocess,sys,time,urllib.parse,urllib.request
AQUI=os.path.dirname(os.path.abspath(__file__))
LISTA="https://iextrading.com/api/1.0/hist?date="
SITIOS=("iextrading.com","googleapis.com","iex.io","iexexchange.io")

def archivo_del_dia(fecha,lista):
    """Elige el TOPS de versión más nueva del día. La respuesta puede ser una lista o un objeto por fecha."""
    dia=fecha.strftime("%Y%m%d")
    filas=lista.get(dia,[]) if isinstance(lista,dict) else lista
    t=[f for f in filas if f.get("feed")=="TOPS" and str(f.get("date",dia)).replace("-","")==dia and str(f.get("version","")).startswith("1.6")]
    if not t:return None
    f=max(t,key=lambda f:tuple(int(x) for x in str(f["version"]).split(".")))
    u=urllib.parse.urlsplit(f["link"])
    if u.scheme!="https" or not any(u.hostname==s or u.hostname.endswith("."+s) for s in SITIOS):raise SystemExit("ERROR: sitio inesperado en la lista de IEX: "+str(u.hostname))
    return f

def armar(url,salida):
    """curl | gzip -dc | tops. Los tres tienen que terminar bien."""
    with open(salida,"wb") as out:
        a=subprocess.Popen(["curl","-sSfL","--proto","=https","--connect-timeout","30","--speed-limit","100000","--speed-time","120",url],stdout=subprocess.PIPE)
        b=subprocess.Popen(["gzip","-dc"],stdin=a.stdout,stdout=subprocess.PIPE);a.stdout.close()
        c=subprocess.Popen([os.path.join(AQUI,"tops")],stdin=b.stdout,stdout=out);b.stdout.close()
        r=(c.wait(),b.wait(),a.wait())
    return r==(0,0,0),r

def main():
    if len(sys.argv)!=2 or not re.fullmatch(r"\d{4}-\d{2}-\d{2}",sys.argv[1]):raise SystemExit(__doc__)
    fecha=datetime.date.fromisoformat(sys.argv[1])
    q=urllib.request.Request(LISTA+fecha.strftime("%Y%m%d"),headers={"User-Agent":"precios-iex/1.0"})
    lista=json.load(urllib.request.urlopen(q,timeout=60))
    f=archivo_del_dia(fecha,lista)
    if not f:print("IEX no tiene archivo TOPS para",fecha,"(fin de semana, feriado o todavía no sale)");return
    d=os.path.join(AQUI,"datos",str(fecha.year));os.makedirs(d,exist_ok=True);base=os.path.join(d,fecha.isoformat());tmp=base+".tmp"
    print("archivo TOPS",f["version"],"de",round(int(f.get("size",0))/1e9,2),"GB",flush=True)
    for intento in(1,2):
        t0=time.time();ok,r=armar(f["link"],tmp);seg=round(time.time()-t0)
        if ok:break
        print("intento",intento,"falló, códigos (tops, gzip, curl):",r,flush=True)
    else:
        os.remove(tmp);raise SystemExit("ERROR: no se pudo armar el día")
    datos=open(tmp,"rb").read();os.remove(tmp)
    with open(base+".csv.gz","wb") as g:g.write(gzip.compress(datos,9,mtime=0))
    info={"fecha":fecha.isoformat(),"acciones":datos.count(b"\n")-1,"segundos":seg,"GB_bajados":round(int(f.get("size",0))/1e9,2),"KB_resultado":round(os.path.getsize(base+".csv.gz")/1024,1),"version":f["version"],"credito":"Data provided for free by IEX. By accessing or using IEX Historical Data, you agree to the IEX Historical Data Terms of Use."}
    json.dump(info,open(base+".json","w"),indent=1);print(json.dumps(info))
if __name__=="__main__":main()
