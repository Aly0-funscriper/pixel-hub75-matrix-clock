#pragma once
static const char PAIRING_PAGE[] PROGMEM=R"PAGE(<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>像素钟 · 配网与天气设置</title>
<style>body{margin:0;background:#101b2b;color:#edf4fc;font:15px/1.6 system-ui,sans-serif}main{max-width:460px;margin:20px auto;padding:18px}h1{font-size:24px;margin:4px 0 10px;color:#ffd76c}h2{font-size:18px;margin:0 0 10px;color:#78d9ff}p{color:#bdcde0;margin:8px 0}form,.card{padding:18px;background:#1b2b41;border-radius:16px;margin-bottom:18px}label{display:block;margin:12px 0 5px;font-size:14px}input{box-sizing:border-box;width:100%;padding:11px;border:1px solid #6884a1;border-radius:8px;background:#0f1e30;color:#fff;font:inherit}button{width:100%;margin-top:16px;padding:12px;border:0;border-radius:8px;background:#ffd76c;color:#182332;font:bold 15px system-ui;cursor:pointer}button.sec{background:#2d4a6e;color:#e6f2ff;margin-top:10px}button:disabled{opacity:.55}.row{display:flex;gap:8px}.row>*{flex:1}.chips{display:flex;flex-wrap:wrap;gap:6px;margin-top:10px}.chip{width:auto;margin:0;padding:6px 10px;font-size:13px;background:#243a56;color:#d6e9ff;border-radius:99px}.list{margin-top:10px;display:flex;flex-direction:column;gap:6px}.item{padding:10px;border-radius:8px;background:#112236;border:1px solid #314b6a;cursor:pointer;text-align:left;color:#edf4fc;margin:0;font-weight:normal}.item b{color:#ffd76c}.error{color:#ffb3ad}.ok{color:#9ce7ba}small{display:block;color:#b4c5d8;margin-top:4px;font-size:12px}#result,#w-result{white-space:pre-line;min-height:24px;margin-top:10px}</style></head>
<body><main><h1>像素钟 · 配网与天气</h1><p>可在本页配置路由器 <strong>2.4GHz Wi-Fi</strong>，以及 <strong>中国地区精准到镇</strong> 的天气定位。</p>
<form id="pairing-form"><h2>1. Wi-Fi 联网设置</h2>
<label for="pair-code">屏幕上的 8 位配对码（默认 00000000）</label><input id="pair-code" type="text" inputmode="numeric" pattern="[0-9]{8}" maxlength="8" value="00000000" autocomplete="one-time-code" required>
<label for="wifi-ssid">要连接的 Wi-Fi 名称</label><input id="wifi-ssid" autocomplete="off" maxlength="32" required><small>填写路由器的 Wi-Fi 名称，区分大小写。</small>
<label for="wifi-password">Wi-Fi 密码</label><input id="wifi-password" type="password" autocomplete="new-password" maxlength="63"><small>开放网络可留空，其他网络填写 8～63 字节密码。</small>
<button id="save" type="submit">保存并连接 Wi-Fi</button>
<div id="result" role="status" aria-live="polite"></div></form>

<div class="card"><h2>2. 中国天气地区（精细到镇）</h2>
<label for="w-query">搜索中国任意省 / 市 / 区县 / 镇 / 街道</label>
<div class="row"><input id="w-query" placeholder="如：横店镇、乌镇、中关村、南山" autocomplete="off"><button id="w-search" type="button" class="sec" style="margin:0;flex:0 0 96px">搜索</button></div>
<small>手机连上路由器并访问时钟局域网 IP 时可直接联网搜全中国乡镇；也可以直接点下方快捷城市或手机定位。</small>
<div id="w-list" class="list"></div>
<div class="chips" id="w-presets"></div>
<button id="w-gps" type="button" class="sec">使用手机当前位置定位（精确到镇/街道）</button>
<label for="w-name">地区名称</label><input id="w-name" value="北京" maxlength="30">
<div class="row"><div><label for="w-lat">纬度 (Lat)</label><input id="w-lat" type="number" step="0.0001" value="39.9042"></div>
<div><label for="w-lon">经度 (Lon)</label><input id="w-lon" type="number" step="0.0001" value="116.4074"></div></div>
<button id="w-save" type="button">保存天气地区并立即刷新</button>
<div id="w-result" role="status" aria-live="polite"></div></div></main>
<script>
function field(id){return document.getElementById(id);}
const PRESETS=[
 ['北京',39.9042,116.4074],['上海',31.2304,121.4737],['广州',23.1291,113.2644],['深圳',22.5431,114.0579],
 ['杭州',30.2741,120.1551],['成都',30.5728,104.0668],['武汉',30.5928,114.3055],['西安',34.3416,108.9398],
 ['南京',32.0603,118.7969],['重庆',29.5630,106.5516],['苏州',31.2989,120.5853],['长沙',28.2282,112.9388]
];
const pbox=field('w-presets');
PRESETS.forEach(([n,la,lo])=>{const b=document.createElement('button');b.type='button';b.className='chip';b.textContent=n;b.onclick=()=>{field('w-name').value=n;field('w-lat').value=la;field('w-lon').value=lo;};pbox.appendChild(b);});
async function savePairing(event){
 event.preventDefault();const button=field('save'),result=field('result');
 if(button.disabled)return;
 const code=field('pair-code').value.trim(),ssid=field('wifi-ssid').value,password=field('wifi-password').value;
 const bytes=s=>new Blob([s]).size;
 result.className='';
 if(!/^[0-9]{8}$/.test(code)){result.textContent='请输入屏幕上的 8 位配对码。';return;}
 if(bytes(ssid)<1||bytes(ssid)>32||(!password?false:bytes(password)<8||bytes(password)>63)){result.textContent='Wi-Fi 名称应为 1～32 字节，密码应为 8～63 字节或留空。';return;}
 button.disabled=true;result.textContent='正在保存，请保持连接…';
 try{
  const response=await fetch('/api/v1/wifi',{method:'PUT',headers:{'Content-Type':'application/json','X-Clock-Token':code},body:JSON.stringify({ssid:ssid,password:password}),cache:'no-store',redirect:'error'});
  const data=await response.json();if(!response.ok)throw new Error(data.error||'保存失败，请重试。');
  field('wifi-password').value='';result.className='ok';result.textContent='已保存。时钟正在连接路由器 Wi-Fi。\n手机现在可以切回该 Wi-Fi；连接结果请在时钟联网页查看。';
 }catch(error){result.className='error';result.textContent=error.message||'连接失败，请检查是否仍连接时钟热点。';}
 finally{button.disabled=false;}
}
field('pairing-form').addEventListener('submit',savePairing);

async function searchTown(){
 const q=field('w-query').value.trim(),list=field('w-list'),res=field('w-result');
 if(!q){res.className='error';res.textContent='请先输入中国地名（可精确到镇/街道）。';return;}
 res.className='';res.textContent='正在检索中国地区…';list.innerHTML='';
 try{
  const ask=async s=>{const r=await fetch('https://geocoding-api.open-meteo.com/v1/search?name='+encodeURIComponent(s)+'&count=8&language=zh&countryCode=CN');const j=await r.json();return j.results||[];};
  let items=await ask(q);
  if(!items.length&&/[镇乡街道区县市]$/.test(q)){items=await ask(q.replace(/(街道|[镇乡区县市])$/,''));}
  if(!items.length){res.className='error';res.textContent='未找到匹配地区，可去掉后缀重试或直接用手机定位。';return;}
  res.className='ok';res.textContent='找到 '+items.length+' 个中国地区，点击选择：';
  items.forEach(it=>{
   const b=document.createElement('button');b.type='button';b.className='item';
   const path=[it.admin1,it.admin2,it.admin3].filter(Boolean).join(' · ');
   b.innerHTML='<b>'+it.name+'</b> '+(path?'('+path+')':'')+'<br><small>纬度 '+it.latitude.toFixed(4)+' / 经度 '+it.longitude.toFixed(4)+'</small>';
   b.onclick=()=>{field('w-name').value=it.name;field('w-lat').value=it.latitude.toFixed(4);field('w-lon').value=it.longitude.toFixed(4);list.innerHTML='';res.className='ok';res.textContent='已选择：'+it.name+'（点击下方保存生效）';};
   list.appendChild(b);
  });
 }catch(e){res.className='error';res.textContent='在线搜索需手机可访问外网（请用路由器局域网 IP 访问本页，或直接手动填经纬度）。';}
}
field('w-search').addEventListener('click',searchTown);
field('w-gps').addEventListener('click',()=>{
 const res=field('w-result');
 if(!navigator.geolocation){res.className='error';res.textContent='当前浏览器不支持定位。';return;}
 res.className='';res.textContent='正在获取手机定位…';
 navigator.geolocation.getCurrentPosition(p=>{
  field('w-lat').value=p.coords.latitude.toFixed(4);field('w-lon').value=p.coords.longitude.toFixed(4);
  if(!field('w-name').value.trim())field('w-name').value='当前位置';
  res.className='ok';res.textContent='定位成功！请点击下方“保存天气地区并立即刷新”。';
 },err=>{res.className='error';res.textContent='定位失败（HTTP 页面部分浏览器会限制 GPS，建议用上方搜索框搜镇名）。';});
});
field('w-save').addEventListener('click',async()=>{
 const res=field('w-result'),code=field('pair-code').value.trim();
 const name=field('w-name').value.trim()||'中国',lat=parseFloat(field('w-lat').value),lon=parseFloat(field('w-lon').value);
 if(!/^[0-9]{8}$/.test(code)){res.className='error';res.textContent='请先在上方填写屏幕上的 8 位配对码。';return;}
 if(isNaN(lat)||isNaN(lon)||lat<3||lat>55||lon<72||lon>136){res.className='error';res.textContent='经纬度超出中国范围（纬度 3~55，经度 72~136）。';return;}
 res.className='';res.textContent='正在保存并刷新天气…';
 try{
  const r=await fetch('/api/v1/weather',{method:'PUT',headers:{'Content-Type':'application/json','X-Clock-Token':code},body:JSON.stringify({name,lat,lon}),cache:'no-store'});
  const d=await r.json();if(!r.ok)throw new Error(d.error||'保存失败');
  res.className='ok';res.textContent='天气地区已保存为：'+name+'（'+lat.toFixed(4)+', '+lon.toFixed(4)+'），时钟正在刷新天气！';
 }catch(e){res.className='error';res.textContent=e.message||'保存失败';}
});
</script></body></html>)PAGE";
