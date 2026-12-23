// Compare the same night view after 4.95 s of simulated time.
const fs = require('node:fs');
const {execFileSync} = require('node:child_process');
const path = require('node:path');
function read(mode) {
    execFileSync(path.resolve(process.argv[2] || path.join(__dirname, 'Waterworld.exe')), ['--test','night','settle',mode],
        {cwd:__dirname, windowsHide:true});
    return fs.readFileSync(path.join(__dirname, 'preview.bmp')).subarray(54);
}
const ref = read('quiet');
if (!ref.equals(read('mute'))) throw Error('Muted audio affects the scene');
function measure(mode){
    const b=read(mode);
    let total=0,large=0;
    for(let i=0;i<b.length;i+=4){
        for(let j=0;j<3;j++){
            let d=Math.abs(ref[i+j]-b[i+j]);
            total+=d;
            large+=d>10;
        }
    }
    const n=b.length*.75;
    console.log(mode, 'mean absolute RGB delta', (total/n).toFixed(3), 'of 255, above 10', (100*large/n).toFixed(3)+'%');
    return total/n;
}
const subtle=measure('default'),strong=measure('strong');
if(!(subtle>0 && subtle<2 && strong>subtle)) throw Error('Unexpected response');
