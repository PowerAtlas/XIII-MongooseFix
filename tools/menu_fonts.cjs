// node tools/menu_fonts.cjs ORIGINAL_HD_DIRECTORY EMPTY_OUTPUT_DIRECTORY XIIIFonts.utx
// Reconstruct XIII's comic lettering at twice the HD atlas density. The atlas
// grid, baseline, bearings and character advances remain owned by UE2.
const fs = require('node:fs'), path = require('node:path');
const [src, dst, fontPackage] = process.argv.slice(2);
const keys = ['1E5A6A74BD2060DC','6502812BAB80EDD7','08F909580F6F3F2B','ABD9829F4014857B',
              'C217D939718DBE3E','EA63D90D7C9A35EB','BC2FEE24AED904E1','84CB0DC786AF9F7C'];
const scale = 2, samples = 4;
function render(file) {
    const d = fs.readFileSync(path.join(src,file));
    const w = d.readUInt32LE(16), h = d.readUInt32LE(12);
    if (d.toString('ascii',84,88) !== 'DXT5' || w !== 1024 || ![512,1024].includes(h) || d.length < 128+w*h)
        throw Error('Expected original BC3 font page '+file);
    const stride = w+2, mask = new Uint8Array(stride*(h+2));
    for (let y=0, p=128; y<h; y+=4) for (let x=0; x<w; x+=4,p+=16) {
        const a=d[p], b=d[p+1], n=a>b?7:5, levels=[a,b,0,0,0,0,0,255];
        for(let i=1;i<n;i++) levels[i+1]=Math.round(((n-i)*a+i*b)/n);
        let bits=d.readUIntLE(p+2,6);
        for(let j=0;j<16;j++,bits=Math.floor(bits/8))
            mask[(y+1+(j>>2))*stride+x+1+(j&3)]=levels[bits&7];
    }
    // March around the half-coverage boundary. Keys identify shared grid
    // edges, even when two outlines almost meet on a diagonal.
    const edges=new Map(), points=new Map(), iso=123.5;
    for(let y=0;y<=h;y++) for(let x=0;x<=w;x++) {
        const i=y*stride+x, ids=[i,i+1,i+stride+1,i+stride], hits=[];
        for(let k=0;k<4;k++){
            const l=ids[k], r=ids[(k+1)%4];
            if((mask[l]>iso)===(mask[r]>iso)) continue;
            const key=Math.min(l,r)*2+(Math.abs(l-r)>1?1:0);
            const t=(iso-mask[l])/(mask[r]-mask[l]);
            points.set(key,[x-.5+[t,1,1-t,0][k],y-.5+[0,t,1,1-t][k]]);
            hits.push(key);
        }
        if(hits.length===4 && mask[i]>iso) hits.unshift(hits.pop());
        for(let k=0;k<hits.length;k+=2) for(const j of [k,k+1]){
            if(!edges.has(hits[j])) edges.set(hits[j],[]);
            edges.get(hits[j]).push(hits[j^1]);
        }
    }
    const W=w*scale,H=h*scale, rows=Array.from({length:H*samples},()=>[]);
    let count=0;
    for(const start of edges.keys()){
        let key=start, prev=-1, ring=[], length=0;
        do {
            const [a,b]=edges.get(key), next=a===prev?b:a;
            const [x,y]=points.get(key), [u,v]=points.get(next);
            ring.push({x,y,len:length});
            length+=Math.hypot(u-x,v-y);
            edges.delete(key); prev=key; key=next;
        } while(key!==start);
        count++;
        // Smooth along arc length, never across adjacent stems or counters.
        const n=Math.max(8,Math.ceil(length)), pts=[];
        ring.push({...ring[0],len:length});
        for(let j=0,k=0;j<n;j++){
            const s=j*length/n;
            while(ring[k+1].len<s) k++;
            const a=ring[k],b=ring[k+1],t=(s-a.len)/(b.len-a.len);
            pts.push([a.x+t*(b.x-a.x),a.y+t*(b.y-a.y)]);
        }
        const curve=pts.map((p,j)=>p.map((v,axis)=>{
            const sigma=Math.min(2.65,n/15);
            let sum=0,weight=0;
            for(let k=-8;k<=8;k++){
                const f=Math.exp(-.5*(k/sigma)**2);
                sum+=f*pts[(j+k+n)%n][axis]; weight+=f;
            }
            return sum/weight*scale*samples;
        }));
        for(let j=0;j<n;j++){
            const [x,y]=curve[j], [u,v]=curve[(j+1)%n];
            for(let r=Math.ceil(Math.min(y,v)-.5);r<Math.max(y,v)-.5;r++)
                rows[r].push(x+(u-x)*(r+.5-y)/(v-y));
        }
    }
    const coverage=new Uint8Array(W*H);
    rows.forEach((xs,y)=>{
        xs.sort((a,b)=>a-b);
        if(xs.length%2) throw Error('Open contour');
        for(let i=0;i<xs.length;i+=2)
            for(let x=Math.ceil(xs[i]-.5);x<xs[i+1]-.5;x++)
                coverage[Math.floor(y/samples)*W+Math.floor(x/samples)]++;
    });
    // Straight alpha with white RGB throughout avoids dark interpolation seams.
    const out=Buffer.alloc(128+4*W*H,255);
    out.fill(0,0,128);
    [0x20534444,124,0x100f,H,W,4*W,0,1].forEach((v,i)=>out.writeUInt32LE(v,i*4));
    [32,65,0,32,0xff0000,0xff00,255,0xff000000,0x1000].forEach((v,i)=>out.writeUInt32LE(v,76+i*4));
    coverage.forEach((a,i)=>out[131+i*4]=Math.round(a*255/(samples*samples)));
    if (file.startsWith(keys[6]) || file.startsWith(keys[7]))
        typeset(out, file.startsWith(keys[6]) ? consoleTable : smallTable);
    fs.writeFileSync(path.join(dst,file),out,{flag:'wx'});
    console.log(file,W,H,count);
}
// The two smallest strikes have merged stems even on the HD sheets. Use
// PoliceF20 as the master for printable characters, retaining UE2 cell sizes.
const pkg=fs.readFileSync(fontPackage);
function table(header){
    const sig=Buffer.from(header,'hex'), at=pkg.indexOf(sig);
    if(at<0 || at!==pkg.lastIndexOf(sig)) throw Error('Unknown XIIIFonts metrics');
    return at+5;
}
const largeTable=table('000407400100000000010000000a0000001c000000');
const consoleTable=table('000101400400000000010000000600000011000000');
const smallTable=table('00010540040000000001000000080000000d000000');
function cell(at,code,dds){
    const rect=[0,4,8,12].map(i=>pkg.readUInt32LE(at+16*code+i)*8);
    const [x,y,w,h]=rect;
    if(!w || !h || x+w>2048 || y+h>dds.readUInt32LE(12)) throw Error('Invalid font cell '+code);
    return rect;
}
function typeset(out,at){
    // Clear bleed in the gutters before laying out the new cells.
    for(let i=131;i<out.length;i+=4) out[i]=0;
    for(let page=0;page<4;page++){
        const master=fs.readFileSync(path.join(dst,keys[2+page]+'.dds'));
        for(let i=0;i<64;i++){
            const code=page*64+i;
            if(code===32 || code===160) continue;
            const [u,v,w,h]=cell(largeTable+page*1027,i,master);
            const [x,y,width,height]=cell(at,code,out);
            for(let j=0;j<height;j++) for(let k=0;k<width;k++){
                let sum=0;
                for(let sy=0;sy<4;sy++) for(let sx=0;sx<4;sx++){
                    const a=u+Math.floor((k+(sx+.5)/4)*w/width);
                    const b=v+Math.floor((j+(sy+.5)/4)*h/height);
                    sum+=master[131+4*(b*2048+a)];
                }
                out[131+4*((y+j)*2048+x+k)]=Math.round(sum/16);
            }
        }
    }
}
fs.mkdirSync(dst,{recursive:true});
for(const key of keys) render(key+'.dds');
