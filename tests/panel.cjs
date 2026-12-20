// Exercise boot and async actions in the actual packed script against a simulated board.
const fs=require('fs'),vm=require('vm'),zlib=require('zlib'),assert=require('assert/strict');
const html=zlib.gunzipSync(fs.readFileSync('main/web.gz')).toString();
const js=html.split('<script>')[1].split('</script>')[0];
const ctx2d={fillRect(){},fillText(){},strokeRect(){}};
const el=Object.fromEntries(Array.from(html.matchAll(/\bid="([^"]+)"/g),m=>[m[1],{
 value:'',hidden:false,options:[],getContext(){return ctx2d},
 replaceChildren(...a){this.options=a},add(o){this.options.push(o)},focus(){}
}]));
const diag={version:el.upgrade?'2.3.1':'2.2.1',model:'LaserJet 1020',manufacturer:'HP',usb:'03F0:2B17',driverMatch:true,stage:'ready',runtimeStored:false,uptime:18};
const state={ap:true,ip:'0.0.0.0',state:7,jobs:0,phase:'idle',diagnostics:diag};
const sent=[];
async function fetch(path,{headers,body}){
 if(headers['X-Print-Key']!=='correct')return {ok:false,status:403};
 sent.push(path);
 let res;
 if(path==='/state')res=JSON.stringify(state);
 else if(path==='/scan')res=JSON.stringify([{ssid:'LabTest',supported:true,rssi:-55}]);
 else if(path==='/wifi'){
  assert.equal(JSON.parse(body).s,'LabTest');state.ssid='LabTest';state.ip='10.0.0.10';state.phase='online';res='saved';
 }else if(path==='/runtime'){
  assert.equal(body.length,128999);diag.runtimeStored=true;state.state=2;res='saved';
 }else if(path==='/update'){res='update accepted'}
 else throw Error('Unexpected '+path);
 return {ok:true,text:async()=>res};
}
const env=vm.createContext({document:{getElementById:id=>el[id],createElement:()=>({click(){}})},
 setInterval(){},setTimeout:()=>{},Option:class {constructor(k,v){this.text=k;this.value=v}},
 console,TextDecoder,TextEncoder,fetch,Blob,URL,DecompressionStream,confirm:()=>true});
vm.runInContext(js,env);
(async()=>{
 el.key.value='wrong';await el.enter.onclick();assert.equal(el.login.hidden,false);
 el.key.value='correct';await el.enter.onclick();await new Promise(setImmediate);
 assert.equal(el.login.hidden,true);assert.equal(el.panel.hidden,false);
 assert.equal(el.picker.options[1].value,'LabTest');assert.equal(el.go.disabled,true);
 el.picker.value='LabTest';el.picker.onchange();el.pass.value='mock-password';await el.save.onclick();
 assert.equal(el.addr.href,'http://10.0.0.10/');
 el.plugin.files=[new Blob([process.argv[2]?fs.readFileSync(process.argv[2]):new Uint8Array(128999)])];
 await el.import1020.onclick();assert.equal(el.result.textContent,'saved');assert.equal(el.runtime.hidden,true);assert.equal(el.go.disabled,false);
 el.export.onclick();assert.deepEqual(JSON.parse(el.review.value),diag);assert.ok(!el.review.value.includes('LabTest'));
 if(el.upgrade){
  assert.equal(el.upgrade.disabled,false);
  el.release.files=[{size:2100,name:'test.ota'}];await el.upgrade.onclick();
  assert.equal(el.upgradeStatus.textContent,'update accepted');
 }
 state.ap=false;state.state=5;await vm.runInContext('state()',env);
 assert.equal(el.go.disabled,true);assert.equal(el.setup.hidden,true);
 if(el.upgrade)assert.equal(el.upgrade.disabled,true);
 console.log('Login, setup, network, runtime upload, export and permissions OK',sent);
})().catch(e=>{console.error(e);process.exitCode=1});
