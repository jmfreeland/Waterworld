// Measure the violet jellyfish against an identical render without marine life.
// A trough, a flat sea and two crests pass the same stationary camera.
const fs=require('node:fs');
const path=require('node:path');
const {execFileSync}=require('node:child_process');
const exe=path.resolve(process.argv[2]||path.join(__dirname,'Waterworld.exe'));
function capture(height,empty){
    execFileSync(exe,['--test','quiet','night','swell='+height,empty?'empty':''],
        {cwd:__dirname,windowsHide:true});
    return fs.readFileSync(path.join(__dirname,'preview.bmp'));
}
function measure(height){
    const on=capture(height,false),off=capture(height,true);
    const w=on.readInt32LE(18),h=Math.abs(on.readInt32LE(22)),start=on.readInt32LE(10);
    let mass=0,cy=0;
    for(let y=0;y<h;y++)for(let x=Math.floor(.38*w);x<.60*w;x++){
        const i=start+4*(y*w+x);
        const red=on[i+2]-off[i+2], green=on[i+1]-off[i+1];
        // Reject the cyan school and allow for blue-shifted light at depth.
        const blue=on[i]-off[i];
        const weight=Math.max(0,red+.22*blue-.78*green-3);
        mass+=weight;
        cy+=weight*y/h;
    }
    console.log(height+' m, glow '+Math.round(mass)+', centroid '+(cy/mass).toFixed(4));
    return {mass,y:cy/mass};
}
const [flat,trough,crest,high]=[0,-.35,.9,2.6].map(measure);
const drift=Math.max(...[trough,crest,high].map(view=>Math.abs(view.y-flat.y)));
console.log('Largest vertical shift from flat water: '+(100*drift).toFixed(2)+'% of frame height');
if(!flat.mass||!trough.mass||!crest.mass||!high.mass||drift>.025)
    throw Error('Jellyfish moves with the wave');
if(crest.mass>=flat.mass*.93||high.mass>=crest.mass*.70)
    throw Error('Insufficient attenuation under the crest');
// The old cover-depth cutoff extinguished the entire bell in this trough.
const deep=measure(-2.6);
if(deep.mass<flat.mass*.25||!Number.isFinite(deep.y))
    throw Error('Jellyfish disappeared in the trough');
