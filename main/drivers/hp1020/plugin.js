// Extract just the HP 1020 firmware. No executable from the plugin is run.
async function inflateLimited(data,max){
 if(!globalThis.DecompressionStream)throw Error('请使用新版电脑 Chrome 或 Edge，或直接导入 .fw');
 const r=new Blob([data]).stream().pipeThrough(new DecompressionStream('gzip')).getReader();
 const bytes=new Uint8Array(max);let n=0;
 try{
  for(;;){
   const {value,done}=await r.read();if(done)break;
   if(n+value.length>max)throw Error('文件解压过大');
   bytes.set(value,n);n+=value.length;
  }
 }finally{await r.cancel()}
 return bytes.subarray(0,n);
}
async function extract1020(file){
 if(!file||!file.size||file.size>2097152)throw Error('请选取 1020 插件或 .fw 文件');
 let data=new Uint8Array(await file.arrayBuffer());
 if(data[0]===31&&data[1]===139){
  const tar=await inflateLimited(data,4194304);
  const str=(p,n)=>new TextDecoder().decode(tar.subarray(p,p+n)).split('\0')[0].trim();
  for(let i=0;i+512<=tar.length;){
   let name=str(i,100),size=parseInt(str(i+124,12),8);
   if(!name||!Number.isSafeInteger(size)||size<0||i+512+size>tar.length)break;
   if(name==='hp_laserjet_1020.fw.gz'){
    data=await inflateLimited(tar.subarray(i+512,i+512+size),128999);break;
   }
   i+=512+Math.ceil(size/512)*512;
  }
 }
 if(data.length!==128999)throw Error('文件不匹配，请选择 hp_laserjet_1020.plugin 或原始 .fw');
 return data;
}
