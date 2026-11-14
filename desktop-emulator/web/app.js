'use strict';
const $=id=>document.getElementById(id);
let catalog,group,shot,tab='screens',state={windows:[]},assetPage=0;
const imgCache=new Map();
function readable(s){return s.name||s.guid||s.id;}
new ResizeObserver(entries=>{const wrap=entries[0].target,style=getComputedStyle(wrap),px=parseFloat(style.paddingLeft)+parseFloat(style.paddingRight),py=parseFloat(style.paddingTop)+parseFloat(style.paddingBottom),scale=Math.min(1,(wrap.clientWidth-px)/800);$('display').style.transform=`scale(${scale})`;wrap.style.height=(480*scale+py+2)+'px';}).observe(document.querySelector('.display-wrap'));
function el(tag,cls,text){const e=document.createElement(tag);if(cls)e.className=cls;if(text!==undefined)e.textContent=text;return e;}
function position(e,r){Object.assign(e.style,{left:r[0]+'px',top:r[1]+'px',width:r[2]+'px',height:r[3]+'px'});}
function message(text,error=false){$('notice').textContent=text;$('notice').classList.toggle('error',error);}
async function api(path,body){const r=await fetch('/api/'+path,body===undefined?{}:{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});const data=await r.json();if(!r.ok)throw Error(data.error||'Request failed');return data;}
function matching(){const search=$('search').value.toLowerCase();return group.shots.filter(s=>s.name.toLowerCase().includes(search)||readable(s).toLowerCase().includes(search)||s.records.some(r=>r.label.toLowerCase().includes(search)));}
function list(){
 $('list').replaceChildren();if(tab==='assets'){assets();return;}
 for(const s of matching()){const button=el('button',s===shot?'selected':'',readable(s));button.append(el('small','',`${s.name||s.guid} · ${s.layout==='resource'?`${s.records.length-1} controls`:'runtime layout'}`));button.onclick=()=>choose(s);$('list').append(button);}
}
function choose(s){shot=s;renderFirmware();list();}
function image(url){if(!imgCache.has(url)){const i=new Image();i.src=url;imgCache.set(url,i);}return imgCache.get(url);}
function visibleText(record){return record.label&&(!/^\d+$/.test(record.label)||$('placeholders').checked);}
function picture(resource,r,container){const e=el('img','resource-image');e.src=resource.url;e.alt='';e.style.width=resource.width+'px';e.style.height=resource.height+'px';container.append(e);}
function renderFirmware(){
 $('firmware').replaceChildren();$('screenTitle').textContent=readable(shot);$('screenInfo').textContent=`${shot.name||shot.guid} · ${group.group} · ${shot.index+1}/${group.shots.length}`;
 $('firmwareName').textContent=`Recovered resource name: ${shot.name||'(unnamed)'} · Resource ID: ${shot.id} · GUID: ${shot.guid}`;
 if(shot.background){const bg=el('img');bg.src=group.images[shot.background].url;Object.assign(bg.style,{position:'absolute',left:'0',top:'0'});$('firmware').append(bg);}
 if(shot.layout==='runtime'){
  const p=el('div','placeholder');p.append(el('strong','',readable(shot)),el('span','','This screen’s controls are created by the original executable. Its resource template is empty; the complete layout is not emulated yet.'));$('firmware').append(p);
 }else{
  for(const r of shot.records.slice(1)){
   if(!(r.style&0x10000000))continue;
   const node=el(r.kind===8?'button':'div','control resource-button');position(node,r.rect);node.title=`Control ${r.tag} · ${r.label||r.name}`;
   const ref=r.refs.find(x=>group.images[x]);if(ref)picture(group.images[ref],r.rect,node);
   if(visibleText(r)){const label=el('span','resource-label',r.label),tr=r.textRect||[0,0,r.rect[2],r.rect[3]];position(label,[tr[0],tr[1],Math.max(0,tr[2]-tr[0]),Math.max(0,tr[3]-tr[1])]);label.style.fontSize=(r.fontSize||20)+'px';node.append(label);}
   node.onclick=()=>message(`Control ${r.tag}${r.label?' — '+r.label:''}. Its firmware action is not emulated; browse another screen using the list.`);$('firmware').append(node);
  }
 }
 message(shot.layout==='resource'?'Recovered navigation layout. Original artwork and control geometry; labels supplied by the firmware at runtime are not reproduced yet.':'Runtime layout unavailable. You can browse this system’s original artwork using the Artwork tab.');
}
function renderNative(){
 $('native').replaceChildren();$('calls').textContent=state.apiCalls?`(${state.apiCalls} calls)`:'';$('runtimeLog').textContent=state.virtualLog||'No runtime log yet.';
 if(!$('overlay').checked)return;
 const hosts=new Map([[42,$('native')]]);
 for(const w of state.windows){
  let node;
  if(w.class==='AzeraMenuAppWindow'){
   node=el('div','control native-window');position(node,w.rect);hosts.get(w.parent)?.append(node);
   if(w.style&0xc00000){node.append(el('div','native-title',w.title));const client=el('div');Object.assign(client.style,{position:'absolute',top:'25px',left:'0',right:'0',bottom:'0'});node.append(client);hosts.set(w.hwnd,client);}else hosts.set(w.hwnd,node);
  }else{
   const interactive=w.class==='BUTTON'||w.class==='AzeraMenuAppButton';node=el(interactive?'button':'div','control '+(interactive?'native-button':'native-label'),w.title);position(node,w.rect);hosts.get(w.parent)?.append(node);if(interactive)node.onclick=async()=>{try{state=await api('click',{hwnd:w.hwnd});renderNative();}catch(e){message(e.message,true);}};
  }
 }
}
async function reset(){try{state=await api('reset',{mode:$('runtimeMode').value});renderNative();message('ARM DLL restarted. Tap Homebrew to open the app.');}catch(e){message(e.message,true);}}
function setTab(value){tab=value;for(const [id,name]of [['screensTab','screens'],['assetsTab','assets'],['editorTab','editor']])$(id).classList.toggle('active',name===value);$('editorPanel').hidden=value!=='editor';$('catalogPanel').hidden=value==='editor';$('assetGrid').hidden=value!=='assets';list();}
function projectData(){return JSON.parse($('project').value);}
function writeProject(data){$('project').value=JSON.stringify(data,null,2);message('Project changed. Build & preview to execute this version.');}
function designerScreens(){try{const data=projectData(),prior=$('projectScreen').value;$('projectScreen').replaceChildren();for(const screen of data.screens){const option=el('option','',screen.title);option.value=screen.id;$('projectScreen').append(option);}if(data.screens.some(s=>s.id===prior))$('projectScreen').value=prior;designerControls();}catch(e){message(e.message,true);}}
function designerControls(){const screen=projectData().screens.find(s=>s.id===$('projectScreen').value),prior=$('projectControl').value;$('projectControl').replaceChildren();screen.controls.forEach((c,i)=>{const option=el('option','',`${c.type}: ${c.text.slice(0,45)}`);option.value=String(i);$('projectControl').append(option);});if(prior!==''&&Number(prior)<screen.controls.length)$('projectControl').value=prior;designerFields();}
function designerFields(){const data=projectData(),screen=data.screens.find(s=>s.id===$('projectScreen').value),control=screen.controls[Number($('projectControl').value)];for(const id of ['controlText','controlX','controlY','controlW','controlH','controlAction'])$(id).disabled=!control;if(!control)return;$('controlText').value=control.text;['controlX','controlY','controlW','controlH'].forEach((id,i)=>$(id).value=control.rect[i]);$('controlAction').replaceChildren();for(const s of [...data.screens,{id:'close',title:'Close / return to Hyundai'}]){const option=el('option','',s.title);option.value=s.id;$('controlAction').append(option);}$('controlAction').value=control.action||'close';$('controlAction').disabled=control.type!=='button';}
function updateControl(){try{const data=projectData(),screen=data.screens.find(s=>s.id===$('projectScreen').value),control=screen.controls[Number($('projectControl').value)];if(!control)return;control.text=$('controlText').value;control.rect=['controlX','controlY','controlW','controlH'].map(id=>Number($(id).value));if(control.type==='button')control.action=$('controlAction').value;writeProject(data);}catch(e){message(e.message,true);}}
$('projectScreen').onchange=designerControls;$('projectControl').onchange=designerFields;$('project').onchange=designerScreens;for(const id of ['controlText','controlX','controlY','controlW','controlH','controlAction'])$(id).onchange=updateControl;
for(const[id,type]of [['addButton','button'],['addLabel','label']])$(id).onclick=()=>{const data=projectData(),screen=data.screens.find(s=>s.id===$('projectScreen').value),control={type,text:type==='button'?'New button':'New label',rect:[32,320,300,60]};if(type==='button')control.action='close';screen.controls.push(control);writeProject(data);designerControls();$('projectControl').value=String(screen.controls.length-1);designerFields();};
$('removeControl').onclick=()=>{const data=projectData(),screen=data.screens.find(s=>s.id===$('projectScreen').value);screen.controls.splice(Number($('projectControl').value),1);writeProject(data);designerControls();};
$('addScreen').onclick=()=>{const data=projectData(),id='screen'+(data.screens.length+1);if(data.screens.some(s=>s.id===id)){message('Choose a unique screen ID in Project JSON.',true);return;}data.screens.push({id,title:'New screen',controls:[{type:'label',text:'New screen',rect:[32,30,720,50]},{type:'button',text:'Back',rect:[32,350,350,70],action:data.screens[0].id}]});writeProject(data);designerScreens();$('projectScreen').value=id;designerControls();};
function assets(){
 $('assetGrid').replaceChildren();$('list').replaceChildren();const q=$('search').value.toLowerCase();const resources=Object.values(group.images).filter(r=>r.id.includes(q)||String(r.index).includes(q));
 $('list').append(el('p','hint',`${resources.length} images · ${group.group}`));
 const start=assetPage*60;for(const r of resources.slice(start,start+60)){const node=el('div','asset');const im=el('img');im.src=r.url;im.loading='lazy';im.alt=`Original image ${r.index}`;node.append(im,el('p','',`#${r.index} · ${r.width} × ${r.height}`),el('p','',r.id));node.onclick=()=>{const container=$('firmware');container.replaceChildren();const full=el('img');full.src=r.url;container.append(full);$('screenTitle').textContent=`${group.group} artwork #${r.index}`;$('screenInfo').textContent=`${r.width} × ${r.height} · ${r.id}`;message('Original bitmap decoded from the GCF. Select Hyundai screens to return to a menu.');};$('assetGrid').append(node);}
 const controls=el('div','row');for(const [label,delta]of [['Previous images',-1],['Next images',1]]){const b=el('button','',label);b.disabled=(delta<0?assetPage===0:start+60>=resources.length);b.onclick=()=>{assetPage+=delta;assets();};controls.append(b);}$('list').append(controls,el('p','hint',`Page ${assetPage+1} of ${Math.max(1,Math.ceil(resources.length/60))}`));
}
$('screensTab').onclick=()=>{setTab('screens');renderFirmware();};$('assetsTab').onclick=()=>setTab('assets');$('editorTab').onclick=()=>setTab('editor');
$('group').onchange=()=>{group=catalog.groups.find(g=>g.group===$('group').value);assetPage=0;choose(group.shots[0]);};$('search').oninput=()=>{assetPage=0;list();};
for(const[id,delta]of[['previous',-1],['next',1]])$(id).onclick=()=>{setTab('screens');const options=matching();const i=options.indexOf(shot);choose(options[(i+delta+options.length)%options.length]||shot);};
$('overlay').onchange=async()=>{if($('overlay').checked&&!state.windows.length)await reset();else renderNative();};$('reset').onclick=()=>{$('overlay').checked=true;reset();};$('runtimeMode').onchange=reset;
$('placeholders').onchange=renderFirmware;
$('build').onclick=async()=>{const b=$('build');b.disabled=true;b.textContent='Compiling ARM DLL…';try{const data=JSON.parse($('project').value);state=await api('build',data);$('runtimeMode').value='project';$('overlay').checked=true;renderNative();const homebrew=state.windows.find(w=>w.class==='AzeraMenuAppButton');if(homebrew){state=await api('click',{hwnd:homebrew.hwnd});renderNative();}message('Build passed. This preview executes your compiled ARM app. Output: desktop-emulator/native/MatMessage.dll (not installed).');}catch(e){message(e.message,true);}finally{b.disabled=false;b.textContent='Build & preview';}};
function download(blob,name){const url=URL.createObjectURL(blob),a=el('a');a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),3000);}
$('download').onclick=()=>{try{download(new Blob([JSON.stringify(JSON.parse($('project').value),null,2)],{type:'application/json'}),'azera-homebrew-project.json');}catch(e){message(e.message,true);}};
async function drawBitmap(ctx,r,x,y,w,h){const im=image(r.url);await im.decode();ctx.save();ctx.beginPath();ctx.rect(x,y,w,h);ctx.clip();ctx.drawImage(im,x,y);ctx.restore();}
function text(ctx,value,x,y,w,h,size,color,center=false){ctx.fillStyle=color;ctx.font=`${size}px ${center?'Hyundai':'Tahoma'}, Arial`;ctx.textBaseline='middle';ctx.textAlign=center?'center':'left';const lines=value.split('\n');let yy=y+(center?h/2-(lines.length-1)*size/2:size*.65);for(const line of lines){ctx.fillText(line,center?x+w/2:x+4,yy,w-8);yy+=size*1.25;}}
$('capture').onclick=async()=>{try{const canvas=document.createElement('canvas');canvas.width=800;canvas.height=480;const c=canvas.getContext('2d');c.fillStyle='#070e19';c.fillRect(0,0,800,480);await document.fonts.ready;
 if(shot.background)await drawBitmap(c,group.images[shot.background],0,0,800,480);
 if(shot.layout==='runtime')text(c,'Runtime layout not yet emulated',60,160,680,100,24,'#aabbd0',true);
 for(const r of shot.records.slice(1)){if(!(r.style&0x10000000))continue;const[x,y,w,h]=r.rect,ref=r.refs.find(id=>group.images[id]);if(ref)await drawBitmap(c,group.images[ref],x,y,w,h);if(visibleText(r)){const tr=r.textRect||[0,0,w,h];text(c,r.label,x+tr[0],y+tr[1],tr[2]-tr[0],tr[3]-tr[1],r.fontSize||20,'#dddde4',true);}}
 if($('overlay').checked){const offsets=new Map([[42,[0,0]]]);for(const w of state.windows){const parent=offsets.get(w.parent)||[0,0],r=w.rect,x=parent[0]+r[0],y=parent[1]+r[1];if(w.class==='AzeraMenuAppWindow'){c.fillStyle='#fff';c.fillRect(x,y,r[2],r[3]);const caption=Boolean(w.style&0xc00000);if(caption){c.fillStyle='#0a3c83';c.fillRect(x,y,r[2],25);text(c,w.title,x+4,y,r[2]-8,25,15,'#fff');}offsets.set(w.hwnd,[x,y+(caption?25:0)]);}else if(w.class==='STATIC'){text(c,w.title,x,y,r[2],r[3],18,'#111');}else{c.fillStyle='#d4d0c8';c.fillRect(x,y,r[2],r[3]);c.strokeStyle='#999';c.strokeRect(x,y,r[2],r[3]);text(c,w.title,x,y,r[2],r[3],18,'#111',true);}}}
 canvas.toBlob(blob=>download(blob,'azera-preview.png'));}catch(e){message(e.message,true);}};
(async()=>{try{[catalog,$('project').value]=await Promise.all([fetch('data/catalog.json').then(r=>r.json()),api('project').then(p=>JSON.stringify(p,null,2))]);group=catalog.groups.find(g=>g.group==='NAVI');choose(group.shots[0]);designerScreens();}catch(e){message(e.message,true);}})();
