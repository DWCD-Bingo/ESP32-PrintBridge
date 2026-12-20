const fs=require('fs'),vm=require('vm'),zlib=require('zlib'),crypto=require('crypto'),assert=require('assert/strict');
const source=zlib.gunzipSync(fs.readFileSync('main/web.gz')).toString();
const js=source.split('<script>')[1].split('</script>')[0];
new vm.Script(js);
const ids=Array.from(source.matchAll(/\bid="([^"]+)"/g),m=>m[1]);
assert.equal(ids.length,new Set(ids).size);
for(const m of js.matchAll(/\$\('([^']+)'\)/g))assert.ok(ids.includes(m[1]),'Missing '+m[1]);
const assistant=fs.readFileSync('tools/setup.html','utf8').split('<script>')[1].split('</script>')[0];
new vm.Script(assistant);
const extractRaw=vm.runInThisContext(fs.readFileSync('main/drivers/hp1020/plugin.js','utf8')+'\nextractDriver');
const extract=file=>extractRaw(file,{file:'hp_laserjet_1020.fw.gz',bytes:128999});
(async()=>{
 await assert.rejects(extract(new Blob([Buffer.from('bad')])));
 if(process.argv[2]){
  const b=await extract(new Blob([fs.readFileSync(process.argv[2])]));
  assert.equal(crypto.createHash('sha256').update(b).digest('hex'),'9a6d03c858d9cf64ba86fdbe6cf0beec1297d2e45e606162b19f3857efae4ff4');
  console.log('Owner-supplied plugin OK');
 }
 console.log('Embedded page, assistant, controls and invalid file rejection OK');
})().catch(e=>{console.error(e);process.exitCode=1});
