/* Lee por la entrada estándar un archivo TOPS 1.6 de IEX ya descomprimido (pcap o pcapng) y saca una línea por acción:
   symbol,open,high,low,close,volume,trades   (solo sesión regular).
   Reglas de la especificación de IEX: el precio cuenta si la operación no es de horario extendido ni "odd lot";
   aquí el volumen suma todas las operaciones de la sesión regular. Las operaciones anuladas ("trade break") se quitan.
   Sale con error si el archivo está cortado o no trae el fin de la sesión regular, para no guardar un día incompleto.
   Escrito desde cero a partir de "IEX TOPS Specification" e "IEX Transport Specification". */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t u16(const uint8_t *p){return (uint16_t)(p[0]|p[1]<<8);}
static uint32_t u32(const uint8_t *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
static uint64_t u64(const uint8_t *p){return (uint64_t)u32(p)|(uint64_t)u32(p+4)<<32;}
static uint16_t be16(const uint8_t *p){return (uint16_t)(p[0]<<8|p[1]);}
static void fallo(const char *m){fprintf(stderr,"ERROR: %s\n",m);exit(2);}
static void *pide(void *p,size_t n){p=realloc(p,n);if(!p)fallo("sin memoria");return p;}

/* ---- entrada ---- */
static uint64_t bytes;
static int lee(uint8_t *b,size_t n){size_t k=fread(b,1,n,stdin);bytes+=k;if(k==n)return 1;if(k==0&&feof(stdin))return 0;fallo("archivo cortado");return 0;}

/* ---- acciones y operaciones ---- */
typedef struct{char s[9];}Sim;
typedef struct{uint64_t id;int64_t px;uint32_t q;uint32_t s;uint8_t precio;}Op;
#define HN (1u<<17)
static uint32_t tabla[HN];static Sim *sims;static uint32_t nsim,csim;
static Op *ops;static size_t nop,cop;static uint64_t *rotas;static size_t nrot,crot;
static uint32_t simbolo(const uint8_t *p){
  uint64_t h=u64(p)*0x9E3779B97F4A7C15ull;uint32_t i=(uint32_t)(h>>47)&(HN-1);char s[9];memcpy(s,p,8);s[8]=0;for(int k=7;k>=0&&s[k]==' ';k--)s[k]=0;
  while(tabla[i]){if(!strcmp(sims[tabla[i]-1].s,s))return tabla[i]-1;i=(i+1)&(HN-1);}
  if(nsim>=HN/2)fallo("demasiados símbolos");
  if(nsim==csim){csim=csim?csim*2:16384;sims=pide(sims,csim*sizeof *sims);}
  strcpy(sims[nsim].s,s);tabla[i]=++nsim;return nsim-1;}

/* ---- mensajes ---- */
static uint64_t paquetes,mensajes,repetidos,huecos,cuenta_ext;static int fin_regular;
static uint32_t sesion;static uint64_t sigue;static int hay_sesion;
static void mensaje(const uint8_t *m,uint16_t n){
  if(!n)return;
  if(m[0]=='S'&&n>=10){if(m[1]=='M')fin_regular=1;return;}
  if(m[0]!='T'&&m[0]!='B')return;
  if(n<38)fallo("mensaje de operación con largo inesperado");
  if(m[0]=='B'){if(nrot==crot){crot=crot?crot*2:256;rotas=pide(rotas,crot*sizeof *rotas);}rotas[nrot++]=u64(m+30);return;}
  if(m[1]&0x40){cuenta_ext++;return;}
  if(nop==cop){cop=cop?cop*2:1u<<20;ops=pide(ops,cop*sizeof *ops);}
  Op *o=&ops[nop++];o->id=u64(m+30);o->px=(int64_t)u64(m+22);o->q=u32(m+18);o->s=simbolo(m+10);o->precio=!(m[1]&0x20);}
static void segmento(const uint8_t *p,size_t n){
  if(n<40||p[0]!=1||u16(p+2)!=0x8003)return;
  size_t largo=u16(p+12);uint16_t cant=u16(p+14);uint32_t ses=u32(p+8);uint64_t seq=u64(p+24);
  if(!cant)return;if(40+largo>n)fallo("segmento IEX incompleto");
  if(!hay_sesion||ses!=sesion){hay_sesion=1;sesion=ses;sigue=seq;}
  if(seq>sigue){huecos+=seq-sigue;sigue=seq;}
  const uint8_t *q=p+40,*f=q+largo;
  for(uint16_t i=0;i<cant;i++,seq++){if(q+2>f)fallo("bloque de mensaje incompleto");uint16_t k=u16(q);q+=2;if(q+k>f)fallo("mensaje incompleto");
    if(seq<sigue)repetidos++;else{mensajes++;mensaje(q,k);sigue=seq+1;}q+=k;}}
static void paquete(const uint8_t *p,size_t n){
  paquetes++;size_t i=12;if(n<14)return;uint16_t t=be16(p+i);i+=2;
  while((t==0x8100||t==0x88a8)&&i+4<=n){t=be16(p+i+2);i+=4;}
  if(t!=0x0800||i+20>n||(p[i]>>4)!=4||p[i+9]!=17)return;
  i+=(size_t)(p[i]&15)*4;if(i+8>n)return;size_t u=be16(p+i+4);if(u<8||i+u>n)return;segmento(p+i+8,u-8);}

/* ---- resultado ---- */
static int cmp64(const void *a,const void *b){uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b;return x<y?-1:x>y;}
static int cmpsim(const void *a,const void *b){return strcmp(sims[*(const uint32_t*)a].s,sims[*(const uint32_t*)b].s);}
typedef struct{int64_t o,h,l,c;uint64_t v,n;int hay;}Vela;
int main(void){
  static char buf[1<<20];setvbuf(stdin,buf,_IOFBF,sizeof buf);
  uint8_t c[24];if(!lee(c,4))fallo("entrada vacía");uint32_t mag=u32(c);size_t cap=1u<<16;uint8_t *b=pide(NULL,cap);
  if(mag==0xa1b2c3d4u||mag==0xa1b23c4du){
    if(!lee(c+4,20))fallo("archivo cortado");if(u32(c+20)!=1)fallo("tipo de enlace no esperado");
    while(lee(c,16)){uint32_t n=u32(c+8);if(n>1u<<24)fallo("paquete demasiado grande");if(n>cap){cap=n;b=pide(b,cap);}if(n&&!lee(b,n))fallo("archivo cortado");paquete(b,n);}
  }else if(mag==0x0a0d0d0au){
    uint32_t tipo=mag;int primero=1;
    for(;;){if(!primero){if(!lee(c,4))break;tipo=u32(c);}primero=0;if(!lee(c+4,4))fallo("archivo cortado");uint32_t n=u32(c+4);
      if(n<12||n%4||n>1u<<24)fallo("bloque pcapng inválido");n-=8;if(n>cap){cap=n;b=pide(b,cap);}if(!lee(b,n))fallo("archivo cortado");
      if(tipo==0x0a0d0d0au&&u32(b)!=0x1a2b3c4du)fallo("orden de bytes no esperado");
      if(tipo==1&&u16(b)!=1)fallo("tipo de enlace no esperado");
      if(tipo==6){if(n<24)fallo("bloque de paquete inválido");uint32_t k=u32(b+12);if(k>n-24)fallo("bloque de paquete inválido");paquete(b+20,k);}}
  }else fallo("no es un archivo pcap ni pcapng");
  qsort(rotas,nrot,sizeof *rotas,cmp64);
  Vela *V=calloc(nsim?nsim:1,sizeof *V);if(!V)fallo("sin memoria");uint64_t quitadas=0;
  for(size_t i=0;i<nop;i++){Op *o=&ops[i];if(nrot&&bsearch(&o->id,rotas,nrot,sizeof *rotas,cmp64)){quitadas++;continue;}
    Vela *w=&V[o->s];w->v+=o->q;w->n++;if(!o->precio)continue;
    if(!w->hay){w->hay=1;w->o=w->h=w->l=o->px;}if(o->px>w->h)w->h=o->px;if(o->px<w->l)w->l=o->px;w->c=o->px;}
  fprintf(stderr,"paquetes %llu | mensajes %llu | repetidos %llu | faltan %llu | operaciones %zu | horario extendido %llu | anuladas %llu | simbolos %u | GB leidos %.2f\n",
    (unsigned long long)paquetes,(unsigned long long)mensajes,(unsigned long long)repetidos,(unsigned long long)huecos,nop,(unsigned long long)cuenta_ext,(unsigned long long)quitadas,nsim,bytes/1e9);
  if(!fin_regular)fallo("el archivo no trae el fin de la sesión regular");
  uint32_t *ord=pide(NULL,(nsim?nsim:1)*sizeof *ord);for(uint32_t i=0;i<nsim;i++)ord[i]=i;qsort(ord,nsim,sizeof *ord,cmpsim);
  puts("symbol,open,high,low,close,volume,trades");
  #define D(x) (long long)((x)/10000),(long long)((x)%10000)
  for(uint32_t i=0;i<nsim;i++){Vela *w=&V[ord[i]];if(!w->hay)continue;
    printf("%s,%lld.%04lld,%lld.%04lld,%lld.%04lld,%lld.%04lld,%llu,%llu\n",sims[ord[i]].s,D(w->o),D(w->h),D(w->l),D(w->c),(unsigned long long)w->v,(unsigned long long)w->n);}
  if(fflush(stdout)||ferror(stdout))fallo("no se pudo escribir el resultado");
  return 0;}
