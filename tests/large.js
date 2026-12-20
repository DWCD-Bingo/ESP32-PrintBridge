const fs=require("fs");
const bits=new Uint8Array(620*7016);
let state=42;
for(let i=0;i<620*640;i++){state=(1664525*state+1013904223)>>>0;bits[i]=state>>>24;}
fs.writeFileSync("tests/full.raw",bits);
laser(bits,4960,7016,"20000101000000").arrayBuffer().then(data=>fs.writeFileSync("tests/web.zjs",Buffer.from(data)));
