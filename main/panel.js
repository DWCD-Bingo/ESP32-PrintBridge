let lastReport;
function showDevice(v){
 const d=v.diagnostics;lastReport=d;
 $('slot').textContent='V'+d.version+' · '+d.partition+' · Wi-Fi 断线 '+d.wifiLosses+' 次 · DHCP 重试 '+d.dhcpRetries+' 次';
 $('upgrade').disabled=!v.ap||v.native_busy||[1,3].includes(v.state)||busy;
 $('stage').textContent=d.stage;
 $('device').textContent=[d.manufacturer,d.model].filter(Boolean).join(' ')||'暂无型号';
 $('usb').textContent=d.usb||'尚未枚举';
 $('commands').textContent=d.commands||'未提供';
 $('health').textContent='V'+d.version+' · '+d.reset+' · 已运行 '+d.uptime+' 秒\n内部可用最低 '+d.internalMinKB+' KB · 外部可用 '+d.psramKB+' KB\n'+
 (d.usb?(d.driverMatch?'1020 驱动匹配':'只读识别，暂不支持打印'):'等待连接')+' · '+(d.runtimeStored?'启动文件已保存':'尚未导入启动文件');
 $('runtime').hidden=d.runtimeStored;
 $('import1020').disabled=!v.ap;
 $('where').textContent=v.ap?'选择已获取的 HP 1020 插件或 .fw，文件只传给这块开发板。':'请连接板子热点，在 192.168.4.1 导入。';
}
$('export').onclick=()=>{
 if(!lastReport)return;
 const text=JSON.stringify(lastReport,null,2);
 $('review').hidden=false;$('review').value=text;
 const a=document.createElement('a');
 a.href=URL.createObjectURL(new Blob([text],{type:'application/json'}));
 a.download='printbridge-diagnostics.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),5000)
};
$('import1020').onclick=async()=>{
 if(busy)return;
 busy=true;controls();$('import1020').disabled=true;
 try{
  const b=await extract1020($('plugin').files[0]);
  $('result').textContent=await api('runtime',b);
 }catch(e){$('result').textContent=e.message}
 finally{busy=false;await state()}
};

$('upgrade').onclick=async()=>{
 const file=$('release').files[0],out=$('upgradeStatus');
 if(busy||polling){out.textContent='正在读取状态，请稍后重试';return}
 if(!file||!file.name.endsWith('.ota')||file.size>0x3f0080){out.textContent='请选择签名 .ota 文件';return}
 if(!confirm('将校验并安装 '+file.name+'，成功后自动重启。继续吗？'))return;
 busy=true;controls();$('upgrade').disabled=true;out.textContent='正在写入备用分区，请保持供电…';
 try{out.textContent=await api('update',file)}
 catch(e){out.textContent='连接已中断，请重新连接并检查版本，无法确认升级结果'}
 finally{busy=false;setTimeout(state,4000)}
};
