// New screen (stage 1). Reuses the posting code in main.cpp and shows it in an Edge app window.
#include <winsock2.h>
#define WinMain OldWinMain
#include "main.cpp"
#undef WinMain
#include <mutex>
#include <shared_mutex>
#include <bcrypt.h>
#include <ctime>
#include <random>

static std::mutex g_lock;
// Held while keys are being used, so a profile cannot be switched halfway through.
static std::shared_mutex g_dir;
static std::string g_text = "Ready.\n", g_key, g_host;
static std::atomic<bool> g_posting{false}, g_halt{false};
static std::atomic<ULONGLONG> g_seen{0};
static void Note(const std::string& t) {
    std::lock_guard<std::mutex> l(g_lock);
    g_text += t + "\n";
    if (g_text.size() > 20000) g_text.erase(0, 8000);
}

static const char* PAGE = R"HTML(<!doctype html><meta charset="utf-8"><title>Lister</title><style>
*{box-sizing:border-box}body{margin:0;height:100vh;display:flex;background:#0d1017;color:#eef0f6;font:14px 'Segoe UI',sans-serif}
nav{width:190px;background:#141824;padding:20px 14px;display:flex;flex-direction:column;gap:8px}main{flex:1;padding:18px 22px;display:flex;flex-direction:column;gap:14px;overflow:auto}
button{height:38px;padding:0 14px;border:0;border-radius:8px;background:#222838;color:#fff;font-weight:600;cursor:pointer}button.on{background:#6355d8}button:disabled{opacity:.4}
input,textarea{width:100%;background:#0f131c;border:1px solid #2a3142;border-radius:8px;color:#eef0f6;padding:9px 12px;font:inherit}
label{display:flex;flex-direction:column;gap:5px;font-size:12px;color:#a3abc0;flex:1}.row{display:flex;gap:10px;flex-wrap:wrap}
section{background:#171b26;border:1px solid #252b3a;border-radius:14px;padding:18px;display:flex;flex-direction:column;gap:12px}
pre{margin:0;height:150px;overflow:auto;white-space:pre-wrap;color:#a3abc0}</style>
<nav><b style="font-size:18px">Lister</b><div id="sites" style="display:flex;flex-direction:column;gap:8px"></div><button id="chatBtn" style="margin-top:auto">AI chat</button><button id="autoBtn">Auto chat</button><button id="apis">Configure APIs</button></nav>
<aside id="chat" hidden style="width:280px;flex:none;background:#171b26;border-right:1px solid #252b3a;padding:14px;flex-direction:column;gap:10px"><div class="row" style="justify-content:space-between;align-items:center"><b>AI chat</b><button id="chatClose">×</button></div>
<div id="msgs" style="flex:1;overflow:auto;white-space:pre-wrap"></div><textarea id="ask" rows="3" placeholder="Ask, then press Enter"></textarea><button id="send" class="on">Send</button></aside>
<dialog id="autoDlg" style="width:460px;background:#171b26;color:#eef0f6;border:1px solid #2a3142;border-radius:14px;padding:18px"><b>Auto chat (GameBoost)</b>
<textarea id="autoMsg" rows="5" style="margin:12px 0" placeholder="Message for new buyers"></textarea><label style="flex-direction:row;align-items:center"><input type="checkbox" id="autoOn" style="width:auto">On</label>
<div class="row" style="margin-top:12px"><button class="on" id="autoSave">Save</button><button id="autoClose">Close</button></div></dialog>
<dialog id="dlg" style="width:560px;background:#171b26;color:#eef0f6;border:1px solid #2a3142;border-radius:14px;padding:18px"><b>API keys</b><div id="keys" style="display:flex;flex-direction:column;gap:10px;margin:14px 0"></div><b>AI settings</b><div style="display:flex;flex-direction:column;gap:10px;margin:14px 0">
<label>Type<select id="aiFormat" style="background:#0f131c;color:#fff;padding:8px;border-radius:8px"><option value="openai">OpenAI-compatible</option><option value="anthropic">Anthropic</option></select></label>
<label>Host<input id="aiHost" placeholder="api.openai.com"></label><label>Path<input id="aiPath" placeholder="/v1/chat/completions"></label><label>Model<input id="aiModel"></label><label>AI API key<input id="aiApiKey" type="password" autocomplete="new-password" placeholder="blank = keep saved"></label></div><div class="row"><button class="on" id="keySave">Save</button><button id="keyClose">Close</button></div></dialog>
<main><div class="row" id="profs"></div><div class="row" id="tabs"></div><div class="row" style="flex-wrap:nowrap">
<section style="flex:1"><label>Title<input id="title"></label><label>Description<textarea id="description" rows="7"></textarea></label>
<div class="row pa"><label>API key<input id="paKey" type="password" placeholder="blank = keep saved"></label><label>API secret<input id="paSecret" type="password" placeholder="blank = keep saved"></label><button id="ids">Save key / Find IDs</button></div><div class="row pa"><label style="min-width:30%">Game ID<input id="paGame"></label><label style="min-width:30%">Server ID<input id="paServer"></label><label style="min-width:30%">Faction ID<input id="paFaction"></label><label style="min-width:30%">Price (USD)<input id="paPrice"></label><label style="min-width:30%">Protection days: 0, 7, 14, 30<input id="paProtect"></label><label style="min-width:30%">Offer days: 3, 7, 14, 30<input id="paDays"></label><label style="min-width:30%">Delivery guarantee<input id="paGuarantee"></label><label style="min-width:30%">Account login name<input id="paLogin"></label><label style="min-width:30%">Picture link (optional)<input id="paShot"></label></div><label class="pa" style="flex-direction:row"><input type="checkbox" id="paAgree" style="width:auto">I accept PlayerAuctions&#39; Secure Seller Delivery Agreement, and for this account I know the parental password, registered phone, email access, owner name and security answer.</label>
<div class="row u7"><label>Game name (e.g. call of duty)<input id="uq"></label><button id="uFind">Find game</button></div><div class="row u7" id="uBox"></div>
<div class="row gs"><label><span id="pl"></span><input id="gbGame"></label><button id="find">Find game</button><button id="load">Load fields</button></div><div class="row gs" id="attrs"></div><div class="row gs"><label><span id="prl"></span><input id="gbPrice"></label><label class="sk">Delivery hours<input id="skHours" type="number"></label></div>
<label class="gb">Picture links (one per line)<textarea id="gbLinks" rows="3"></textarea></label><div class="row gb u7"><label style="min-width:45%">Login<input id="gbUser" autocomplete="off"></label><label style="min-width:45%">Password<input id="gbPass" type="password" autocomplete="new-password"></label><label style="min-width:45%">Email<input id="gbMail" autocomplete="off"></label><label style="min-width:45%">Email password<input id="gbMailPass" type="password" autocomplete="new-password"></label></div><label class="gb" style="flex-direction:row;align-items:center"><input type="checkbox" id="gbManual" style="width:auto">Manual delivery (unticked = automatic)</label><div class="row gb" id="gbWhen"><label>Delivery time<input id="gbTime" type="number" min="1"></label><label>Unit<select id="gbUnit" style="background:#0f131c;color:#fff;padding:8px;border-radius:8px"><option value="minutes">Minutes</option><option value="hours">Hours</option><option value="days">Days</option></select></label></div><label class="u7">More accounts, one per line (optional, not saved)<textarea id="logins" rows="2"></textarea></label>
<div class="row el"><label>Price (USD)<input id="price"></label><label>Accounts (stock)<input id="count" type="number" min="1" max="50"></label><label>Game ID<input id="gameId"></label><label>Delivery time<select id="deliveryTime" style="background:#0f131c;color:#fff;padding:8px;border-radius:8px"><option value="Minute20">20 minutes</option><option value="Hour1">1 hour</option><option value="Hour2">2 hours</option><option value="Hour3">3 hours</option><option value="Hour5">5 hours</option><option value="Hour8">8 hours</option><option value="Hour12">12 hours</option><option value="Day1">1 day</option><option value="Day2">2 days</option><option value="Day3">3 days</option></select></label></div>
<div class="row"><label class="el sk">Times<input id="times" type="number" min="1" max="20"></label></div><div class="row el" id="plats"></div><div class="row el" id="eld"></div></section>
<section class="el sk u7 gb" style="width:290px"><b>Pictures</b><input type="file" id="files" accept="image/png,image/jpeg" multiple><label class="el">Main image<textarea id="mainImage" rows="6"></textarea></label><span class="sk u7" id="shots"></span><button id="clear">Clear pictures</button></section></div>
<div class="row"><button class="on" id="post">Post listings</button><button id="stop">Stop</button><button id="save">Save</button></div>
<section><b>Activity</b><pre id="log"></pre></section></main>
<script>
const key=location.hash.slice(1),$=i=>document.getElementById(i),P=['Battle.net','PlayStation','Xbox','Steam'];
const api=(p,body)=>fetch(p,{method:'POST',headers:{'X-Key':key},body}).then(r=>r.text());
const creds=new Map(),CR=['gbUser','gbPass','gbMail','gbMailPass'],CN=['Login','Password','Email','Email password'];
const F=['deliveryTime','gbTime','gbUnit','title','description','price','count','times','gameId','mainImage','gbGame','gbPrice','skHours','gbLinks','paGame','paServer','paFaction','paPrice','paProtect','paDays','paGuarantee','paLogin','paShot'];let root,cur,site='eldorado';const logins=new Map();
let prof={active:{},list:{}};const acct=()=>prof.active[site]||1;
const mine=()=>root.listings.filter(l=>(l.siteId||'eldorado')==site&&(l.acct||1)==acct());
const fresh=()=>({siteId:site,acct:acct(),skHours:'24',gameId:'35',price:'1.00',count:1,times:1,offerTypeIndex:0,platforms:1,deliveryTime:'Minute20'});
function read(){for(const f of F)cur[f]=$(f).value;cur.count=+cur.count||1;cur.times=+cur.times||1;logins.set(cur,$('logins').value);if(site=='u7buy')creds.set(cur,CR.map(i=>$(i).value));if(site=='gameboost'){const v=CR.map(i=>$(i).value);creds.set(cur,v);cur.gbManual=$('gbManual').checked?'1':'';logins.set(cur,v[0]&&v[1]?v.map((x,i)=>x?CN[i]+': '+x:'').filter(x=>x).join(' | '):'')}
 const d={};document.querySelectorAll('[data-k]').forEach(e=>{const k=e.dataset.k;if(e.multiple)d[k]=[...e.selectedOptions].map(o=>o.value);else if(e.value)d[k]=e.value});if($('attrs').children.length)cur.gbData=JSON.stringify(d)}
function attrs(){if(site=='u7buy'){$('attrs').replaceChildren();u7ui();return}let r={},d={};try{r=JSON.parse(cur.gbRules||'{}');d=JSON.parse(cur.gbData||'{}')}catch{}$('attrs').replaceChildren();if(site=='eldorado')return;
 for(const[k,v]of Object.entries(r)){if(k.endsWith('.*'))continue;const many=r[k+'.*'],vals=(many||v)?.values||[],l=document.createElement('label'),e=document.createElement(vals.length?'select':'input');l.style.minWidth='45%';l.textContent=(v?.label||k).replaceAll('_',' ');e.dataset.k=k;
  if(vals.length){e.multiple=!!many;e.style.cssText='background:#0f131c;color:#fff;padding:8px;border-radius:8px';for(const x of many?vals:['',...vals])e.add(new Option(x,x));for(const o of e.options)o.selected=[].concat(d[k]??'').map(String).includes(o.value)}else e.value=typeof d[k]=='object'?'':d[k]??'';l.append(e);$('attrs').append(l)}}
function show(){$('sites').replaceChildren();for(const[i,n]of[['eldorado','Eldorado'],['gameboost','GameBoost'],['skycoach','Skycoach'],['playerauctions','PlayerAuctions'],['u7buy','U7Buy']])btn($('sites'),n,i==site,()=>{read();site=i;if(!mine().length)root.listings.push(fresh());cur=mine()[0];show()});
 for(const e of document.querySelectorAll('.el,.gs,.gb,.sk,.pa,.u7')){const c=e.classList,on=site=='u7buy'?c.contains('u7'):site=='eldorado'?c.contains('el'):site=='playerauctions'?c.contains('pa'):c.contains('gs')||c.contains(site=='skycoach'?'sk':'gb');e.style.display=on?'':'none'}
 $('pl').textContent=site=='skycoach'?'Product number':'Game slug';$('prl').textContent=site=='skycoach'?'Price':'Price (EUR)';$('logins').value=logins.get(cur)||'';$('paAgree').checked=false;$('shots').textContent=(cur.images||[]).length+' picture(s) added';attrs();
 for(const f of F)$(f).value=cur[f]??({count:1,times:1,gameId:'35'}[f]??'');
 if(!$('deliveryTime').value)$('deliveryTime').value='Minute20';
 $('tabs').replaceChildren();mine().forEach((l,i)=>btn($('tabs'),(i+1)+' · '+(l.title||'New').slice(0,18),l==cur,()=>{read();cur=l;show()}));
 btn($('tabs'),'+',0,()=>{read();cur=fresh();root.listings.push(cur);show()});
 btn($('tabs'),'× Close tab',0,()=>{if(!confirm('Remove this tab? Nothing is deleted on the website.'))return;root.listings.splice(root.listings.indexOf(cur),1);if(!mine().length)root.listings.push(fresh());cur=mine()[0];show()});
 $('plats').replaceChildren();P.forEach((n,i)=>{const on=(cur.platforms>0?cur.platforms:0)>>i&1;btn($('plats'),(on?'✓ ':'')+n,on,()=>{read();cur.platforms=(cur.platforms>0?cur.platforms:0)^(1<<i);show()})})}
function btn(at,text,on,go){const b=document.createElement('button');b.textContent=text;if(on)b.className='on';b.onclick=go;at.append(b)}
const save=()=>{read();return api('/save',JSON.stringify(root))};
$('save').onclick=()=>save().then(show);
$('post').onclick=async()=>{await save();if(site=='u7buy')u7post();else if(site=='playerauctions')pa('post');else if(site=='eldorado')api('/post',String(root.listings.indexOf(cur)));else other('post')};
const pa=act=>api('/pa',JSON.stringify({act,l:cur,key:$('paKey').value,secret:$('paSecret').value,agree:$('paAgree').checked}));
$('ids').onclick=()=>{read();pa('ids')};
const other=act=>api('/do',JSON.stringify({act,l:cur,logins:logins.get(cur)||''}));
$('find').onclick=()=>{read();other('find')};$('load').onclick=async()=>{read();const tab=cur,r=await other('load');if(r){tab.gbRules=r;tab.gbData='{}';if(tab==cur){$('attrs').replaceChildren();attrs()}}};
$('stop').onclick=()=>api('/stop');
$('clear').onclick=()=>{read();if(site=='eldorado')cur.mainImage='';else if(site=='gameboost')cur.gbLinks='';else cur.images=[];show()};
$('files').onchange=async e=>{const tab=cur,at=site;for(const file of e.target.files){if(at=='gameboost'){const p=await api('/keep',file),u=p&&await api('/imgbb',p);if(u){read();tab.gbLinks=(tab.gbLinks?tab.gbLinks.trimEnd()+'\n':'')+u;show()}continue}if(site=='skycoach'||site=='u7buy'){const p=await api('/keep',file);if(p){read();(tab.images??=[]).push(p);show()}continue}const r=await api('/upload',file);if(r){read();let a=[];try{a=[].concat(JSON.parse(tab.mainImage||'[]'))}catch{}a.push(JSON.parse(r));tab.mainImage=JSON.stringify(a);if(tab==cur)$('mainImage').value=tab.mainImage}}e.target.value=''};
const K=[['eldorado','clientId','Eldorado client ID'],['eldorado','clientSecret','Eldorado client secret'],['gameboost','clientId','GameBoost token'],['skycoach','clientId','Skycoach token'],['playerauctions','clientId','PlayerAuctions API key'],['playerauctions','clientSecret','PlayerAuctions API secret'],['imgbb','clientId','ImgBB key (GameBoost pictures)'],['u7buy','clientId','U7Buy AppId'],['u7buy','clientSecret','U7Buy AppSecret']];
async function keys(){const have=JSON.parse(await api('/keys'));$('keys').replaceChildren();for(const[s,f,n]of K){const l=document.createElement('label'),e=document.createElement('input');e.type='password';e.autocomplete='new-password';e.dataset.s=s;e.dataset.f=f;e.placeholder=have[s+'.'+f]?'saved (blank = keep)':'not set';l.textContent=n;l.append(e);$('keys').append(l)}}
const AI=['Format','Host','Path','Model'],history=[];
async function aiLoad(){const c=JSON.parse(await api('/aicfg'));for(const n of AI)$('ai'+n).value=c[n.toLowerCase()]||(n=='Format'?'openai':'');$('aiApiKey').value='';$('aiApiKey').placeholder=c.hasKey?'saved (blank = keep)':'not set'}
$('aiFormat').onchange=()=>{const a=$('aiFormat').value=='anthropic';$('aiHost').value=a?'api.anthropic.com':'api.openai.com';$('aiPath').value=a?'/v1/messages':'/v1/chat/completions'};
const chat=open=>{$('chat').hidden=!open;$('chat').style.display=open?'flex':'none'};
$('chatBtn').onclick=()=>chat($('chat').hidden);$('chatClose').onclick=()=>chat(false);
function say(t){const d=document.createElement('div');d.textContent=t;d.style.marginBottom='10px';$('msgs').append(d);$('msgs').scrollTop=1e9}
async function send(){const q=$('ask').value.trim();if(!q||$('send').disabled)return;read();const tab=cur,at=site;
 const price=at=='eldorado'?'price':at=='playerauctions'?'paPrice':'gbPrice';
 const form={title:tab.title,description:tab.description,price:at=='u7buy'?tab.u7?.price:tab[price],count:tab.count};
 $('ask').value='';say('You: '+q);$('send').disabled=true;history.push({role:'user',content:q});
 try{const t=await api('/ai',JSON.stringify({form,messages:history.slice(-11)}));let j;try{j=JSON.parse(t.slice(t.indexOf('{'),t.lastIndexOf('}')+1))}catch{}
  history.push({role:'assistant',content:t});say('AI: '+(j?.say??t));const c=j?.set;
  if(c){read();for(const k of['title','description'])if(typeof c[k]=='string'&&c[k])tab[k]=c[k];
   if(c.price){if(at=='u7buy')(tab.u7??={onSale:'1'}).price=String(c.price);else tab[price]=String(c.price)}
   if(at=='eldorado'&&Number.isInteger(c.count))tab.count=Math.min(50,Math.max(1,c.count));show()}}
 finally{$('send').disabled=false}}
$('send').onclick=send;$('ask').onkeydown=e=>{if(e.key=='Enter'&&!e.shiftKey){e.preventDefault();send()}};
$('apis').onclick=async()=>{await aiLoad();await keys();$('dlg').showModal()};$('keyClose').onclick=()=>$('dlg').close();
$('keySave').onclick=async()=>{const o={};for(const e of $('keys').querySelectorAll('input'))if(e.value.trim())(o[e.dataset.s]??={})[e.dataset.f]=e.value.trim();await api('/setkeys',JSON.stringify(o));const a={apiKey:$('aiApiKey').value.trim()};for(const n of AI)a[n.toLowerCase()]=$('ai'+n).value.trim();await api('/setai',JSON.stringify(a));await aiLoad();await keys()};
const u7=(act,extra)=>api('/u7',JSON.stringify({act,...extra}));
function pick(label,opts,val,set){const l=document.createElement('label'),e=document.createElement('select');l.style.minWidth='45%';l.textContent=label;e.style.cssText='background:#0f131c;color:#fff;padding:8px;border-radius:8px';e.add(new Option('',''));for(const[v,n]of opts)e.add(new Option(n,v));e.value=val||'';e.onchange=()=>set(e.value);l.append(e);$('uBox').append(l)}
function box(label,val,set){const l=document.createElement('label'),e=document.createElement('input');l.style.minWidth='45%';l.textContent=label;e.value=val||'';e.oninput=()=>set(e.value);l.append(e);$('uBox').append(l)}
let games=[];
function u7ui(){$('uBox').replaceChildren();const u=cur.u7??={onSale:'1'},d=u.detail,redo=()=>{read();u7ui()};
 if(games.length||u.name)pick('Game',games.length?games.map(g=>[g.spuId,g.name]):[[u.spuId,u.name]],u.spuId,async v=>{const g=games.find(x=>x.spuId==v);if(!g)return;const r=await u7('detail',{spu:v});if(!r)return;Object.assign(u,g,{detail:JSON.parse(r),area:[],attrs:{},delivery:''});redo()});
 if(!d)return;
 let nodes=d.areaMode==1?null:d.areaTree||[];u.area??=[];
 if(nodes){for(let i=0;nodes.length;i++){const list=nodes;pick(list[0].areaType,list.map(a=>[String(a.areaId),a.areaName]),u.area[i],v=>{u.area[i]=v;u.area.length=i+1;redo()});const n=list.find(a=>String(a.areaId)==u.area[i]);nodes=n?.children||[]}}
 else[d.platformList,d.regionList,d.serverList].forEach((list,i)=>{if(list?.length)pick(list[0].areaType,list.map(a=>[String(a.areaId),a.areaName]),u.area[i],v=>{u.area[i]=v;redo()})});
 for(const a of d.attributeList||[]){const k=String(a.attributeId),x=u.attrs[k]??={};pick(a.attributeName+(a.attributeIsMust=='1'?' *':''),a.valueList.map(v=>[String(v.spuAttributeId),v.attributeValueName]),x.a,v=>{u.attrs[k]={a:v};redo()});
  const sub=a.valueList.find(v=>String(v.spuAttributeId)==x.a)?.attributeList?.[0];if(sub)pick(sub.attributeName,sub.valueList.map(v=>[String(v.spuAttributeId),v.attributeValueName]),x.b,v=>x.b=v)}
 pick('Delivery method *',(d.deliveryVoList||[]).map(v=>[String(v.deliveryId),v.deliveryTypeName]),u.delivery,v=>{u.delivery=v;u.auto=(d.deliveryVoList.find(x=>String(x.deliveryId)==v)||{}).type==2;redo()});
 if(u.delivery&&!u.auto)pick('Delivery time *',[['10','10 minutes'],['30','30 minutes'],['60','1 hour'],['120','2 hours'],['180','3 hours'],['300','5 hours'],['480','8 hours'],['720','12 hours'],['1080','18 hours'],['1440','1 day'],['4320','3 days']],u.time,v=>u.time=v);
 box('Your price (USD) *',u.price,v=>u.price=v);box('Price paid by buyer (USD) *',u.buyer,v=>u.buyer=v);
 pick('After posting',[['1','Put on sale'],['0','Keep off sale']],u.onSale,v=>u.onSale=v)}
$('uFind').onclick=async()=>{const r=await u7('find',{q:$('uq').value});if(r){games=JSON.parse(r);read();u7ui()}};
async function u7post(){const tab=cur;await u7('post',{l:{...tab,u7:{...tab.u7,detail:undefined}},logins:[(v=>v[0]&&v[1]?v.map((x,i)=>x?CN[i]+': '+x:'').filter(x=>x).join(' | '):'')(creds.get(tab)||[]),logins.get(tab)||''].filter(x=>x).join('\n')})}
function eldUI(){const at=$('eld');at.replaceChildren();if(site!='eldorado')return;
 btn(at,'Load fields',0,async()=>{read();const tab=cur,r=await api('/eload',tab.gameId);if(r){tab.eld=JSON.parse(r);show()}});
 const d=cur.eld;if(!d||d.gameId!=cur.gameId)return;$('plats').replaceChildren();
 for(const[id,name]of Object.entries(d.envs))btn(at,(d.env[id]?'✓ ':'')+name,d.env[id],()=>{read();if(d.env[id])delete d.env[id];else d.env[id]=name;show()});
 const cod=d.gameId=='35';
  if(cod)for(const[k,n,lo,hi]of[['level','Level',1,1000],['prestige','Prestige',0,10],['skins-count','Skins',0,200],['blueprints-count','Blueprints',0,200],['camos-count','Camos',0,1900],['bundles-count','Bundles',0,100]]){
   const id='call-of-duty-'+k,l=document.createElement('label'),e=document.createElement('input');l.style.minWidth='45%';l.textContent=n+' ('+lo+' to '+hi+')';
   e.type='number';e.min=lo;e.max=hi;e.value=d.val[id]??'';e.oninput=()=>{if(e.value!=='')e.value=Math.min(hi,Math.max(lo,Math.trunc(e.value)));d.val[id]=e.value};l.append(e);at.append(l)}
  for(const[id,a]of Object.entries(d.defs)){if(cod&&/^(cod|call-of-duty)-(level|prestige|skins|blueprints|camos|bundles)(-count)?$/.test(id))continue;const num=a.type=='Numeric',l=document.createElement('label'),e=document.createElement(num?'input':'select');l.style.minWidth='45%';l.textContent=a.name;
  if(num)e.type='number';else{e.style.cssText='background:#0f131c;color:#fff;padding:8px;border-radius:8px';e.add(new Option('',''));for(const[v,n]of Object.entries(a.values||{}).sort((x,y)=>parseInt(x[1])-parseInt(y[1])))e.add(new Option(n,v))}
  e.value=d.val[id]||'';e.oninput=()=>d.val[id]=e.value;l.append(e);at.append(l)}}
async function profile(act,n){await save();const r=await api('/profile',JSON.stringify({site,act,n:String(n)}));
 if(r=='busy')return alert('Could not switch. Wait for posting to finish.');
 if(act=='remove'){root.listings=root.listings.filter(l=>!((l.siteId||'eldorado')==site&&l.acct==n))}
 prof=JSON.parse(r);if(!mine().length)root.listings.push(fresh());cur=mine()[0];logins.delete(cur);show();await api('/save',JSON.stringify(root))}
function profUI(){const at=$('profs');at.replaceChildren();const list=[...new Set([1,...(prof.list[site]||[])])].sort((a,b)=>a-b);
 for(const n of list)btn(at,'Profile '+n,n==acct(),()=>{if(n!=acct())profile('use',n)});
 btn(at,'+ Profile',0,()=>profile('add',0));
 if(acct()!=1)btn(at,'Remove profile '+acct(),0,()=>{if(confirm('Remove this profile, its saved keys and its listing tabs from the app?'))profile('remove',acct())})}
const gbUI=()=>{const v=creds.get(cur)||[];CR.forEach((i,n)=>$(i).value=v[n]||'');$('gbUnit').value=cur.gbUnit||'hours';$('gbManual').checked=cur.gbManual=='1';$('gbWhen').style.display=site=='gameboost'&&cur.gbManual=='1'?'':'none'};
$('gbManual').onchange=()=>{$('gbWhen').style.display=$('gbManual').checked?'':'none'};
const show0=show;show=()=>{show0();eldUI();profUI();gbUI()};
const autoShow=t=>{const a=JSON.parse(t);$('autoMsg').value=a.msg||'';$('autoOn').checked=!!a.on;$('autoBtn').textContent='Auto chat: '+(a.on?'ON':'OFF');$('autoBtn').className=a.on?'on':''};
api('/auto').then(autoShow);$('autoBtn').onclick=async()=>{autoShow(await api('/auto'));$('autoDlg').showModal()};$('autoClose').onclick=()=>$('autoDlg').close();
$('autoSave').onclick=async()=>{const msg=$('autoMsg').value.trim();if($('autoOn').checked&&!msg)return alert('Write a message first.');autoShow(await api('/auto',JSON.stringify({on:$('autoOn').checked,msg})));$('autoDlg').close()};
api('/profile').then(p=>{prof=JSON.parse(p);return api('/load')}).then(t=>{root=JSON.parse(t);root.listings??=[];if(!mine().length)root.listings.push(fresh());cur=mine()[0];show()});
setInterval(()=>api('/log').then(t=>{if($('log').textContent!=t){$('log').textContent=t;$('log').scrollTop=1e9}}).catch(()=>{$('log').textContent='The app has closed. Start it again.'}),1000);
</script>)HTML";

static std::string Upload(const std::string& data) {
    bool png = data.rfind("\x89PNG", 0) == 0, jpg = data.rfind("\xFF\xD8\xFF", 0) == 0;
    if (!png && !jpg) { Note("Use a JPG or PNG picture."); return ""; }
    Site site{"eldorado", "Eldorado.gg", json::object()};
    std::string token, err, edge = "----ListerBoundary7d93b2a1";
    bool demo = false;
    if (!Login(site, token, demo, err)) { Note("Login failed: " + err); return ""; }
    if (demo) { Note("Demo mode: picture not uploaded."); return ""; }
    std::string body = "--" + edge + "\r\nContent-Disposition: form-data; name=\"image\"; filename=\"offer." + (png ? "png" : "jpg") +
                       "\"\r\nContent-Type: image/" + (png ? "png" : "jpeg") + "\r\n\r\n" + data + "\r\n--" + edge + "--\r\n";
    Reply r = Https("www.eldorado.gg", "/api/files/me/Offer", body, L"Authorization: Bearer " + Wide(token) +
                    L"\r\nContent-Type: multipart/form-data; boundary=" + Wide(edge) + L"\r\n");
    if (r.status < 200 || r.status >= 300) { Note("Upload failed: HTTP " + std::to_string(r.status)); return ""; }
    json paths = json::parse(r.body).at("localPaths"), ref;
    const char* names[] = {"smallImage", "largeImage", "originalSizeImage"};
    for (int i = 0; i < 3; ++i) {
        std::string p = paths.at(i).get<std::string>();
        ref[names[i]] = p.rfind("/offerimages/", 0) == 0 ? p.substr(13) : p;
    }
    Note("Picture uploaded.");
    return ref.dump();
}

// Eldorado "Load fields": reads platforms and attributes off public account listings of a game.
static void Walk(const json& j, json& envs, json& defs) {
    if (j.is_object() && j.contains("tradeEnvironmentValues") && j["tradeEnvironmentValues"].is_array() &&
        !j["tradeEnvironmentValues"].empty()) {
        std::string name, id;
        for (const auto& v : j["tradeEnvironmentValues"]) {
            name += (name.empty() ? "" : " / ") + Str(v, "value");
            id = Str(v, "id", id);   // the deepest level is the one a listing uses
        }
        if (!id.empty()) envs[id] = name;
    }
    if (j.is_object() && j.contains("attributes") && j["attributes"].is_array())
        for (const auto& a : j["attributes"]) {
            std::string id = Str(a, "id");
            if (id.empty()) continue;
            json& d = defs[id];
            d["name"] = Str(a, "name", id);
            d["type"] = Str(a, "type", "Select");
            if (a.contains("values") && a["values"].is_array())
                for (const auto& v : a["values"])
                    if (!Str(v, "id").empty()) d["values"][Str(v, "id")] = Str(v, "name");
        }
    if (j.is_structured()) for (const auto& child : j) Walk(child, envs, defs);
}

static void CodChoices(json& defs) {
    struct Row { const char *id, *name, *prefix, *number; const char* range[4][2]; };
    static const Row rows[] = {
        {"cod-level", "Level", "level-", "call-of-duty-level", {{"119", "1-19"}, {"2055", "20-55"}, {"5699", "56-99"}, {"100plus", "100+"}}},
        {"cod-prestige", "Prestige", "prestige-", "call-of-duty-prestige", {{"0", "0"}, {"15", "1-5"}, {"69", "6-9"}, {"10plus", "10+"}}},
        {"cod-skins", "Skins", "skins-", "call-of-duty-skins-count", {{"0", "0"}, {"19", "1-9"}, {"1049", "10-49"}, {"50plus", "50+"}}},
        {"cod-blueprints", "Blueprints", "blueprints-", "call-of-duty-blueprints-count", {{"0", "0"}, {"19", "1-9"}, {"1049", "10-49"}, {"50plus", "50+"}}},
        {"cod-camos", "Camos", "camos-", "call-of-duty-camos-count", {{"0", "0"}, {"19", "1-9"}, {"1032", "10-32"}, {"33plus", "33+"}}},
        {"cod-bundles", "Bundles", "bundles-", "call-of-duty-bundles-count", {{"0", "0"}, {"19", "1-9"}, {"1049", "10-49"}, {"50plus", "50+"}}}};
    for (const auto& r : rows) {
        defs[r.id]["name"] = r.name;
        defs[r.id]["type"] = "Select";
        for (const auto& v : r.range) defs[r.id]["values"][std::string(r.prefix) + v[0]] = v[1];
        defs[r.number]["name"] = std::string(r.name) + " (exact number)";
        defs[r.number]["type"] = "Numeric";
    }
}

static std::string EldoradoFields(const std::string& game) {
    if (game.empty() || game.find_first_not_of("0123456789") != std::string::npos) { Note("Game ID must be a number."); return ""; }
    Reply r = Https("www.eldorado.gg", "/api/v1/account-management/offers?gameId=" + game + "&category=Account&pageSize=50",
                    "", L"swagger: Swager request\r\n", L"GET");
    if (r.status != 200) { Note("Load fields failed: HTTP " + std::to_string(r.status)); return ""; }
    json envs = json::object(), defs = json::object();
    Walk(json::parse(r.body), envs, defs);
    if (game == "35") CodChoices(defs);
    if (envs.empty()) { Note("No account listings found for game " + game + "."); return ""; }
    Note("Fields loaded from current listings. A choice nobody is selling right now will be missing.");
    return json{{"gameId", game}, {"envs", envs}, {"defs", defs}, {"env", json::object()}, {"val", json::object()}}.dump();
}

static void PostListing(json root, Listing l, json eld) {
    try {
        Site site{"eldorado", "Eldorado.gg", json::object()};
        const char* defaults[] = {"4-9", "1-9", "2-9", "3-9"};   // Modern Warfare IV
        std::vector<std::pair<std::string, std::string>> targets;
        bool loaded = eld.is_object() && Str(eld, "gameId") == l.gameId;
        const json ticked = loaded ? eld.value("env", json::object()) : json::object();
        json chosen = loaded ? eld.value("val", json::object()) : json::object();
        for (const auto& e : ticked.items())
                if (e.value().is_string()) targets.push_back({e.value().get<std::string>(), e.key()});
        for (int i = 0; i < 4 && !loaded; ++i) {
            if (l.platforms < 0 || !(l.platforms >> i & 1)) continue;
            std::string env = root.contains("platforms") ? Str(root["platforms"].value(PLATFORMS[i], json::object()), "id") : "";
            if (env.empty() && l.gameId != "35") { Note(std::string(PLATFORMS[i]) + " skipped: no platform ID for this game."); continue; }
            targets.push_back({PLATFORMS[i], env.empty() ? defaults[i] : env});
        }
        // Call of Duty needs every exact number. The matching range is worked out from it.
        std::string missing;
        if (loaded && l.gameId == "35") {
            struct Need { const char *number, *range, *prefix, *name; int a, b, c; const char* id[4]; };
            static const Need needs[] = {
                {"call-of-duty-level", "cod-level", "level-", "Level", 19, 55, 99, {"119", "2055", "5699", "100plus"}},
                {"call-of-duty-prestige", "cod-prestige", "prestige-", "Prestige", 0, 5, 9, {"0", "15", "69", "10plus"}},
                {"call-of-duty-skins-count", "cod-skins", "skins-", "Skins", 0, 9, 49, {"0", "19", "1049", "50plus"}},
                {"call-of-duty-blueprints-count", "cod-blueprints", "blueprints-", "Blueprints", 0, 9, 49, {"0", "19", "1049", "50plus"}},
                {"call-of-duty-camos-count", "cod-camos", "camos-", "Camos", 0, 9, 32, {"0", "19", "1032", "33plus"}},
                {"call-of-duty-bundles-count", "cod-bundles", "bundles-", "Bundles", 0, 9, 49, {"0", "19", "1049", "50plus"}}};
            for (const auto& n : needs) {
                std::string v = Str(chosen, n.number);
                if (v.empty() && Str(chosen, n.range) == std::string(n.prefix) + "0") v = "0";
                if (v.empty() || v.size() > 6 || v.find_first_not_of("0123456789") != std::string::npos) {
                    missing += (missing.empty() ? "" : ", ") + std::string(n.name);
                    continue;
                }
                int x = std::stoi(v);
                chosen[n.number] = v;
                chosen[n.range] = std::string(n.prefix) + n.id[x <= n.a ? 0 : x <= n.b ? 1 : x <= n.c ? 2 : 3];
            }
        }
        std::string token, err;
        bool demo = false;
        if (!missing.empty()) Note("Fill the exact number for: " + missing + ". Nothing was posted.");
        else if (targets.empty()) Note("Tick at least one platform.");
        else if (!Login(site, token, demo, err)) Note("Login failed: " + err);
        else for (size_t n = 0, total = targets.size() * l.times; n < total && !g_halt; ++n) {
            const auto& t = targets[n % targets.size()];
            json body;
            if (!BuildPayload(site, l, t.second, body, err)) { Note(err); break; }
            if (loaded) {   // the fields picked on the page replace the saved CoD ones
                json list = json::array();
                for (const auto& v : chosen.items()) {
                    // the exact-count attributes are numbers even if an older saved tab has no definition for them
                    std::string type = v.key().rfind("call-of-duty-", 0) == 0 ? std::string("Numeric")
                                     : Str(eld["defs"].value(v.key(), json::object()), "type", "Select");
                    std::string value = v.value().is_string() ? v.value().get<std::string>() : "";
                    if (value.empty()) continue;
                    if (type == "Numeric") list.push_back({{"id", v.key()}, {"type", type}, {"value", std::stoi(value)}});
                    else list.push_back({{"id", v.key()}, {"type", type}, {"values", json::array({value})}});
                }
                body["augmentedGame"]["offerAttributes"] = list;
            }
            Note("Posting " + std::to_string(n + 1) + "/" + std::to_string(total) + " on " + t.first + "...");
            if (demo) Note("[DEMO] not sent.");
            else {
                Reply r = Https("www.eldorado.gg", TYPE_PATHS[l.type], body.dump(), L"Authorization: Bearer " + Wide(token) + L"\r\n");
                if (r.status < 200 || r.status >= 300) { Note("Failed (HTTP " + std::to_string(r.status) + "): " + r.body.substr(0, 800)); break; }
                Note("Posted.");
            }
            for (int w = 0; w < 100 && n + 1 < total && !g_halt; ++w) Sleep(100);
        }
    } catch (const std::exception& e) { Note(std::string("Error: ") + e.what()); }
    Note("Finished.");
    g_posting = false;
}

struct Job { json in; std::string out; };

// ---- PlayerAuctions: every request is signed with HMAC-SHA256(secret, key + time + body)
static Reply CallPA(const std::string& path, const std::string& body, const wchar_t* verb) {
    json all = ReadJson("api_config.json");
    json c = all.value("playerauctions", json::object());
    std::string key = Str(c, "clientId"), secret = Str(c, "clientSecret"), stamp = std::to_string((long long)std::time(nullptr));
    std::string text = key + stamp + body, sign;
    unsigned char mac[32] = {};
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) == 0) {
        BCRYPT_HASH_HANDLE h = nullptr;
        if (BCryptCreateHash(alg, &h, nullptr, 0, (PUCHAR)secret.data(), (ULONG)secret.size(), 0) == 0) {
            BCryptHashData(h, (PUCHAR)text.data(), (ULONG)text.size(), 0);
            BCryptFinishHash(h, mac, 32, 0);
            BCryptDestroyHash(h);
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    for (unsigned char b : mac) { sign += "0123456789abcdef"[b >> 4]; sign += "0123456789abcdef"[b & 15]; }
    return Https("seller-api.playerauctions.com", path, body, L"X-PA-API-KEY: " + Wide(key) + L"\r\nX-PA-TIMESTAMP: " + Wide(stamp) +
                 L"\r\nX-PA-SIGN: " + Wide(sign) + L"\r\nContent-Type: application/json\r\n", verb);
}

static void PlayerAuctions(const json& in) {
    json l = in.at("l");
    std::string key = Str(in, "key"), secret = Str(in, "secret"), game = Str(l, "paGame");
    if (!key.empty() && !secret.empty()) {
        json all = ReadJson("api_config.json");
        all["playerauctions"] = {{"clientId", key}, {"clientSecret", secret}};
        WriteJson("api_config.json", all);
        Note("PlayerAuctions key saved.");
    }
    bool numeric = !game.empty() && game.find_first_not_of("0123456789") == std::string::npos;
    if (Str(in, "act") == "ids") {
        std::string base = numeric ? "/api/v1/games/" + game + "/account/" : "";
        for (const std::string& path : numeric ? std::vector<std::string>{base + "servers", base + "deliveryTimes"} : std::vector<std::string>{"/api/v1/games"}) {
            Reply r = CallPA(path, "", L"GET");
            Note(path + " HTTP " + std::to_string(r.status) + ": " + r.body.substr(0, 6000));
        }
        return;
    }
    if (!in.value("agree", false)) { Note("Tick the PlayerAuctions agreement box first, only if it is true."); return; }
    auto num = [&](const char* k) { try { return std::stoi(Str(l, k)); } catch (...) { return -1; } };
    double price = 0;
    try { price = std::stod(Str(l, "paPrice")); } catch (...) {}
    std::string title = Str(l, "title"), desc = Str(l, "description"), login = Str(l, "paLogin");
    if (!numeric || num("paServer") < 0 || num("paFaction") < 0 || num("paProtect") < 0 || num("paDays") < 0 ||
        num("paGuarantee") < 0 || price <= 0 || login.empty() || title.size() < 8 || desc.size() < 100) {
        Note("Fill every PlayerAuctions box. Title needs 8+ characters, description 100+."); return;
    }
    json body = {{"gameId", num("paGame")}, {"serverId", num("paServer")}, {"categoryId", num("paFaction")}, {"price", price},
                 {"sellerAfterSaleProtection", num("paProtect")}, {"offerDuration", num("paDays")}, {"title", title},
                 {"offerDesc", desc}, {"agreeCheck", true}, {"isAuto", false},
                 {"manual", {{"loginName", login}, {"retypeLoginName", login}, {"choose1", true}, {"choose2", true},
                             {"choose3", true}, {"choose4", true}, {"choose5", true}, {"deliveryGuarantee", num("paGuarantee")}}}};
    if (!Str(l, "paShot").empty()) body["screenShot"] = Str(l, "paShot");
    static std::atomic<bool> paBusy{false};
    if (paBusy.exchange(true)) { Note("PlayerAuctions is already posting."); return; }
    struct Free { ~Free() { paBusy = false; } } release;
    Note("Posting on PlayerAuctions...");
    Reply r = CallPA("/api/v1/offers/account", body.dump(), L"POST");
    json j = json::parse(r.body, nullptr, false);
    if (j.is_object() && j.value("code", json()) == 10000) Note("Posted on PlayerAuctions.");
    else Note("Failed (HTTP " + std::to_string(r.status) + "): " + r.body.substr(0, 1200));
}
// ---- U7Buy official API (openapi.u7buy.com): Basic auth with AppId:AppSecret
static Reply CallU7(const std::string& path, const std::string& body, const wchar_t* verb,
                    const std::string& type = "application/json") {
    json c = ReadJson("api_config.json").value("u7buy", json::object());
    std::string raw = Str(c, "clientId") + ":" + Str(c, "clientSecret"), b64;
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (size_t i = 0; i < raw.size(); i += 3) {
        unsigned v = (unsigned char)raw[i] << 16;
        if (i + 1 < raw.size()) v |= (unsigned char)raw[i + 1] << 8;
        if (i + 2 < raw.size()) v |= (unsigned char)raw[i + 2];
        b64 += T[v >> 18];
        b64 += T[(v >> 12) & 63];
        b64 += i + 1 < raw.size() ? T[(v >> 6) & 63] : '=';
        b64 += i + 2 < raw.size() ? T[v & 63] : '=';
    }
    return Https("openapi.u7buy.com", "/prod-api/open-api/" + path, body,
                 L"Authorization: Basic " + Wide(b64) + L"\r\nContent-Type: " + Wide(type) + L"\r\n", verb);
}
static bool U7Ok(const Reply& r, json& j) {
    j = json::parse(r.body, nullptr, false);
    if (r.status == 200 && j.is_object() && j.value("code", json()) == 200) return true;
    Note("U7Buy failed (HTTP " + std::to_string(r.status) + "): " + r.body.substr(0, 800));
    return false;
}
static std::string U7Id(const json& v) { return v.is_string() ? v.get<std::string>() : v.is_number() ? v.dump() : ""; }

static std::string U7Buy(const json& in) {
    std::string act = Str(in, "act");
    json j;
    if (act == "find") {
        if (!U7Ok(CallU7("game_service_offer/v2/get_spu_list", "", L"GET"), j)) return "";
        auto lower = [](std::string v) { for (char& c : v) if (c >= 'A' && c <= 'Z') c += 32; return v; };
        std::string q = lower(Str(in, "q"));
        json found = json::array();
        for (const auto& game : j.at("data")) {
            std::string name = Str(game, "entityName");
            if (lower(name).find(q) == std::string::npos) continue;
            for (const auto& spu : game.value("spuList", json::array()))
                if (Str(spu, "businessName") == "Accounts")
                    found.push_back({{"spuId", U7Id(spu.at("spuId"))}, {"entityId", U7Id(game.at("entityId"))},
                                     {"businessId", U7Id(spu.at("businessId"))}, {"name", name}});
        }
        Note(found.empty() ? "No account game matched." : "Choose the game from the list.");
        return found.dump();
    }
    if (act == "detail") {
        std::string spu = Str(in, "spu");
        if (spu.empty() || spu.find_first_not_of("0123456789") != std::string::npos) return "";
        if (!U7Ok(CallU7("game_service_offer/v2/get_spu_detail?spuId=" + spu, "", L"GET"), j)) return "";
        return j.at("data").dump();
    }
    if (act != "post") return "";

    static std::atomic<bool> busy{false};
    if (busy.exchange(true)) { Note("U7Buy is already posting."); return ""; }
    struct Free { ~Free() { busy = false; } } release;
    const json& l = in.at("l");
    json u = l.value("u7", json::object());
    std::string title = Str(l, "title"), desc = Str(l, "description"), delivery = Str(u, "delivery");
    bool automatic = u.value("auto", false);
    double price = 0, buyer = 0;
    try { price = std::stod(Str(u, "price")); buyer = std::stod(Str(u, "buyer")); } catch (...) {}
    json keys = json::array();
    std::string line;
    for (char c : Str(in, "logins") + "\n") {
        if (c == '\n') { if (!line.empty()) keys.push_back({{"encrypted", line}}); line.clear(); }
        else if (c != '\r') line += c;
    }
    if (Str(u, "spuId").empty() || title.empty() || desc.empty() || delivery.empty() || price <= 0 || buyer <= 0 ||
        (automatic ? keys.empty() : Str(u, "time").empty())) {
        Note("U7Buy needs a game, title, description, both prices, delivery method, and logins (automatic) or delivery time (manual).");
        return "";
    }
    json area = u.value("area", json::array()), attrs = json::array();
    auto part = [&](size_t i) { return i < area.size() && area[i].is_string() ? area[i].get<std::string>() : std::string(); };
    for (const auto& a : u.value("attrs", json::object()))
        if (!Str(a, "a").empty()) attrs.push_back({{"spuAttributeIdA", Str(a, "a")}, {"spuAttributeIdB", Str(a, "b")}});

    std::string pictures;
    for (const auto& file : l.value("images", json::array())) {
        if (!file.is_string()) continue;
        std::ifstream f(std::filesystem::u8path(file.get<std::string>()), std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        bool png = data.rfind("\x89PNG", 0) == 0, jpg = data.rfind("\xFF\xD8\xFF", 0) == 0;
        if (!png && !jpg) continue;
        std::string edge = "----ListerBoundary7d93b2a1";
        std::string body = "--" + edge + "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"offer." +
                           (png ? "png" : "jpg") + "\"\r\nContent-Type: image/" + (png ? "png" : "jpeg") +
                           "\r\n\r\n" + data + "\r\n--" + edge + "--\r\n";
        if (!U7Ok(CallU7("offer_common/picture/upload", body, L"POST", "multipart/form-data; boundary=" + edge), j)) return "";
        json d = j.value("data", json::object());
        std::string id = d.contains("ossId") ? U7Id(d["ossId"]) : d.contains("id") ? U7Id(d["id"]) : "";
        if (id.empty()) { Note("Picture uploaded but no ID recognised, nothing posted: " + j.dump().substr(0, 500)); return ""; }
        pictures += (pictures.empty() ? "" : ",") + id;
    }

    json body = {{"spuId", Str(u, "spuId")}, {"entityId", Str(u, "entityId")}, {"businessId", Str(u, "businessId")},
                 {"offerName", title}, {"description", desc}, {"platId", part(0)}, {"regionId", part(1)},
                 {"serverId", part(2)}, {"spuAttrList", attrs}, {"deliveryType", delivery},
                 {"inventory", automatic ? (int)keys.size() : 1}, {"inventoryWarning", 1},
                 {"stockPrice", Str(u, "price")}, {"priceUsd", Str(u, "buyer")},
                 {"onSale", Str(u, "onSale") == "0" ? 0 : 1}};
    if (automatic) body["keys"] = keys; else body["deliveryTime"] = Str(u, "time");
    if (!pictures.empty()) body["pictureIds"] = pictures;
    if (U7Ok(CallU7("game_service_offer/v2", body.dump(), L"POST"), j))
        Note("U7Buy offer created. Check it on the site before posting again.");
    return "";
}

static LRESULT CALLBACK Hidden(HWND h, UINT m, WPARAM w, LPARAM lp) {   // runs GameBoost and Skycoach code from main.cpp
    if (m == WM_APP_LOG) { std::unique_ptr<std::string> t((std::string*)lp); Note(*t); return 0; }
    if (m == WM_APP_DONE) { g_busy = false; Note("Finished."); return 0; }
    if (m == WM_APP + 20) {
        Job& job = *(Job*)lp;
        try {
            Listing l = FromJson(job.in.at("l"));
            l.gbLogins = Str(job.in, "logins");
            std::string act = Str(job.in, "act");
            bool sky = l.siteId == "skycoach";
            if (g_busy) { Note("Already posting."); return 0; }
            Set(g_c[C_GBGAME], l.gbGame);
            SetData(json::object());
            l.gbRules = act == "load" ? "" : l.gbRules;
            g_list = {l};
            g_cur = 0;
            if (act == "find") { if (sky) SkyFind(); else GameBoostFind(); }
            else if (act == "load") {
                if (sky) SkyLoad(); else GameBoostLoad();
                if (HWND popup = FindWindowW(L"GbAttrWindow", nullptr)) DestroyWindow(popup);
                job.out = g_list[0].gbRules;
            } else if (act == "post") { g_stop = false; if (sky) SkycoachPost(l); else GameBoostPost(l); }
        } catch (const std::exception& e) { Note(std::string("Error: ") + e.what()); }
        return 0;
    }
    return DefWindowProcW(h, m, w, lp);
}

static std::string Chat(const json& in) {
    json cfg = ReadJson("ai_config.json");
    if (Str(cfg, "apiKey").empty()) return "Add your AI key in Configure APIs first.";
    bool claude = Str(cfg, "format") == "anthropic";
    std::string rules = std::string(AI_RULES) + " Current form: " + in.at("form").dump();
    json msgs = json::array();
    for (const auto& m : in.at("messages"))
        if (!(claude && msgs.empty() && Str(m, "role") != "user")) msgs.push_back(m);
    json body = {{"model", Str(cfg, "model")}};
    if (claude) { body["system"] = rules; body["max_tokens"] = 2000; }
    else msgs.insert(msgs.begin(), json{{"role", "system"}, {"content", rules}});
    body["messages"] = msgs;
    std::wstring key = Wide(Str(cfg, "apiKey"));
    Reply r = Https(Str(cfg, "host"), Str(cfg, "path"), body.dump(), claude ?
        L"x-api-key: " + key + L"\r\nanthropic-version: 2023-06-01\r\nContent-Type: application/json\r\n" :
        L"Authorization: Bearer " + key + L"\r\nContent-Type: application/json\r\n");
    if (r.status != 200) return "AI error (HTTP " + std::to_string(r.status) + "): " + r.body.substr(0, 600);
    json j = json::parse(r.body);
    if (!claude) return j.at("choices").at(0).at("message").at("content").get<std::string>();
    std::string text;
    for (const auto& b : j.at("content")) text += Str(b, "text");
    return text;
}

// Profiles per website. api_config.json[site] is always the selected one, the others wait in "saved".
static std::string Profile(const std::string& body) {
    std::unique_lock<std::shared_mutex> only(g_dir);   // waits for requests still running
    json cfg = ReadJson("api_config.json");
    if (std::filesystem::exists("api_config.json") && !cfg.is_object()) { Note("api_config.json is broken. Fix it first."); return "busy"; }
    if (!cfg.is_object()) cfg = json::object();
    if (!cfg.contains("saved")) {   // bring over keys from the older "Profile 2" folder
        cfg["saved"] = json::object();
        json old = ReadJson("profile2/api_config.json");
        if (old.is_object())
            for (const auto& e : old.items()) cfg["saved"][e.key()]["2"] = e.value();
        WriteJson("api_config.json", cfg);
    }
    if (!body.empty()) {
        if (g_posting || g_busy) return "busy";
        json in = json::parse(body);
        std::string site = Str(in, "site"), act = Str(in, "act"), n = Str(in, "n");
        if (site != "eldorado" && site != "gameboost" && site != "skycoach" && site != "playerauctions" && site != "u7buy") return "busy";
        std::string cur = std::to_string(cfg.value("active", json::object()).value(site, 1));
        json& slots = cfg["saved"][site];
        slots[cur] = cfg.value(site, json::object());
        if (act == "add") {
            int top = 1;
            for (const auto& e : slots.items()) top = std::max(top, std::stoi(e.key()));
            n = std::to_string(top + 1);
            slots[n] = json::object();
        } else if (act == "remove") {
            if (n == "1") return "busy";
            slots.erase(n);
            n = "1";
        }
        if (!slots.contains(n)) slots[n] = json::object();
        cfg[site] = slots[n];
        cfg["active"][site] = std::stoi(n);
        WriteJson("api_config.json", cfg);
        Note(site + ": profile " + n + " selected.");
    }
    json out = {{"active", cfg.value("active", json::object())}, {"list", json::object()}};
    for (const auto& site : cfg["saved"].items())
        for (const auto& e : site.value().items()) out["list"][site.key()].push_back(std::stoi(e.key()));
    return out.dump();
}

// Auto chat: messages the buyer once for each GameBoost order placed after it was switched on.
static std::mutex g_chat;
static void AutoChat() {
    for (;;) {
        Sleep(60000);
        try {
            std::shared_lock<std::shared_mutex> use(g_dir);
            std::lock_guard<std::mutex> one(g_chat);
            json a = ReadJson("autochat.json");
            if (!a.is_object() || !a.value("on", false) || Str(a, "msg").empty()) continue;
            json cfg = ReadJson("api_config.json");
            std::vector<std::string> tokens{Str(cfg.value("gameboost", json::object()), "clientId")};
            json others = cfg.value("saved", json::object()).value("gameboost", json::object());
            for (const auto& e : others.items())
                if (e.key() != std::to_string(cfg.value("active", json::object()).value("gameboost", 1)))
                    tokens.push_back(Str(e.value(), "clientId"));
            for (const std::string& token : tokens) {
            if (token.empty()) continue;
            std::wstring auth = L"Authorization: Bearer " + Wide(token) + L"\r\nAccept: application/json\r\nContent-Type: application/json\r\n";
            Reply r = Https("api.gameboost.com", "/v2/account-orders?sort=-created_at&per_page=50", "", auth, L"GET");
            if (r.status != 200) { Note("Auto chat: could not read orders, HTTP " + std::to_string(r.status)); continue; }
            for (const auto& o : json::parse(r.body).at("data")) {
                long long id = o.value("id", 0LL);
                bool sent = false;
                for (const auto& x : a["sent"]) if (x == id) sent = true;
                if (!id || sent || Str(o, "status") == "refunded" || !o.contains("created_at") ||
                    !o["created_at"].is_number() || o["created_at"].get<long long>() < a.value("since", 0LL)) continue;
                a["sent"].push_back(id);   // saved first, so a buyer is never messaged twice
                WriteJson("autochat.json", a);
                Reply m = Https("api.gameboost.com", "/v2/account-orders/" + std::to_string(id) + "/messages",
                                json{{"message", Str(a, "msg")}}.dump(), auth, L"POST");
                Note("Auto chat: order " + std::to_string(id) + (m.status >= 200 && m.status < 300 ? " messaged." :
                     " NOT confirmed (HTTP " + std::to_string(m.status) + "). Check it yourself."));
            }
            }
        } catch (const std::exception& e) { Note(std::string("Auto chat: ") + e.what()); }
    }
}

static void Serve(SOCKET c) {
    std::string req;
    char buf[8192];
    size_t head = std::string::npos, length = 0;
    int got;
    const size_t LIMIT = 12 * 1024 * 1024;
    while ((got = recv(c, buf, sizeof buf, 0)) > 0 && req.size() < LIMIT + 65536) {
        req.append(buf, got);
        if (head == std::string::npos && (head = req.find("\r\n\r\n")) != std::string::npos) {
            size_t at = req.find("Content-Length: ");
            if (at < head) length = strtoul(req.c_str() + at + 16, nullptr, 10);
        }
        if (head != std::string::npos && length > LIMIT) {   // read and discard, so the page gets the answer
            for (size_t have = req.size() - head - 4; have < length && (got = recv(c, buf, sizeof buf, 0)) > 0;) have += got;
            break;
        }
        if (head != std::string::npos && req.size() >= head + 4 + length) break;
    }
    std::string out, status = "200 OK", type = "text/plain";
    if (head != std::string::npos && (length > LIMIT || req.size() < head + 4 + length)) {
        status = "413 Payload Too Large";
        Note("That file is over 12 MB or did not arrive whole. Nothing was saved or uploaded.");
        head = std::string::npos;
    }
    if (head != std::string::npos) try {
        std::string headers = req.substr(0, head), body = req.substr(head + 4);
        bool local = headers.find("Host: " + g_host) != std::string::npos;
        if (local && req.rfind("GET / ", 0) == 0) { out = PAGE; type = "text/html"; }
        else if (!local || headers.find(g_key) == std::string::npos) status = "403 Forbidden";
        else {   // only the page, which knows the key, reaches these
            g_seen = GetTickCount64();
            std::shared_lock<std::shared_mutex> use(g_dir, std::defer_lock);
            if (req.rfind("POST /profile", 0) != 0) use.lock();
            if (req.rfind("POST /profile", 0) == 0) out = Profile(body);
            else if (req.rfind("POST /load", 0) == 0) out = ReadJson("listings.json").dump(-1, ' ', false, json::error_handler_t::replace);
            else if (req.rfind("POST /keys", 0) == 0) {   // only says which keys exist, never sends them back
                json all = ReadJson("api_config.json"), have = json::object();
                for (const auto& site : all.items())
                    if (site.value().is_object())
                        for (const auto& f : site.value().items())
                            have[site.key() + "." + f.key()] = f.value().is_string() && !f.value().get<std::string>().empty();
                out = have.dump();
            }
            else if (req.rfind("POST /setkeys", 0) == 0) {
                json in = json::parse(body), all = ReadJson("api_config.json");
                if (!all.is_object()) all = json::object();
                for (const auto& site : in.items()) {
                    if (!all[site.key()].is_object()) all[site.key()] = json::object();
                    for (const auto& f : site.value().items()) all[site.key()][f.key()] = f.value();
                }
                WriteJson("api_config.json", all);
                Note("API keys saved.");
            }
            else if (req.rfind("POST /aicfg", 0) == 0) {
                json cfg = ReadJson("ai_config.json");
                if (!cfg.is_object()) cfg = json::object();
                cfg["hasKey"] = !Str(cfg, "apiKey").empty();
                cfg.erase("apiKey");
                out = cfg.dump();
            }
            else if (req.rfind("POST /setai", 0) == 0) {
                json in = json::parse(body), cfg = ReadJson("ai_config.json");
                if (!cfg.is_object()) cfg = json::object();
                if (Str(cfg, "host") != Str(in, "host")) cfg.erase("apiKey");   // never send a key to a new host
                for (const auto& f : in.items())
                    if (f.key() != "apiKey" || !Str(in, "apiKey").empty()) cfg[f.key()] = f.value();
                if (!Str(cfg, "host").empty()) WriteJson("ai_config.json", cfg);
            }
            else if (req.rfind("POST /ai", 0) == 0) out = Chat(json::parse(body));
            else if (req.rfind("POST /eload", 0) == 0) out = EldoradoFields(body);
            else if (req.rfind("POST /auto", 0) == 0) {
                std::lock_guard<std::mutex> one(g_chat);
                json a = ReadJson("autochat.json");
                if (!a.is_object()) a = json::object();
                if (!body.empty()) {
                    json in = json::parse(body);
                    bool on = in.value("on", false);
                    if (on && !a.value("on", false)) a["since"] = (long long)std::time(nullptr);
                    a["on"] = on;
                    a["msg"] = Str(in, "msg");
                    if (!a.contains("sent")) a["sent"] = json::array();
                    WriteJson("autochat.json", a);
                    Note(on ? "Auto chat ON." : "Auto chat OFF.");
                }
                out = a.dump();
            }
            else if (req.rfind("POST /log", 0) == 0) { std::lock_guard<std::mutex> l(g_lock); out = g_text; }
            else if (req.rfind("POST /save", 0) == 0) { json j = json::parse(body); if (j.is_object()) WriteJson("listings.json", j); }
            else if (req.rfind("POST /upload", 0) == 0) out = Upload(body);
            else if (req.rfind("POST /stop", 0) == 0) { g_halt = true; g_stop = true; }
            else if (req.rfind("POST /do", 0) == 0) { Job job{json::parse(body), ""}; SendMessageW(g_wnd, WM_APP + 20, 0, (LPARAM)&job); out = job.out; }
            else if (req.rfind("POST /imgbb", 0) == 0) {
                std::string imgKey = Str(ReadJson("api_config.json").value("imgbb", json::object()), "clientId");
                if (imgKey.empty() || imgKey.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
                    Note("Enter your ImgBB key in Configure APIs first.");
                else if (body.rfind("pictures\\", 0) == 0 && body.find("..") == std::string::npos)
                    out = UploadImgBB(body, imgKey);
                if (!out.empty()) Note("Picture uploaded to ImgBB.");
            }
            else if (req.rfind("POST /u7", 0) == 0) out = U7Buy(json::parse(body));
            else if (req.rfind("POST /pa", 0) == 0) PlayerAuctions(json::parse(body));
            else if (req.rfind("POST /keep", 0) == 0) {
                CreateDirectoryW(L"pictures", nullptr);
                out = "pictures\\" + std::to_string(GetTickCount64()) + (body.rfind("\x89PNG", 0) == 0 ? ".png" : ".jpg");
                std::ofstream(out, std::ios::binary) << body;
            }
            else if (req.rfind("POST /post", 0) == 0 && !g_posting.exchange(true)) {
                json root = ReadJson("listings.json");
                Listing l = FromJson(root.at("listings").at(std::stoul(body)));
                g_halt = false;
                json eld = root["listings"][std::stoul(body)].value("eld", json::object());
                std::thread(PostListing, root, l, eld).detach();
            }
        }
    } catch (const std::exception& e) { Note(std::string("Error: ") + e.what()); if (req.rfind("POST /post", 0) == 0) g_posting = false; }
    std::string reply = "HTTP/1.1 " + status + "\r\nContent-Type: " + type + "; charset=utf-8\r\nContent-Length: " +
                        std::to_string(out.size()) + "\r\nConnection: close\r\n\r\n" + out;
    for (size_t sent = 0; sent < reply.size();) {
        int n = send(c, reply.data() + sent, (int)(reply.size() - sent), 0);
        if (n <= 0) break;
        sent += n;
    }
    closesocket(c);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    FindDataFolder();
    g_inst = inst;
    WNDCLASSW wc = {};
    wc.lpfnWndProc = Hidden;
    wc.hInstance = inst;
    wc.lpszClassName = L"ListerHidden";
    RegisterClassW(&wc);
    g_wnd = CreateWindowExW(0, L"ListerHidden", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, inst, nullptr);
    for (int id : {C_GBGAME, C_GBDATA})
        g_c[id] = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_MULTILINE, 0, 0, 1, 1, g_wnd, nullptr, inst, nullptr);
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   // this PC only
    int size = sizeof a;
    if (bind(s, (sockaddr*)&a, size) || listen(s, 16) || getsockname(s, (sockaddr*)&a, &size)) return 1;
    std::random_device random;
    for (int i = 0; i < 6; ++i) g_key += std::to_string(random());
    g_host = "127.0.0.1:" + std::to_string(ntohs(a.sin_port));
    std::wstring url = L"--app=http://" + Wide(g_host) + L"/#" + Wide(g_key);
    ShellExecuteW(nullptr, L"open", L"msedge.exe", url.c_str(), nullptr, SW_SHOWNORMAL);
    g_seen = GetTickCount64();
    std::thread([] {   // quit a few minutes after the window is closed
        for (;;) { Sleep(5000); if (!g_posting && !g_busy && GetTickCount64() - g_seen > 180000) ExitProcess(0); }
    }).detach();
    std::thread(AutoChat).detach();
    std::thread([s] {
        for (;;) {
            SOCKET c = accept(s, nullptr, nullptr);
            if (c != INVALID_SOCKET) std::thread(Serve, c).detach();
        }
    }).detach();
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}