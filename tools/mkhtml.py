"""html/parcheador.html: el parche entero en una pagina; todo se hace en el navegador"""
import base64,json,os,sys
H=os.path.dirname(os.path.abspath(__file__));R=os.path.join(H,'..');sys.path.insert(0,H);from dim import LISTA
b=lambda n:base64.b64encode(open(R+'/parche/'+n,'rb').read()).decode()
P=r'''<!DOCTYPE html><html lang="es"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Akumajou Dracula a Amiga 1200</title>
<style>body{font:17px/1.5 system-ui,sans-serif;max-width:36rem;margin:3rem auto;padding:0 1rem;background:#17131c;color:#eee}h1{line-height:1.2}
.d{display:block;border:2px dashed #a44;border-radius:12px;padding:2.5rem 1rem;text-align:center;cursor:pointer}.d.o{background:#2c1d26}.d input{margin-top:1rem;max-width:100%}
#m{min-height:3rem;font-weight:600}small{color:#bbb}</style>
<h1>Akumajou Dracula (X68000) para Amiga 1200</h1>
<p>Elige las imágenes de tus <b>dos disquetes</b> de X68000 (.DIM, o los ZIP que las contienen), juntas o de una en una. La conversión se hace aquí mismo: nada sale de tu equipo.</p>
<label class="d" id="d">Suelta aquí los dos discos o elígelos<br><input type="file" id="f" multiple></label><p id="m" role="status"></p>
<small>Resultado: un ZIP con la carpeta para el disco duro de la Amiga. Necesita AGA, 68020 o superior (mejor un 68030), 2 MB de chip y 8 MB de memoria fast.</small>
<script>
const D=@D@,L=@L@,un=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0)),M=t=>document.getElementById('m').textContent=t;
const T=new Uint32Array(256).map((_,n)=>{for(let k=0;k<8;k++)n=n&1?0xEDB88320^(n>>>1):n>>>1;return n>>>0});
const crc=a=>{let c=~0;for(const x of a)c=T[(c^x)&255]^(c>>>8);return ~c>>>0},u32=(a,o)=>new DataView(a.buffer,a.byteOffset).getUint32(o,true),u16=(a,o)=>a[o]|a[o+1]<<8;
async function imagenes(a){if(a.length<30||u32(a,0)!==0x04034b50)return[a];let e=a.length-22;while(e>=0&&u32(a,e)!==0x06054b50)e--;if(e<0)throw Error('ZIP dañado.');let r=[],o=u32(a,e+16);
for(let i=u16(a,e+10);i--;){const m=u16(a,o+10),c=u32(a,o+20),z=u32(a,o+24),h=u32(a,o+42);if(z>1048576&&z<2097152){const s=h+30+u16(a,h+26)+u16(a,h+28),q=a.slice(s,s+c);
r.push(m===0?q:new Uint8Array(await new Response(new Blob([q]).stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer()))}o+=46+u16(a,o+28)+u16(a,o+30)+u16(a,o+32)}return r}
/* FAT12 de Human68k: sectores de 1 KB */
function dim(d,F){const S=1024;if(d.length%S===256)d=d.subarray(256);if(d.length<11*S)return;const t=d.subarray(S,3*S),nx=c=>{const v=u16(t,(c*3)>>1);return c&1?v>>4:v&0xfff},s=(a,n)=>String.fromCharCode(...a.subarray(0,n)).trimEnd();
for(let i=5*S;i<11*S;i+=32){const e=d.subarray(i,i+32);if(!e[0])break;if(e[0]===0xe5||e[11]&0x18)continue;const n=(s(e,8)+'.'+s(e.subarray(8),3)).toUpperCase(),z=u32(e,28);if(!L.includes(n)||z>1300000)continue;
const o=new Uint8Array(z);let c=u16(e,26),p=0;while(c>=2&&c<0xff0&&p<z){const q=d.subarray((9+c)*S,(10+c)*S);o.set(q.subarray(0,Math.min(q.length,z-p)),p);p+=S;c=nx(c)}F.set(n,o)}}
function bps(p,s){const Z=p.length;if(crc(s)!==u32(p,Z-12))return null;let i=4,n=()=>{let d=0,k=1;for(;;){const x=p[i++];d+=(x&127)*k;if(x&128)return d;k*=128;d+=k}};n();const o=new Uint8Array(n()),ml=n();i+=ml;let w=0,a=0;
while(i<Z-12){const v=n(),l=Math.floor(v/4)+1;if(v%4===1){o.set(p.subarray(i,i+l),w);i+=l}else{const d=n();a+=d%2?-Math.floor(d/2):d/2;o.set(s.subarray(a,a+l),w);a+=l}w+=l}
if(crc(o)!==u32(p,Z-8))throw Error('error al aplicar el parche.');return o}
async function zip(fs){const E=[],C=[];let o=0;const h=(sig,ex,n,d,z,tail)=>{const v=new DataView(new ArrayBuffer(ex)),W=(p,x)=>v.setUint32(p,x,true),S=(p,x)=>v.setUint16(p,x,true),k=ex===46?2:0;W(0,sig);S(4,20);if(k)S(6,20);
S(8+k,8);S(12+k,0x5A21);W(14+k,crc(d));W(18+k,z.length);W(22+k,d.length);S(26+k,n.length);if(k)W(42,tail);return v};
for(const[n,d]of fs){const m=new TextEncoder().encode(n),z=new Uint8Array(await new Response(new Blob([d]).stream().pipeThrough(new CompressionStream('deflate-raw'))).arrayBuffer());
E.push(h(0x04034b50,30,m,d,z),m,z);C.push(h(0x02014b50,46,m,d,z,o),m);o+=30+m.length+z.length}
const c=C.reduce((a,x)=>a+x.byteLength,0),e=new DataView(new ArrayBuffer(22));e.setUint32(0,0x06054b50,true);e.setUint16(8,fs.length,true);e.setUint16(10,fs.length,true);e.setUint32(12,c,true);e.setUint32(16,o,true);return new Blob([...E,...C,e],{type:'application/zip'})}
const F=new Map;
async function go(fs){if(!fs.length)return;try{M('Trabajando…');await new Promise(r=>setTimeout(r,50));
for(const f of fs)for(const d of await imagenes(new Uint8Array(await f.arrayBuffer())))dim(d,F);
const falta=L.filter(n=>!F.has(n));if(falta.length===L.length)return M('Eso no parece un disco de Akumajou Dracula de X68000.');if(falta.length)return M('Falta el otro disco: elígelo también.');
let n=0;for(const x of L)n+=F.get(x).length;const s=new Uint8Array(n);n=0;for(const x of L){s.set(F.get(x),n);n+=F.get(x).length}
const r=bps(un(D['dracula_amiga.bps']),s);if(!r){F.clear();return M('Los ficheros del juego no son los de la versión esperada (Konami, 1993).')}
const a=document.createElement('a');a.href=URL.createObjectURL(await zip([['Dracula/dracula.dat',r],...['Dracula','Dracula.info','LEEME.txt'].map(k=>['Dracula/'+k,un(D[k])])]));a.download='dracula_amiga.zip';a.click();M('Listo: dracula_amiga.zip está en tus descargas.')}
catch(e){M('No se pudo convertir: '+e.message)}}
const d=document.getElementById('d');document.getElementById('f').onchange=e=>go([...e.target.files]);
d.ondragover=e=>{e.preventDefault();d.className='d o'};d.ondragleave=()=>d.className='d';d.ondrop=e=>{e.preventDefault();d.className='d';go([...e.dataTransfer.files])};
</script></html>'''
open(R+'/html/parcheador.html','w').write(P.replace('@D@',json.dumps({n:b(n) for n in('dracula_amiga.bps','Dracula','Dracula.info','LEEME.txt')})).replace('@L@',json.dumps(LISTA)))
