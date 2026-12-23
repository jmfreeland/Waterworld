// Run a matched, wide overhead view. Subtract the local luminance trend to
// isolate wave structure from the slowly changing light and aerial haze.
const {execFileSync}=require('node:child_process');
const fs=require('node:fs');
const path=require('node:path');
const exe=path.resolve(process.argv[2]||path.join(__dirname,'Waterworld.exe'));
execFileSync(exe,['--test','quiet','aerial','noon'],{cwd:__dirname,windowsHide:true});
const bmp=fs.readFileSync(path.join(__dirname,'preview.bmp'));
const w=bmp.readInt32LE(18), h=Math.abs(bmp.readInt32LE(22)), offset=bmp.readUInt32LE(10);
const image=new Float32Array(w*h), detail=new Float32Array(w*h);
for(let i=0;i<image.length;i++){
    const b=offset+4*i;
    image[i]=.072*bmp[b]+.715*bmp[b+1]+.213*bmp[b+2];
}
const r=Math.round(h*.02);
for(let y=r;y<h-r;y++)for(let x=r;x<w-r;x++){
    const i=x+y*w;
    detail[i]=image[i]-.25*(image[i-r]+image[i+r]+image[i-w*r]+image[i+w*r]);
}
function correlation(dx,dy){
    let xy=0,xx=0,yy=0;
    for(let y=r;y<h-r-dy;y++)for(let x=r;x<w-r-dx;x++){
        const i=x+y*w;
        const a=detail[i],b=detail[i+dx+dy*w];
        xy+=a*b;xx+=a*a;yy+=b*b;
    }
    return xy/Math.sqrt(xx*yy);
}
// The old swell repeated along both axes every 192 m. Search a few pixels
// around the projected interval for wave height and perspective changes.
const lag=Math.round(h*.56*192/240);
for(const axis of ['x','z']){
    let peak=-1;
    for(let d=lag-4;d<=lag+4;d++){
        peak=Math.max(peak,axis==='x'?correlation(d,0):correlation(0,d));
    }
    console.log(axis,'correlation near 192 m:',peak.toFixed(3));
    if(!(peak<.25))process.exitCode=1;
}
