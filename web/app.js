const $=s=>document.querySelector(s), $$=s=>[...document.querySelectorAll(s)];
const STORAGE_KEY='wfs.designs.v1',DRAFT_KEY='wfs.draft.v1';
const THEME_KEY='wfs.theme.v1',LANG_KEY='wfs.language.v1',AUTOSAVE_KEY='wfs.autosave.v1';
function applyTheme(theme){const valid=['light','dark','system'].includes(theme)?theme:'system';document.documentElement.dataset.theme=valid;const meta=document.querySelector('meta[name="theme-color"]');if(meta)meta.content=valid==='light'?'#f4f6f8':valid==='dark'?'#0b0d12':(matchMedia('(prefers-color-scheme: light)').matches?'#f4f6f8':'#0b0d12');['light','dark','system'].forEach(k=>$('#theme'+k[0].toUpperCase()+k.slice(1))?.classList.toggle('active',k===valid));const status=$('#themeStatus');if(status)status.textContent='Current theme: '+(valid==='system'?'Follow system':valid[0].toUpperCase()+valid.slice(1));}
function setTheme(theme){localStorage.setItem(THEME_KEY,theme);applyTheme(theme);toast('Application appearance updated');}
function renderSettings(){applyTheme(localStorage.getItem(THEME_KEY)||'system');state.language=localStorage.getItem(LANG_KEY)||'en';if($('#languageSelect'))$('#languageSelect').value=state.language;document.documentElement.lang=state.language;if($('#autoSaveToggle'))$('#autoSaveToggle').checked=localStorage.getItem(AUTOSAVE_KEY)!=='false';applyLanguage(state.language);}
function applyLanguage(language){
 const vi=language==='vi';
 const labels=vi?{editor:'Trình chỉnh sửa',templates:'Mẫu mặt đồng hồ',library:'Thiết kế của tôi',device:'Thiết bị',settings:'Cài đặt'}:{editor:'Editor',templates:'Templates',library:'My designs',device:'Device',settings:'Settings'};
 document.querySelectorAll('[data-nav]').forEach(button=>{const key=button.dataset.nav,node=Array.from(button.childNodes).find(n=>n.nodeType===Node.TEXT_NODE);if(node)node.textContent=' '+(labels[key]||node.textContent.trim())});
 const set=(selector,value)=>{const el=$(selector);if(el)el.textContent=value};
 set('#undoBtn',vi?'↶ Hoàn tác':'↶ Undo');set('#redoBtn',vi?'↷ Làm lại':'↷ Redo');set('#importBtn',vi?'Nhập':'Import');set('#exportBtn',vi?'Xuất dự án':'Export project');set('#saveBtn',vi?'Lưu thiết kế':'Save design');set('#langBtn',vi?'EN':'VI');
 const brand=$('.brand small');if(brand)brand.textContent=vi?'THIẾT KẾ ESP32-C3':'ESP32-C3 DESIGNER';
 const headings=vi?{editor:'Tùy chỉnh mặt đồng hồ',templates:'Mẫu mặt đồng hồ',library:'Thiết kế của tôi',settings:'Cài đặt'}:{editor:'Make it yours.',templates:'Templates',library:'My designs',settings:'Settings'};
 Object.entries(headings).forEach(([view,value])=>{const h=document.querySelector('[data-view="'+view+'"] h1');if(h)h.textContent=value});
 const filters=$('#templateFilters');if(filters)filters.querySelectorAll('[data-template-filter]').forEach(button=>{const key=button.dataset.templateFilter;button.textContent=vi?({all:'Tất cả',analog:'Analog',digital:'Digital'}[key]||key):({all:'All',analog:'Analog',digital:'Digital'}[key]||key)});
 const templateIntro=document.querySelector('[data-view="templates"] .page-heading p');if(templateIntro)templateIntro.textContent=vi?'Chọn một mẫu rồi tùy chỉnh từng lớp.':'Choose a starting point, then customize every layer.';
 const settingsIntro=document.querySelector('[data-view="settings"] .page-heading p');if(settingsIntro)settingsIntro.textContent=vi?'Tùy chỉnh ứng dụng Watch Face Studio. Các tùy chọn này không thay đổi thiết kế mặt đồng hồ.':'Customize the Watch Face Studio application. These preferences do not change your watch-face design.';
}
function setLanguage(language){state.language=language==='vi'?'vi':'en';localStorage.setItem(LANG_KEY,state.language);document.documentElement.lang=state.language;if($('#languageSelect'))$('#languageSelect').value=state.language;applyLanguage(state.language);toast(state.language==='vi'?'Đã chuyển sang Tiếng Việt':'Language switched to English');}
function toggleLanguage(){setLanguage(state.language==='vi'?'en':'vi');}

const uid=()=> 'obj_'+Math.random().toString(36).slice(2,9);
const clone=o=>JSON.parse(JSON.stringify(o));
const state={design:null,selected:null,profile:null,view:'editor',language:'en',zoom:1,bleDevice:null,bleChar:null,wfs:null,wfsCapabilities:null,wfsStatus:null,images:[],fonts:[],schema:null,projectSchema:null,drag:null,legacyBuffer:'',history:[],future:[],lastSnapshot:null,historyLock:false};
// WFS v1 firmware contract: upload rasterization is fixed at 240×240 circular.
const WFS_FIRMWARE_DISPLAY=Object.freeze({width:240,height:240,centerX:120,centerY:120,radius:120});
const WFS_FIRMWARE_PROFILE_ID='esp32-c3-gc9a01-240';
const TFT_FONT1_GLYPHS='00000000003e5b4f5b3e3e6b4f6b3e1c3e7c3e1c183c7e3c181c577d571c1c5e7f5e1c00183c1800ffe7c3e7ff0018241800ffe7dbe7ff30483a060e2629792926407f050507407f05253f5a3ce73c5a7f3e1c1c08081c1c3e7f14227f22145f5f005f5f06097f017f006689956a606060606094a2ffa29408047e040810207e201008082a1c08081c2a08081e101010100c1e0c1e0c30383e3830060e3e0e06000000000000005f00000007000700147f147f14242a7f2a12231308646236495620500008070300001c2241000041221c002a1c7f1c2a08083e080800807030000808080808000060600020100804023e5149453e00427f400072494949462141494d331814127f1027454545393c4a49493141211109073649494936464949291e0000140000004034000000081422411414141414004122140802015909063e415d594e7c1211127c7f494949363e414141227f4141413e7f494949417f090909013e414151737f0808087f00417f41002040413f017f081422417f404040407f021c027f7f0408107f3e4141413e7f090909063e4151215e7f09192946264949493203017f01033f4040403f1f2040201f3f4038403f631408146303047804036159494d43007f4141410204081020004141417f04020102044040404040000307080020545478407f284444383844444428384444287f385454541800087e090218a4a49c787f0804047800447d40002040403d007f1028440000417f40007c047804787c080404783844444438fc1824241818242418fc7c08040408485454542404043f44243c4040207c1c2040201c3c4030403c44281028444c9090907c4464544c4400083641000000770000004136080002010204023c2623263c1ea1a161123a4040207a385454555921555579412154547841215554784020545579400c1e5272123955555559395454545939555454580000457c410002457d420001457c40f0292429f0f0282528f07c545545002054547c547c0a097f4932494949323248484832324a4848303a4141217a3a42402078009da0a07d39444444393d4040403d3c24ff2424487e4943662b2ffc2f2bff0929f620c0887e090320545479410000447d413048484a32384040227a007a0a0a727d0d19317d2629292f28262929292630484d4020380808080808080808382f10c8acba2f102834fa00007b000008142a142222142a14085500550055aa55aa55aaff55ff55ff000000ff00101010ff00141414ff001010ff00ff1010f010f0141414fc001414f700ff0000ff00ff1414f404fc141417101f10101f101f1414141f00101010f0000000001f101010101f10101010f010000000ff101010101010101010ff10000000ff140000ff00ff00001f10170000fc04f414141710171414f404f40000ff00f714141414141414f700f7141414171410101f101f141414f4141010f010f000001f101f0000001f14000000fc140000f010f01010ff10ff141414ff141010101f00000000f010fffffffffff0f0f0f0f0ffffff0000000000ffff0f0f0f0f0f38444438447c2a2a3e147e02020606027e027e0263554941633844443c04407e201e2006027e020299a5e7a5991c2a492a1c4c7201724c304a4d4d303048784830bc625a463d3e494949007e0101017e2a2a2a2a2a44445f444440514a444040444a51400000ff0103e080ff000008086b6b083612362436060f090f06000018180000001010003040ff0101001f01011e00191d1712003c3c3c3c0000000000';
const templates=[
 {id:'minimal',name:'Minimal Digital',description:'Clean typography',bg:'#080b10',objects:[{type:'digital-clock',name:'Time',x:26,y:39,w:188,h:52,format:'HH:mm',size:43,color:'#f5f7fa',weight:600},{type:'date',name:'Date',x:40,y:62,w:160,h:20,text:'SATURDAY, NOV 07',size:10,color:'#aab4c2'}]},
 {id:'weather',name:'Weather Focus',description:'Time and conditions',bg:'#111c25',objects:[{type:'digital-clock',name:'Time',x:25,y:25,w:190,h:58,format:'HH:mm',size:46,color:'#f2f5f8'},{type:'weather',name:'Temperature',x:48,y:53,w:145,h:40,text:'27 C',size:30,color:'#b7f36b'},{type:'text',name:'Condition',x:45,y:70,w:150,h:18,text:'Partly cloudy',size:11,color:'#d0d8e2'}]},
 {id:'analog',name:'Analog Classic',description:'Traditional clock layout',bg:'#101722',objects:[{type:'analog-clock',name:'Analog dial',x:24,y:24,w:192,h:192,color:'#f4f0e6',size:1}]},
 {id:'mono',name:'Monochrome',description:'Bold digital layout',bg:'#e6e8e2',objects:[{type:'digital-clock',name:'Time',x:18,y:35,w:204,h:62,format:'HH:mm',size:49,color:'#101511',weight:600},{type:'text',name:'LABEL',x:38,y:66,w:165,h:18,text:'LOCAL TIME - HCMC',size:9,color:'#394238'}]},
 {id:'sunrise',name:'Daylight',description:'Time and daylight sample',bg:'#17202c',objects:[{type:'digital-clock',name:'Time',x:25,y:31,w:190,h:55,format:'HH:mm',size:45,color:'#fff1d7'},{type:'text',name:'Daylight',x:26,y:65,w:188,h:22,text:'RISE 05:48 / SET 17:42',size:10,color:'#ffd58b'}]},
 {id:'simple',name:'Simple Date',description:'Time with date',bg:'#0c1018',objects:[{type:'digital-clock',name:'Time',x:28,y:39,w:184,h:54,format:'HH:mm',size:45,color:'#fff'},{type:'date',name:'Date',x:40,y:62,w:160,h:20,text:'FRI - 07 NOV',size:11,color:'#9ba8b9'}]}
];
function getSavedProfiles(){try{const stored=JSON.parse(localStorage.getItem(WFSDeviceProfile.STORAGE_KEY)||'[]');return [WFSDeviceProfile.clone(WFSDeviceProfile.DEFAULT_PROFILE),...(Array.isArray(stored)?stored.filter(p=>p&&p.id&&p.id!==WFSDeviceProfile.DEFAULT_PROFILE.id).map(WFSDeviceProfile.normalize):[])]}catch{return [WFSDeviceProfile.clone(WFSDeviceProfile.DEFAULT_PROFILE)]}}
function currentDesignProfile(){const saved=getSavedProfiles().find(p=>p.id===state.design.deviceProfileId);if(saved)return WFSDeviceProfile.clone(saved);const c=state.design.canvas;return WFSDeviceProfile.normalize({profileVersion:1,id:state.design.deviceProfileId||'custom-unsaved',name:'Custom display',display:{width:c.width,height:c.height,shape:c.shape,colorFormat:'RGB565',rotation:0,centerX:c.width/2,centerY:c.height/2,safeArea:c.safeArea||{top:0,right:0,bottom:0,left:0}}})}
function updateProfileButton(){const button=$('#deviceSettings');if(!button||!state.design)return;const p=currentDesignProfile();button.textContent=p.name+' · '+p.display.width+'×'+p.display.height;button.title='Edit the design display profile'}
function populateProfilePresetSelect(selectedId){const select=$('#profilePresetSelect');if(!select)return;select.innerHTML='';const placeholder=document.createElement('option');placeholder.value='';placeholder.textContent='Current / unsaved profile';select.append(placeholder);getSavedProfiles().forEach(profile=>{const option=document.createElement('option');option.value=profile.id;option.textContent=profile.name+' · '+profile.display.width+'×'+profile.display.height;select.append(option)});select.value=[...select.options].some(option=>option.value===selectedId)?selectedId:'';}
function fillProfileForm(profile){const p=WFSDeviceProfile.normalize(profile);const d=p.display;$('#profileName').value=p.name;$('#profileWidth').value=d.width;$('#profileHeight').value=d.height;$('#profileShape').value=d.shape;$('#profileRotation').value=String(d.rotation);$('#profileColorFormat').value=d.colorFormat;$('#profileSafeTop').value=d.safeArea.top;$('#profileSafeRight').value=d.safeArea.right;$('#profileSafeBottom').value=d.safeArea.bottom;$('#profileSafeLeft').value=d.safeArea.left;$('#profileScaleStrategy').value='scale';if($('#profilePresetSelect'))$('#profilePresetSelect').value=p.id;}
function openDeviceProfileDialog(){if(!state.design)return;state.profile=currentDesignProfile();populateProfilePresetSelect(state.profile.id);fillProfileForm(state.profile);const dialog=$('#deviceProfileDialog');if(dialog&&!dialog.open)dialog.showModal();updateProfileCompatibilityHint();}
function profileFromForm(){const current=state.profile||currentDesignProfile(),width=Number($('#profileWidth').value),height=Number($('#profileHeight').value),shape=$('#profileShape').value;const safeArea={top:Number($('#profileSafeTop').value),right:Number($('#profileSafeRight').value),bottom:Number($('#profileSafeBottom').value),left:Number($('#profileSafeLeft').value)};const exactDefault=current.id===WFSDeviceProfile.DEFAULT_PROFILE.id&&width===240&&height===240&&shape==='circle'&&Number($('#profileRotation').value)===0&&$('#profileColorFormat').value==='RGB565'&&Object.values(safeArea).every(value=>value===0);let id=exactDefault?WFSDeviceProfile.DEFAULT_PROFILE.id:(current.id.startsWith('custom-')?current.id:'custom-'+String($('#profileName').value||'display').toLowerCase().replace(/[^a-z0-9]+/g,'-').replace(/^-|-$/g,'').slice(0,40)+'-'+Date.now().toString(36));return WFSDeviceProfile.normalize({profileVersion:1,id,name:$('#profileName').value,manufacturer:current.manufacturer||'',deviceModel:current.deviceModel||'',display:{...current.display,width,height,shape,rotation:Number($('#profileRotation').value),colorFormat:$('#profileColorFormat').value,centerX:width/2,centerY:height/2,safeArea}});}
function updateProfileCompatibilityHint(){const status=$('#profileCompatibilityStatus');if(!status)return;const p=profileFromForm();const errors=WFSDeviceProfile.validate(p);if(!$('#profileName').value.trim())errors.unshift('Profile name is required.');status.textContent=errors.length?errors.join(' '):(WFSDeviceProfile.compatibleWithCurrentFirmware(p)?'This matches the current ESP32-C3 / GC9A01 firmware profile.':'This profile is for design and preview. The current ESP32-C3 firmware accepts only its fixed 240 × 240 circular RGB565 profile.');}
function applyDeviceProfile(){const profile=profileFromForm(),errors=WFSDeviceProfile.validate(profile);if(!$('#profileName').value.trim())errors.unshift('Profile name is required.');if(errors.length){$('#profileCompatibilityStatus').textContent=errors.join(' ');return;}const previous=state.design.canvas,scale=$('#profileScaleStrategy').value;state.design.objects=WFSDeviceProfile.migrateObjects(state.design.objects,{width:previous.width,height:previous.height},{width:profile.display.width,height:profile.display.height},scale);state.design.deviceProfileId=profile.id;state.design.canvas={...previous,width:profile.display.width,height:profile.display.height,shape:profile.display.shape,safeArea:WFSDeviceProfile.clone(profile.display.safeArea)};if(profile.id!==WFSDeviceProfile.DEFAULT_PROFILE.id){const profiles=getSavedProfiles().filter(p=>p.id!==profile.id&&p.id!==WFSDeviceProfile.DEFAULT_PROFILE.id);profiles.push(profile);localStorage.setItem(WFSDeviceProfile.STORAGE_KEY,JSON.stringify(profiles));}else{const profiles=getSavedProfiles().filter(p=>p.id!==WFSDeviceProfile.DEFAULT_PROFILE.id);localStorage.setItem(WFSDeviceProfile.STORAGE_KEY,JSON.stringify(profiles));}state.profile=profile;populateProfilePresetSelect(profile.id);saveDraft();render();$('#deviceProfileDialog').close();toast('Display profile applied to this design');}
function resetDeviceProfileFields(){fillProfileForm(state.profile||WFSDeviceProfile.DEFAULT_PROFILE);updateProfileCompatibilityHint();}function exportDeviceProfile(){const profile=profileFromForm(),errors=WFSDeviceProfile.validate(profile);if(!$('#profileName').value.trim())errors.unshift('Profile name is required.');if(errors.length){$('#profileCompatibilityStatus').textContent=errors.join(' ');return;}download((profile.id||'device-profile')+'.device-profile.json',JSON.stringify(profile,null,2),'application/json');}
function importDeviceProfile(file){if(!file)return;const input=$('#profileImportInput');const reset=()=>{if(input)input.value=''};if(file.size>65536){toast('Profile file exceeds the 64 KB limit');reset();return;}const reader=new FileReader();reader.onerror=()=>{toast('Could not read the profile file');reset()};reader.onload=()=>{try{const parsed=JSON.parse(reader.result);const errors=WFSDeviceProfile.validate(parsed);if(errors.length)throw Error(errors.join(' '));let profile=WFSDeviceProfile.normalize(parsed);if(profile.id===WFSDeviceProfile.DEFAULT_PROFILE.id&&!WFSDeviceProfile.compatibleWithCurrentFirmware(profile))profile.id='custom-import-'+Date.now().toString(36);state.profile=profile;populateProfilePresetSelect(profile.id);fillProfileForm(profile);updateProfileCompatibilityHint();toast('Profile imported into the editor; apply it to use it');}catch(error){toast('Profile import blocked: '+error.message)}finally{reset()}};reader.readAsText(file);}
function blankDesign(){return {schemaVersion:1,designId:uid(),name:'Untitled design',description:'',deviceProfileId:'esp32-c3-gc9a01-240',createdAt:new Date().toISOString(),updatedAt:new Date().toISOString(),canvas:{width:240,height:240,shape:'circle',backgroundColor:'#080b10',clipToShape:true},objects:[]}}
function fromTemplate(t){const d=blankDesign();d.name=t.name;d.canvas.backgroundColor=t.bg;d.objects=t.objects.map((o,i)=>({id:uid(),type:o.type,name:o.name,visible:true,locked:false,transform:{x:o.x,y:o.y,width:o.w,height:o.h,anchor:'top-left',rotation:0,opacity:1,zIndex:i},...(o.type==='digital-clock'?{clockMode:'digital',timeFormat:'24h',dataBinding:{source:'time',format:o.format},textStyle:{fontSize:o.size,fontWeight:o.weight||600,fill:o.color,fontFamily:'system-ui'}}:{}),...(o.type==='date'?{dataBinding:{source:'date',format:'ddd, DD MMM'},textStyle:{fontSize:o.size,fontWeight:400,fill:o.color,fontFamily:'system-ui'}}:{}),...(o.type==='analog-clock'?{clockMode:'analog',handConfig:{hour:{},minute:{},second:{}} ,textStyle:{fontSize:12,fontWeight:400,fill:o.color,fontFamily:'system-ui'}}:{}),...(o.type==='weather'?{weatherFields:['temperature','condition'],dataBinding:{source:'temperature'},textStyle:{fontSize:o.size,fontWeight:400,fill:o.color,fontFamily:'system-ui'}}:{}),...(o.type==='text'||o.type==='sunrise-sunset'?{text:o.text,textStyle:{fontSize:o.size,fontWeight:400,fill:o.color,fontFamily:'system-ui'}}:{})}));return d}
function toast(msg){const el=$('#toast');el.textContent=msg;el.classList.add('show');setTimeout(()=>el.classList.remove('show'),2300)}
function historySnapshot(){const d=clone(state.design);delete d.updatedAt;return JSON.stringify(d)}
function saveDraft(){if(!state.design)return;const before=state.lastSnapshot,after=historySnapshot();if(before&&before!==after&&!state.historyLock){state.history.push(before);if(state.history.length>50)state.history.shift();state.future=[]}state.design.updatedAt=new Date().toISOString();state.lastSnapshot=historySnapshot();if(localStorage.getItem(AUTOSAVE_KEY)!=='false')localStorage.setItem(DRAFT_KEY,JSON.stringify(state.design));}
function restoreHistory(snapshot){state.historyLock=true;state.design=JSON.parse(snapshot);state.selected=state.design.objects.find(o=>o.id===state.selected)?.id||state.design.objects[0]?.id||null;state.lastSnapshot=historySnapshot();state.design.updatedAt=new Date().toISOString();if(localStorage.getItem(AUTOSAVE_KEY)!=='false')localStorage.setItem(DRAFT_KEY,JSON.stringify(state.design));state.historyLock=false;render()}
function undoDesign(){if(!state.history.length)return;state.future.push(historySnapshot());restoreHistory(state.history.pop())}
function redoDesign(){if(!state.future.length)return;state.history.push(historySnapshot());restoreHistory(state.future.pop())}
function getDesigns(){try{const value=JSON.parse(localStorage.getItem(STORAGE_KEY)||'[]');return Array.isArray(value)?value.filter(d=>d&&typeof d==='object'&&!Array.isArray(d)&&typeof d.designId==='string'&&typeof d.name==='string'&&d.canvas&&typeof d.canvas==='object'&&Array.isArray(d.objects)):[]}catch{return []}}
function persistDesign(){if(!state.design)return;saveDraft();const list=getDesigns().filter(d=>d.designId!==state.design.designId);list.unshift(clone(state.design));localStorage.setItem(STORAGE_KEY,JSON.stringify(list));toast('Design saved on this device');}
function loadDesign(d){state.design=normalizeDesignOpacity(d);state.selected=d.objects[0]?.id||null;state.history=[];state.future=[];state.lastSnapshot=historySnapshot();state.view='editor';showView('editor');saveDraft()}
function addObject(type){const labels={text:'Text',image:'Image',shape:'Shape','digital-clock':'Digital time',date:'Date',weather:'Weather',moon:'Moon phase','sunrise-sunset':'Sunrise / sunset',gauge:'Gauge','progress-ring':'Progress ring','analog-clock':'Analog clock'};const o={id:uid(),type,name:labels[type]||'Object',visible:true,locked:false,transform:{x:55,y:85,width:130,height:40,anchor:'top-left',zIndex:state.design.objects.length},style:{}};if(type==='digital-clock'){o.clockMode='digital';o.timeFormat='24h';o.dataBinding={source:'time',format:'HH:mm'};o.textStyle={fontSize:34,fontWeight:600,fill:'#ffffff'}}else if(type==='date'){o.dataBinding={source:'date',format:'ddd, DD MMM'};o.textStyle={fontSize:12,fill:'#c5cfdd'}}else if(type==='weather'){o.dataBinding={source:'temperature'};o.weatherFields=['temperature','condition'];o.textStyle={fontSize:25,fill:'#b7f36b'}}else if(type==='image'){o.assetId='';o.name='Image';}else if(type==='text'){o.text='YOUR TEXT';o.textStyle={fontSize:16,fill:'#ffffff'}}else if(type==='analog-clock'){o.clockMode='analog';o.handConfig={hour:{},minute:{},second:{}}}else if(type==='shape'){o.shape='circle';o.style={fill:'#b7f36b'}}else if(type==='moon'){o.dataBinding={source:'moonrise'};o.text='☾';o.textStyle={fontSize:30,fill:'#fff'}}else if(type==='sunrise-sunset'){o.dataBinding={source:'sunrise'};o.text='☀  05:48 · 17:42';o.textStyle={fontSize:12,fill:'#ffd58b'}}else{o.text='';o.textStyle={fontSize:16,fill:'#fff'}}state.design.objects.push(o);state.selected=o.id;saveDraft();render()}
function roundFirmwarePixel(value){const number=Number(value);if(!Number.isFinite(number))return 0;return number<0?-Math.floor(-number+0.5):Math.floor(number+0.5)}
// The persisted Watch Face schema (schemaVersion 1) stores opacity as a normalized 0..1 number.
// The inspector alone presents percentages. This keeps legacy 0 and 1 unambiguous:
// legacy 1 remains fully opaque; entering 1% stores 0.01.
function normalizeOpacity(value){if(value===undefined||value===null)return 1;const number=Number(value);return Number.isFinite(number)?Math.max(0,Math.min(1,number)):1}
function objectOpacity(object){return normalizeOpacity(object?.transform?.opacity)}
function isObjectRenderable(object){return object?.visible!==false&&objectOpacity(object)>0}
function setObjectOpacityPercent(object,value){const percent=Number(value);object.transform.opacity=Number.isFinite(percent)?Math.max(0,Math.min(100,percent))/100:0}
function normalizeHandOpacity(value){if(value===undefined||value===null)return 1;const number=Number(value);return Number.isFinite(number)?Math.max(0,Math.min(1,number)):1}
function setHandOpacityPercent(hand,value){const percent=Number(value),opacity=Number.isFinite(percent)?Math.max(0,Math.min(100,percent))/100:1;hand.opacity=opacity;hand.visible=opacity>0}
function normalizeDesignOpacity(design){const normalized=clone(design);const visit=object=>{if(object?.transform&&Object.prototype.hasOwnProperty.call(object.transform,'opacity'))object.transform.opacity=normalizeOpacity(object.transform.opacity);if(object?.handConfig&&typeof object.handConfig==='object'){for(const key of ['hour','minute','second']){const hand=object.handConfig[key];if(!hand)continue;const hasOpacity=Object.prototype.hasOwnProperty.call(hand,'opacity');hand.opacity=hasOpacity?normalizeHandOpacity(hand.opacity):(hand.visible===false?0:1);hand.visible=hand.opacity>0}}if(Array.isArray(object?.children))object.children.forEach(visit)};(normalized.objects||[]).forEach(visit);return normalized}
function serializeDesign(design){return normalizeDesignOpacity(design)}
function selectedObject(){return state.design?.objects.find(o=>o.id===state.selected)}
function objectText(o,now=new Date()){const pad=n=>String(n).padStart(2,'0');if(o.type==='digital-clock'){let hour=now.getHours();if(o.timeFormat==='12h')hour=hour%12||12;const fmt=o.dataBinding?.format||'HH:mm';let value=fmt.replace(/HH/g,pad(hour)).replace(/mm/g,pad(now.getMinutes())).replace(/ss/g,pad(now.getSeconds()));if(o.showSeconds&&!fmt.includes('ss'))value+=':'+pad(now.getSeconds());if(o.timeFormat==='12h')value+=now.getHours()>=12?' PM':' AM';return value}if(o.type==='date'){const weekdays=['SUN','MON','TUE','WED','THU','FRI','SAT'],months=['JAN','FEB','MAR','APR','MAY','JUN','JUL','AUG','SEP','OCT','NOV','DEC'],fmt=o.dataBinding?.format||'ddd, DD MMM';return fmt.replace(/YYYY|ddd|MMM|MM|DD/g,token=>token==='YYYY'?String(now.getFullYear()):token==='ddd'?weekdays[now.getDay()]:token==='MMM'?months[now.getMonth()]:token==='MM'?pad(now.getMonth()+1):pad(now.getDate()))}if(o.type==='weather')return '27 C';if(o.type==='analog-clock')return '◷';if(o.type==='image')return '';if(o.type==='text')return o.text??'';return o.text||o.name}
// TFT_eSPI GLCD Font 1 (Adafruit_GFX 5x7), all 256 byte glyphs.
// Column bytes and 6x8 cells mirror the firmware's TFT_eSprite rasterizer.
function setDigitalClockPreview(element,text,style,boxSize){
 const width=Math.max(1,roundFirmwarePixel(boxSize?.width??240));
 const label=document.createElement('div');label.style.cssText='width:100%;height:100%;display:flex;align-items:center;justify-content:'+((style.textAlign==='left')?'flex-start':(style.textAlign==='right'?'flex-end':'center'))+';white-space:nowrap;overflow:visible;line-height:1;font-variant-numeric:'+(style.clockForm==='proportional'?'normal':'tabular-nums')+';';
 label.style.fontFamily=style.fontFamily||'system-ui';label.style.fontSize=((Number(style.fontSize)||16)/Math.max(1,Number(state.design?.canvas?.width)||240)*100)+'cqw';label.style.fontWeight=style.fontWeight||400;label.style.letterSpacing=(style.letterSpacing||0)+'px';label.style.color=style.fill||'#fff';
 if(style.clockForm==='pixel')label.style.fontFamily="'Pixelify Sans', monospace";
 if(style.clockForm==='rounded')label.style.fontFamily="'Manrope', 'Nunito Sans', system-ui";
 if(style.clockForm==='thin'){label.style.fontWeight=200;label.style.letterSpacing='0.02em'}
 if(style.clockForm==='condensed')label.style.fontFamily="'Rajdhani', 'Oswald', sans-serif";
 if(style.clockForm==='segment'){label.style.fontFamily="'Orbitron', monospace";label.style.letterSpacing='0.04em'}
 const glyph=document.createElement('span');glyph.textContent=String(text??'');glyph.style.display='inline-block';glyph.style.whiteSpace='pre';glyph.style.transform='scale('+Math.max(.1,Number(style.scaleX)||1)+','+Math.max(.1,Number(style.scaleY)||1)+')';glyph.style.transformOrigin='center center';label.append(glyph);element.append(label);
}
function setPreviewText(element,text,style,boxSize){
 if(style.fontFamily==='WFS Mono 5x7 v1'&&globalThis.WFSR1Preview?.drawText(element,text,style,boxSize))return;
 const label=document.createElement('div');
 Object.assign(label.style,{width:'100%',height:'100%',display:'flex',alignItems:'center',justifyContent:style.textAlign==='left'?'flex-start':style.textAlign==='right'?'flex-end':'center',whiteSpace:'pre-wrap',overflow:'visible',lineHeight:'1',fontFamily:style.fontFamily||'system-ui',fontSize:((Number(style.fontSize)||16)/Math.max(1,Number(state.design?.canvas?.width)||240)*100)+'cqw',fontWeight:String(Number(style.fontWeight)||400),letterSpacing:(Number(style.letterSpacing)||0)+'px',color:style.fill||'#ffffff',textAlign:style.textAlign||'center'});
 const glyph=document.createElement('span');glyph.textContent=String(text??'');glyph.style.display='inline-block';glyph.style.whiteSpace='pre';glyph.style.transform='scale('+Math.max(.1,Number(style.scaleX)||1)+','+Math.max(.1,Number(style.scaleY)||1)+')';glyph.style.transformOrigin='center center';label.append(glyph);
 loadPreviewFont(style.fontFamily||'system-ui');element.append(label);
}
function renderWeatherPreview(element,object,style,transform){
 const fields=Array.isArray(object.weatherFields)?object.weatherFields:['temperature'];
 const showTemperature=fields.length===0||fields.includes('temperature'),showCondition=fields.includes('condition');
 const width=roundFirmwarePixel(transform?.width??240),height=roundFirmwarePixel(transform?.height??240);
 if(showTemperature&&showCondition){
  const topHeight=roundFirmwarePixel((transform?.height??240)*0.58);
  const bottomY=roundFirmwarePixel((transform?.y??0)+(transform?.height??240)*0.48)-roundFirmwarePixel(transform?.y??0);
  const bottomHeight=roundFirmwarePixel((transform?.height??240)*0.52);
  element.style.position='relative';element.style.display='block';
  const top=document.createElement('div');Object.assign(top.style,{position:'absolute',left:'0',top:'0',width:'100%',height:(topHeight/height*100)+'%',overflow:'hidden'});
  const bottom=document.createElement('div');Object.assign(bottom.style,{position:'absolute',left:'0',top:(bottomY/height*100)+'%',width:'100%',height:(bottomHeight/height*100)+'%',overflow:'hidden'});
  const conditionStyle={...style,fontSize:(Number(style.fontSize)||16)>12?(Number(style.fontSize)||16)/2:8};
  setPreviewText(top,'27 C',style,{width,height:topHeight});setPreviewText(bottom,'Cloudy',conditionStyle,{width,height:bottomHeight});element.append(top);element.append(bottom);return;
 }
 setPreviewText(element,showCondition?'Cloudy':'27 C',style,{width,height});
}
function renderAnalogClockPreview(element,object,now=new Date()){
 const width=Math.max(1,roundFirmwarePixel(object?.transform?.width??100)),height=Math.max(1,roundFirmwarePixel(object?.transform?.height??100));
 const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');
 svg.setAttribute('viewBox','0 0 '+width+' '+height);svg.setAttribute('width','100%');svg.setAttribute('height','100%');svg.setAttribute('preserveAspectRatio','xMidYMid meet');
 const cx=width/2,cy=height/2,radius=Math.min(width,height)/2-2;
 const cfg=object.handConfig||{};
 if(radius<8){element.append(svg);return}
 const add=(tag,attrs)=>{const node=document.createElementNS('http://www.w3.org/2000/svg',tag);for(const [key,value] of Object.entries(attrs))node.setAttribute(key,String(value));svg.append(node);return node};
 const point=(degrees,r)=>{const angle=degrees*Math.PI/180;return{x:cx+Math.cos(angle)*r,y:cy+Math.sin(angle)*r}};
 if(cfg.showOuterRing!==false)add('circle',{cx,cy,r:radius,fill:'none',stroke:'currentColor','stroke-width':1});
 for(let tick=0;tick<12;tick++){const angle=tick*30-90,outer=point(angle,radius-2),inner=point(angle,radius-(tick%3===0?9:5));add('line',{x1:inner.x,y1:inner.y,x2:outer.x,y2:outer.y,stroke:'currentColor','stroke-width':1})}
 const seconds=now.getSeconds()+now.getMilliseconds()/1000,minutes=now.getMinutes()+seconds/60,hours=(now.getHours()%12)+minutes/60;
 const defaults={hour:{length:48,width:5,color:'#f4f0e6',tail:4,visible:true},minute:{length:72,width:3,color:'#f4f0e6',tail:5,visible:true},second:{length:86,width:1.5,color:'#ff0000',tail:18,visible:true}};
 const hands=[{key:'hour',angle:hours*30-90},{key:'minute',angle:minutes*6-90},{key:'second',angle:seconds*6-90}];
 for(const hand of hands){const h={...defaults[hand.key],...(cfg[hand.key]||{})},handOpacity=normalizeHandOpacity(h.opacity);if(h.visible===false||handOpacity<=0)continue;const end=point(hand.angle,radius*Math.max(0,Math.min(100,Number(h.length)||0))/100),back=point(hand.angle+180,radius*Math.max(0,Number(h.tail)||0)/100);add('line',{'data-live-hand':hand.key,x1:back.x,y1:back.y,x2:end.x,y2:end.y,stroke:h.color||defaults[hand.key].color,'stroke-width':Math.max(.25,Number(h.width)||1),'stroke-linecap':'round',opacity:handOpacity})}
 add('circle',{cx,cy,r:Math.max(1,Number(cfg.centerRadius)||3),fill:cfg.centerColor||'currentColor'});
 element.append(svg);
}
function renderShapePreview(element,object,style){
 const width=Math.max(1,roundFirmwarePixel(object.transform.width)),height=Math.max(1,roundFirmwarePixel(object.transform.height));
 const shape=object.shape||'rect',fill=style.fill||'#ffffff',hasStroke=Number(style.strokeWidth??0)>0;
 const stroke=hasStroke?(style.stroke||'#000000'):'none';
 const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');
 svg.setAttribute('viewBox','0 0 '+width+' '+height);
 svg.setAttribute('width','100%');svg.setAttribute('height','100%');
 svg.setAttribute('preserveAspectRatio','none');
 svg.style.display='block';
 let primitive;
 if(shape==='circle'){
  primitive=document.createElementNS('http://www.w3.org/2000/svg','circle');
  primitive.setAttribute('cx',String(width/2));primitive.setAttribute('cy',String(height/2));
  primitive.setAttribute('r',String(Math.min(width,height)/2));
 }else if(shape==='line'){
  primitive=document.createElementNS('http://www.w3.org/2000/svg','line');
  primitive.setAttribute('x1','0');primitive.setAttribute('y1',String(height/2));
  primitive.setAttribute('x2',String(width));primitive.setAttribute('y2',String(height/2));
  primitive.setAttribute('stroke',fill);
  primitive.setAttribute('stroke-width',String(Math.max(1,height)));
  primitive.setAttribute('stroke-linecap','round');
  svg.append(primitive);element.style.background='transparent';element.style.border='none';element.style.borderRadius='0';element.append(svg);return;
 }else{
  primitive=document.createElementNS('http://www.w3.org/2000/svg','rect');
  primitive.setAttribute('x','0');primitive.setAttribute('y','0');
  primitive.setAttribute('width',String(width));primitive.setAttribute('height',String(height));
  if(shape==='rounded-rect')primitive.setAttribute('rx',String(Math.max(0,Number(style.cornerRadius)||0)));
 }
 primitive.setAttribute('fill',fill);primitive.setAttribute('stroke',stroke);
 if(hasStroke)primitive.setAttribute('stroke-width',String(Math.max(1,Number(style.strokeWidth)||1)));
 svg.append(primitive);element.style.background='transparent';element.style.border='none';element.style.borderRadius='0';element.append(svg);
}
function renderSelectionOverlay(canvas){
 const stage=canvas.closest('.canvas-stage');if(!stage)return;
 const selected=state.design.objects.find(o=>o.id===state.selected&&isObjectRenderable(o));
 const previous=stage.querySelector('.selected-object-overlay');if(previous)previous.remove();
 if(!selected)return;
 const canvasRect=canvas.getBoundingClientRect(),stageRect=stage.getBoundingClientRect();
 const borderLeft=parseFloat(getComputedStyle(canvas).borderLeftWidth)||0,borderTop=parseFloat(getComputedStyle(canvas).borderTopWidth)||0;
 const scaleX=canvas.clientWidth/Math.max(1,state.design.canvas.width),scaleY=canvas.clientHeight/Math.max(1,state.design.canvas.height),t=selected.transform;
 const overlay=document.createElement('div');overlay.className='selected-object-overlay';
 Object.assign(overlay.style,{left:(canvasRect.left-stageRect.left+borderLeft+t.x*scaleX)+'px',top:(canvasRect.top-stageRect.top+borderTop+t.y*scaleY)+'px',width:(t.width*scaleX)+'px',height:(t.height*scaleY)+'px',transform:'rotate('+(t.rotation||0)+'deg)'});
 if(!selected.locked)['nw','ne','sw','se'].forEach(corner=>{const handle=document.createElement('span');handle.className='resize-handle '+corner;handle.setAttribute('aria-label','Resize '+selected.name);handle.addEventListener('pointerdown',ev=>startResize(ev,selected.id,corner));overlay.append(handle)});
 stage.append(overlay);
}
// -------------------- SHARED PARAMETRIC WAVE PREVIEW --------------------
// The editor reads the same waveConfig object that the WFS1 exporter sends to ESP32.
function renderWavePreview(element,object,now=new Date()){
 const config=object.waveConfig||{},lineCount=Math.max(2,Math.min(12,Number(config.lineCount)||8));
 const segments=Math.max(4,Math.min(24,Number(config.segments)||18));
 const speedValue=Number(config.speed),speed=Number.isFinite(speedValue)?Math.max(0,Math.min(4,speedValue)):0.8;
 const amplitudeValue=Number(config.amplitude),amplitude=Number.isFinite(amplitudeValue)?Math.max(0,Math.min(2,amplitudeValue)):0.75;
 const imageAbove=state.design?.objects?.some(item=>item.visible!==false&&item.type==='image'&&(item.transform?.zIndex||0)>(object.transform?.zIndex||0));
 const localSeconds=now.getHours()*3600+now.getMinutes()*60+now.getSeconds()+now.getMilliseconds()/1000;
 const phase=(Number(config.phase)||0)+((config.animate!==false&&!imageAbove)?localSeconds*speed:0);
 const canvas=element.querySelector('canvas')||document.createElement('canvas');
 canvas.width=240;canvas.height=120;canvas.style.cssText='display:block;width:100%;height:100%;pointer-events:none';
 if(!canvas.parentNode)element.append(canvas);
 const ctx=canvas.getContext('2d');if(!ctx)return;
 const color=/^#[0-9a-f]{6}$/i.test(config.color||'')?config.color:'#164e63';
 const highlight=/^#[0-9a-f]{6}$/i.test(config.highlightColor||'')?config.highlightColor:'#3b82f6';
 ctx.clearRect(0,0,240,120);
 for(let line=0;line<lineCount;line++){
  const row=line,baseY=(row+.5)*120/lineCount;
  const bob=(Math.sin(phase*1.45+row*.42)*7.5+Math.cos(phase*.85-row*.25)*4)*amplitude;
  ctx.beginPath();
  for(let segment=0;segment<=segments;segment++){
   const nx=segment/segments;
   const w1=Math.sin(nx*Math.PI*3.1+phase*1.35+row*.32)*14;
   const w2=Math.sin(nx*Math.PI*5.6-phase*1.05+row*.58)*6.5;
   const w3=Math.cos(nx*Math.PI*1.8+phase*.75-row*.19)*9;
   const curve=Math.sin(nx*Math.PI)*-8;
   const px=nx*240,py=baseY+bob+(w1+w2+w3+curve)*amplitude;
   if(segment===0)ctx.moveTo(px,py);else ctx.lineTo(px,py);
  }
  ctx.strokeStyle=line%3===0?highlight:color;ctx.lineWidth=line%3===0?1.8:1.2;ctx.stroke();
 }
}

function renderCanvas(){const c=$('#watchCanvas');if(!c)return;const canvas=state.design.canvas,width=Math.max(1,Number(canvas.width)||240),height=Math.max(1,Number(canvas.height)||240),shape=canvas.shape||'circle',stage=c.parentElement,stageWidth=Math.max(1,stage?.clientWidth||390),maxHeight=Math.max(160,(window.innerHeight||800)*0.56),scale=Math.min(stageWidth/width,390/width,maxHeight/height);c.style.width=Math.max(1,Math.floor(width*scale))+'px';c.style.height=Math.max(1,Math.floor(height*scale))+'px';c.style.aspectRatio=width+' / '+height;c.style.borderRadius=shape==='circle'?'50%':shape==='rounded-square'?'18%':shape==='rounded-rectangle'?'12px':'0';c.style.background=canvas.backgroundColor;c.innerHTML='';
 const renderableObjects=state.design.objects.filter(isObjectRenderable).sort((a,b)=>(a.transform.zIndex||0)-(b.transform.zIndex||0));
 const useR1Framebuffer=globalThis.WFSR1Preview?.drawDesign(c,state.design)===true;
 renderableObjects.forEach(o=>{
  const el=document.createElement('div');el.className='watch-object'+(o.locked?' locked':'');el.dataset.id=o.id;
  const t=o.transform,s=o.textStyle||{},st=o.style||{};
  Object.assign(el.style,{left:(roundFirmwarePixel(t.x)/width*100)+'%',top:(roundFirmwarePixel(t.y)/height*100)+'%',width:(roundFirmwarePixel(t.width)/width*100)+'%',height:(roundFirmwarePixel(t.height)/height*100)+'%',zIndex:t.zIndex??0});
  if(useR1Framebuffer){
   // Pixel-accurate R1 framebuffer is the visual layer. These transparent
   // hit targets preserve selection, dragging and resizing without repainting.
   Object.assign(el.style,{opacity:'0',background:'transparent',border:'none',transform:'none',color:'transparent',pointerEvents:'auto'});
  }else{
   Object.assign(el.style,{opacity:objectOpacity(o),transform:'rotate('+(t.rotation||0)+'deg)',color:s.fill||st.fill||'#fff',fontSize:((s.fontSize||16)/width*100)+'cqw',fontWeight:s.fontWeight||400,fontFamily:s.fontFamily||'inherit',letterSpacing:(s.letterSpacing||0)+'px',background:s.backgroundColor||st.backgroundColor||'transparent',borderRadius:(st.cornerRadius||0)+'px',border:st.stroke?((st.strokeWidth||1)+'px solid '+st.stroke):'none',textAlign:s.textAlign||'center'});
   if(o.type==='wave'){renderWavePreview(el,o)}else if(o.type==='shape'){renderShapePreview(el,o,st)}else if(o.type==='image'){const img=state.images.find(a=>a.id===o.assetId);if(img){const im=document.createElement('img');im.src=img.data;el.append(im)}else el.textContent='＋ Image'}else if(o.type==='weather'){renderWeatherPreview(el,o,s,t)}else if(o.type==='analog-clock'){renderAnalogClockPreview(el,o)}else if(o.type==='digital-clock')setDigitalClockPreview(el,objectText(o),s,t);else setPreviewText(el,objectText(o),s,t);
  }
  el.addEventListener('pointerdown',e=>startDrag(e,o.id));el.addEventListener('click',e=>{e.stopPropagation();state.selected=o.id;render()});c.append(el);
 });const safe=canvas.safeArea||{top:0,right:0,bottom:0,left:0};if(safe.top||safe.right||safe.bottom||safe.left){const guide=document.createElement('div');guide.className='safe-area-guides';Object.assign(guide.style,{left:(safe.left/width*100)+'%',top:(safe.top/height*100)+'%',width:((width-safe.left-safe.right)/width*100)+'%',height:((height-safe.top-safe.bottom)/height*100)+'%'});c.append(guide)}renderSelectionOverlay(c);$('#canvasSize').textContent=width+' × '+height;$('#canvasSizeFooter').textContent=width+' × '+height;$('#canvasName').textContent=state.design.name;$('#layerCount').textContent=state.design.objects.length;updateProfileButton()}
function startDrag(e,id){const o=state.design.objects.find(x=>x.id===id);if(!o||o.locked)return;e.preventDefault();state.selected=id;const canvas=$('#watchCanvas'),logicalWidth=state.design.canvas.width,logicalHeight=state.design.canvas.height;state.drag={id,startX:e.clientX,startY:e.clientY,x:o.transform.x,y:o.transform.y,scaleX:logicalWidth/Math.max(1,canvas.clientWidth),scaleY:logicalHeight/Math.max(1,canvas.clientHeight)};e.currentTarget.setPointerCapture(e.pointerId);const move=ev=>{if(!state.drag)return;const d=state.drag;o.transform.x=Math.max(-logicalWidth,Math.min(logicalWidth,d.x+(ev.clientX-d.startX)*d.scaleX));o.transform.y=Math.max(-logicalHeight,Math.min(logicalHeight,d.y+(ev.clientY-d.startY)*d.scaleY));renderCanvas()};const end=()=>{state.drag=null;saveDraft();window.removeEventListener('pointermove',move);window.removeEventListener('pointerup',end)};window.addEventListener('pointermove',move);window.addEventListener('pointerup',end)}
function startResize(e,id,corner){
 e.preventDefault();e.stopPropagation();
 const o=state.design?.objects?.find(x=>x.id===id);
 if(!o||o.locked||!['nw','ne','sw','se'].includes(corner))return;
 const finiteOr=(value,fallback)=>{const number=Number(value);return Number.isFinite(number)?number:fallback};
 const positiveOr=(value,fallback)=>{const number=Number(value);return Number.isFinite(number)&&number>0?number:fallback};
 const clamp=(value,min,max)=>Math.max(min,Math.min(max,value));
 const t=o.transform&&typeof o.transform==='object'&&!Array.isArray(o.transform)?o.transform:(o.transform={});
 const logicalWidth=positiveOr(state.design?.canvas?.width,240),logicalHeight=positiveOr(state.design?.canvas?.height,240);
 const canvas=$('#watchCanvas'),scaleX=logicalWidth/positiveOr(canvas?.clientWidth,1),scaleY=logicalHeight/positiveOr(canvas?.clientHeight,1);
 const textTypes=['text','digital-clock','date','weather','moon','sunrise-sunset'];
 let textStyle=null;
 if(textTypes.includes(o.type)){if(!o.textStyle||typeof o.textStyle!=='object'||Array.isArray(o.textStyle))o.textStyle={fontSize:16,fill:'#ffffff'};textStyle=o.textStyle}
 const start={x:finiteOr(e.clientX,0),y:finiteOr(e.clientY,0),left:finiteOr(t.x,0),top:finiteOr(t.y,0),width:positiveOr(t.width,4),height:positiveOr(t.height,4),glyphScaleX:clamp(finiteOr(textStyle?.scaleX,1),0.1,8),glyphScaleY:clamp(finiteOr(textStyle?.scaleY,1),0.1,8)};
 // Repair malformed legacy/local drafts at interaction time; never divide by zero or propagate NaN/Infinity.
 Object.assign(t,{x:start.left,y:start.top,width:start.width,height:start.height});
 const move=ev=>{
  const pointerX=Number(ev.clientX),pointerY=Number(ev.clientY);
  if(!Number.isFinite(pointerX)||!Number.isFinite(pointerY))return;
  const dx=(pointerX-start.x)*scaleX,dy=(pointerY-start.y)*scaleY;
  if(!Number.isFinite(dx)||!Number.isFinite(dy))return;
  let left=start.left,top=start.top,width=start.width,height=start.height;
  if(corner.includes('e'))width=Math.max(4,start.width+dx);
  if(corner.includes('s'))height=Math.max(4,start.height+dy);
  if(corner.includes('w')){width=Math.max(4,start.width-dx);left=start.left+(start.width-width)}
  if(corner.includes('n')){height=Math.max(4,start.height-dy);top=start.top+(start.height-height)}
  if(![left,top,width,height].every(Number.isFinite))return;
  Object.assign(t,{x:left,y:top,width,height});
  if(textStyle){if(corner.includes('e')||corner.includes('w'))textStyle.scaleX=clamp(start.glyphScaleX*(width/start.width),0.1,8);if(corner.includes('n')||corner.includes('s'))textStyle.scaleY=clamp(start.glyphScaleY*(height/start.height),0.1,8)}
  renderCanvas();
 };
 const end=()=>{window.removeEventListener('pointermove',move);window.removeEventListener('pointerup',end);saveDraft();render()};
 window.addEventListener('pointermove',move);window.addEventListener('pointerup',end);
}

function moveLayer(id,direction){const i=state.design.objects.findIndex(o=>o.id===id),j=i+direction;if(i<0||j<0||j>=state.design.objects.length)return;const a=state.design.objects[i],b=state.design.objects[j];[a.transform.zIndex,b.transform.zIndex]=[b.transform.zIndex??j,a.transform.zIndex??i];state.design.objects.splice(i,1);state.design.objects.splice(j,0,a);saveDraft();render()}
function deleteObject(id){const index=state.design.objects.findIndex(o=>o.id===id);if(index<0)return;const wasSelected=state.selected===id;state.design.objects.splice(index,1);if(wasSelected||!state.design.objects.some(o=>o.id===state.selected))state.selected=state.design.objects[Math.min(index,state.design.objects.length-1)]?.id||null;saveDraft();render()}
function renderObjects(){const list=$('#objectList');list.innerHTML='';if(!state.design.objects.length){list.innerHTML='<div class="empty-state">No layers yet. Add an object to start designing.</div>';return}state.design.objects.slice().reverse().forEach(o=>{const row=document.createElement('div');row.className='object-row'+(o.id===state.selected?' active':'');row.innerHTML='<span>◇</span><span class="obj-name"></span><button title="Move layer up" aria-label="Move layer up">↑</button><button title="Move layer down" aria-label="Move layer down">↓</button><button title="Toggle visibility" aria-label="Toggle visibility">'+(o.visible===false?'◌':'◉')+'</button><button title="Delete" aria-label="Delete">×</button>';row.querySelector('.obj-name').textContent=o.name;row.onclick=()=>{state.selected=o.id;render()};row.children[2].onclick=e=>{e.stopPropagation();moveLayer(o.id,1)};row.children[3].onclick=e=>{e.stopPropagation();moveLayer(o.id,-1)};row.children[4].onclick=e=>{e.stopPropagation();o.visible=o.visible===false;saveDraft();render()};row.children[5].onclick=e=>{e.stopPropagation();deleteObject(o.id)};list.append(row)})}
function field(label,key,value,type='text',opts={}){const wrap=document.createElement('div');wrap.className='field';const l=document.createElement('label');l.textContent=label;wrap.append(l);let input;if(type==='select'){input=document.createElement('select');let group=null;opts.options.forEach(([v,t,g])=>{if(g&&g!==group){group=g;const og=document.createElement('optgroup');og.label=g;input.append(og)}const op=document.createElement('option');op.value=v;op.textContent=t;(g?input.querySelector('optgroup:last-of-type'):input).append(op)});input.value=value??''}else{input=document.createElement('input');input.type=type;input.value=value??'';if(type==='number'){input.step=opts.step||1;input.min=opts.min??'';input.max=opts.max??''}}input.addEventListener('input',()=>{opts.onChange?opts.onChange(input.value):opts.target[opts.prop]=type==='number'?Number(input.value):input.value;saveDraft();renderCanvas()});wrap.append(input);return wrap}
const GOOGLE_PREVIEW_FONTS=new Set(['Inter','Manrope','Plus Jakarta Sans','Nunito Sans','Roboto','Roboto Flex','Noto Sans','Open Sans','Lato','Montserrat','Poppins','Ubuntu','Merriweather','Playfair Display','Lora','Bodoni Moda','Orbitron','Audiowide','Rajdhani','Exo 2','Oswald','Bebas Neue','Anton','Space Grotesk','Space Mono','IBM Plex Mono','JetBrains Mono','Fira Code','VT323','Press Start 2P','Pixelify Sans','Silkscreen','Tiny5','DotGothic16']);
function loadPreviewFont(family){if(family==='WFS Mono 5x7 v1'||String(family||'').startsWith('WFSFont_'))return;if(!GOOGLE_PREVIEW_FONTS.has(family))return;const id='wfs-preview-font-'+family.toLowerCase().replace(/[^a-z0-9]+/g,'-');let link=document.getElementById(id);if(!link){link=document.createElement('link');link.id=id;link.rel='stylesheet';link.href='https://fonts.googleapis.com/css2?family='+encodeURIComponent(family).replace(/%20/g,'+')+':wght@100;200;300;400;500;600;700;800;900&display=swap';document.head.append(link)}if(document.fonts?.load){[100,200,300,400,500,600,700,800,900].forEach(weight=>document.fonts.load(weight+' 16px "'+family+'"').catch(()=>{}))}}
function renderInspector(){const host=$('#inspector');host.innerHTML='';const o=selectedObject();if(!o){host.innerHTML='<div class="empty-state">Select a layer to edit its properties.</div>';return}const t=o.transform,s=o.textStyle||(o.textStyle={fontSize:16,fill:'#ffffff'});const previewFonts=[['WFS Mono 5x7 v1','WFS Mono 5x7 v1 · device bitmap','Device R1'],['system-ui','System default','Apple / system'],['-apple-system','iOS / macOS (SF fallback)','Apple / system'],['Inter','Inter · clean iPhone-like','Apple / system'],['Manrope','Manrope · rounded modern','Apple / system'],['Plus Jakarta Sans','Plus Jakarta Sans','Apple / system'],['Nunito Sans','Nunito Sans · soft','Apple / system'],['Roboto','Roboto · Android / Samsung-like','Android / Samsung'],['Roboto Flex','Roboto Flex · variable','Android / Samsung'],['Noto Sans','Noto Sans','Android / Samsung'],['Arial','Arial','Classic / Office'],['Verdana','Verdana','Classic / Office'],['Tahoma','Tahoma','Classic / Office'],['Trebuchet MS','Trebuchet MS','Classic / Office'],['Open Sans','Open Sans','Classic / Office'],['Lato','Lato','Classic / Office'],['Montserrat','Montserrat','Classic / Office'],['Poppins','Poppins','Classic / Office'],['Ubuntu','Ubuntu','Classic / Office'],['Georgia','Georgia · serif','Serif / editorial'],['Merriweather','Merriweather','Serif / editorial'],['Playfair Display','Playfair Display','Serif / editorial'],['Lora','Lora','Serif / editorial'],['Bodoni Moda','Bodoni Moda','Serif / editorial'],['Times New Roman','Times New Roman','Serif / editorial'],['Orbitron','Orbitron · sci-fi','Display / futuristic'],['Audiowide','Audiowide','Display / futuristic'],['Rajdhani','Rajdhani','Display / futuristic'],['Exo 2','Exo 2','Display / futuristic'],['Oswald','Oswald · condensed','Display / futuristic'],['Bebas Neue','Bebas Neue','Display / futuristic'],['Anton','Anton','Display / futuristic'],['Space Grotesk','Space Grotesk','Display / futuristic'],['Space Mono','Space Mono','Monospace'],['IBM Plex Mono','IBM Plex Mono','Monospace'],['JetBrains Mono','JetBrains Mono','Monospace'],['Fira Code','Fira Code','Monospace'],['VT323','VT323 · retro terminal','Pixel / retro'],['Press Start 2P','Press Start 2P · 8-bit','Pixel / retro'],['Pixelify Sans','Pixelify Sans · pixel','Pixel / retro'],['Silkscreen','Silkscreen','Pixel / retro'],['Tiny5','Tiny5 · tiny pixel','Pixel / retro'],['DotGothic16','DotGothic16','Pixel / retro'],['Courier New','Courier New','Monospace'],['Impact','Impact','Classic / Office']];state.fonts.forEach(font=>previewFonts.push([font.family,font.name,'Imported fonts']));if(!previewFonts.some(([f])=>f===s.fontFamily))s.fontFamily='system-ui';const identity=document.createElement('div');identity.className='field';identity.innerHTML='<label>OBJECT NAME</label>';const name=document.createElement('input');name.value=o.name;name.oninput=()=>{o.name=name.value;saveDraft();renderObjects()};identity.append(name);host.append(identity);
const pos=document.createElement('div');pos.className='field-row';pos.append(field('X POSITION','x',t.x,'number',{target:t,prop:'x'}),field('Y POSITION','y',t.y,'number',{target:t,prop:'y'}));host.append(pos);const size=document.createElement('div');size.className='field-row';const isLine=o.type==='shape'&&o.shape==='line';size.append(field(isLine?'LINE LENGTH':'WIDTH','width',t.width,'number',{target:t,prop:'width',min:1,max:500}),field(isLine?'LINE THICKNESS':'HEIGHT','height',t.height,'number',{target:t,prop:'height',min:1,max:isLine?32:500}));host.append(size);
if(o.type==='digital-clock'){host.append(field('TIME FORMAT','timeFormat',o.timeFormat||'24h','select',{target:o,prop:'timeFormat',options:[['24h','24-hour'],['12h','12-hour']]}));host.append(field('CLOCK FORM','clockForm',s.clockForm||'modern','select',{target:s,prop:'clockForm',options:[['modern','Modern / iPhone-like'],['rounded','Rounded'],['thin','Thin elegant'],['condensed','Condensed / Samsung-like'],['pixel','Pixel'],['segment','7-segment digital'],['proportional','Proportional']]}))}
if(['text','moon','sunrise-sunset'].includes(o.type)){host.append(field('TEXT CONTENT','text',o.text||'','text',{target:o,prop:'text'}))}
const textTypes=['text','digital-clock','date','weather','moon','sunrise-sunset'];
if(textTypes.includes(o.type)){
 host.append(field('FONT SIZE','fontSize',s.fontSize||16,'number',{target:s,prop:'fontSize',min:1,max:120}),field('TEXT COLOR','fill',s.fill||'#ffffff','color',{target:s,prop:'fill'}));
 if(['text','digital-clock','date','weather'].includes(o.type))host.append(field('GLYPH WIDTH SCALE','scaleX',s.scaleX??1,'number',{target:s,prop:'scaleX',min:0.1,max:8,step:0.1}),field('GLYPH HEIGHT SCALE','scaleY',s.scaleY??1,'number',{target:s,prop:'scaleY',min:0.1,max:8,step:0.1}));
 const supportedWeights=[400,500,600,700];if(!supportedWeights.includes(Number(s.fontWeight)))s.fontWeight=Number(s.fontWeight)>=550?700:400;const fontSample=document.createElement('div');fontSample.className='font-live-sample';fontSample.textContent='13:55  Aa Bb 0123';fontSample.style.fontFamily=s.fontFamily==='WFS Mono 5x7 v1'?'monospace':(s.fontFamily||'system-ui');fontSample.style.fontWeight=s.fontWeight||400;loadPreviewFont(s.fontFamily||'system-ui');
 const fontField=field('FONT FAMILY · PREVIEW','fontFamily',s.fontFamily||'system-ui','select',{target:s,prop:'fontFamily',options:previewFonts.map(([f,label,group])=>[f,label,group]),onChange:value=>{s.fontFamily=value;fontSample.style.fontFamily=value==='WFS Mono 5x7 v1'?'monospace':value;loadPreviewFont(value);}});const fontImport=document.createElement('button');fontImport.type='button';fontImport.className='btn small';fontImport.textContent='＋ Import font (.ttf / .otf / .woff)';fontImport.onclick=()=>$('#fontInput')?.click();host.append(fontField,fontImport,fontSample);
 host.append(field('FONT WEIGHT','fontWeight',s.fontWeight||400,'select',{target:s,prop:'fontWeight',options:[[400,'Regular · 400'],[500,'Medium · 500'],[600,'Semibold · 600'],[700,'Bold · 700']],onChange:value=>{s.fontWeight=Number(value);fontSample.style.fontWeight=String(value);loadPreviewFont(s.fontFamily||'system-ui');}}));
 host.append(field('TEXT ALIGNMENT','textAlign',s.textAlign||'center','select',{target:s,prop:'textAlign',options:[['left','Left'],['center','Center'],['right','Right']]}));
}
host.append(field('OPACITY (%)','opacity',Number((objectOpacity(o)*100).toFixed(2)),'number',{min:0,max:100,step:1,onChange:value=>setObjectOpacityPercent(o,value)}),field('ROTATION (°)','rotation',t.rotation||0,'number',{target:t,prop:'rotation',min:-360,max:360,step:1}));
const safeDeviceFonts=['system-ui','sans-serif','inherit','WFS Mono 5x7 v1'];
const warning=document.createElement('p');warning.className='compat-warning';warning.textContent='Preview only — reset to system-ui / 0° / 100% before ESP32 upload';warning.setAttribute('role','status');
const refreshCompatibilityWarning=()=>{const previewOnlyFont=!!s.fontFamily&&!safeDeviceFonts.includes(s.fontFamily);const r1FontUnsupported=s.fontFamily==='WFS Mono 5x7 v1'&&!globalThis.WFSR1Preview?.isCompatible(s,objectText(o));warning.textContent=r1FontUnsupported?'WFS Mono 5x7 v1 requires 8/16/24/32 px, Regular 400, zero letter spacing and 1× scale.':'Preview only — reset to a supported font / 0° / 100% before ESP32 upload';warning.hidden=!(previewOnlyFont||r1FontUnsupported||Number(t.rotation||0)!==0||objectOpacity(o)<1)};
refreshCompatibilityWarning();host.append(warning);
host.querySelectorAll('input,select').forEach(control=>control.addEventListener('input',refreshCompatibilityWarning));
if(o.type==='analog-clock'){const note=document.createElement('p');note.className='muted';note.textContent='Hand opacity is saved in the project and rendered in Web preview. Current ESP32 firmware does not support per-hand transparency; set every hand to 100% before uploading.';host.append(note);const hc=o.handConfig||(o.handConfig={});const handDefaults={hour:{length:48,width:5,color:'#f4f0e6',tail:4,visible:true},minute:{length:72,width:3,color:'#f4f0e6',tail:5,visible:true},second:{length:86,width:1.5,color:'#ff0000',tail:18,visible:true}};['hour','minute','second'].forEach(key=>{hc[key]=hc[key]||{};const h=hc[key];const d=handDefaults[key];const section=document.createElement('section');section.className='panel-section';section.innerHTML='<div class=\'panel-heading\'><h3>'+key.toUpperCase()+' HAND</h3></div>';section.append(field('COLOR',key+'Color',h.color||d.color,'color',{onChange:v=>h.color=v}),field('LENGTH (% dial radius)',key+'Length',h.length??d.length,'number',{min:0,max:100,step:1,onChange:v=>h.length=Number(v)}),field('THICKNESS (PX)',key+'Width',h.width??d.width,'number',{min:.25,max:16,step:.25,onChange:v=>h.width=Number(v)}),field('TAIL (% radius)',key+'Tail',h.tail??d.tail,'number',{min:0,max:50,step:1,onChange:v=>h.tail=Number(v)}),field('OPACITY (%)',key+'Opacity',Math.round(normalizeHandOpacity(h.opacity)*100),'number',{min:0,max:100,step:1,onChange:v=>setHandOpacityPercent(h,v)}));host.append(section)});host.append(field('OUTER RING','showOuterRing',hc.showOuterRing===false?'hide':'show','select',{options:[['show','Show'],['hide','Hide']],onChange:v=>hc.showOuterRing=v!=='hide'}),field('CENTER CAP COLOR','centerColor',hc.centerColor||s.fill||'#f4f0e6','color',{onChange:v=>hc.centerColor=v}),field('CENTER CAP RADIUS (PX)','centerRadius',hc.centerRadius??3,'number',{min:.5,max:12,step:.5,onChange:v=>hc.centerRadius=Number(v)}));}
if(o.type==='shape'){
 const shapeField=field('SHAPE','shape',o.shape||'circle','select',{target:o,prop:'shape',options:[['circle','Circle'],['rect','Rectangle'],['rounded-rect','Rounded rectangle'],['line','Line']],onChange:value=>{o.shape=value;if(value==='line')t.height=Math.max(1,Math.min(4,Number(t.height)||3));renderInspector();}});
 host.append(shapeField);
 if(o.shape==='line'){
  host.append(field('LINE COLOR','lineColor',o.style?.stroke||o.style?.fill||'#b7f36b','color',{onChange:v=>{o.style=o.style||{};o.style.stroke=v;o.style.fill=v}}));
 }else{
  host.append(field('FILL COLOR','shapeFill',o.style?.fill||'#b7f36b','color',{onChange:v=>{o.style=o.style||{};o.style.fill=v}}),field('STROKE COLOR','stroke',o.style?.stroke||'#ffffff','color',{onChange:v=>{o.style=o.style||{};o.style.stroke=v}}),field('STROKE WIDTH','strokeWidth',o.style?.strokeWidth||0,'number',{min:0,max:32,step:1,onChange:v=>{o.style=o.style||{};o.style.strokeWidth=Math.max(0,Math.min(32,Math.round(Number(v)||0)))}}));
 }
}
host.append(field('LAYER ORDER','zIndex',t.zIndex??0,'number',{target:t,prop:'zIndex',min:-32768,max:32767}));const actions=document.createElement('div');actions.className='field-row';const lock=document.createElement('button');lock.className='btn small';lock.textContent=o.locked?'Unlock layer':'Lock layer';lock.onclick=()=>{o.locked=!o.locked;saveDraft();render()};const del=document.createElement('button');del.className='btn small danger';del.textContent='Delete';del.onclick=()=>deleteObject(o.id);actions.append(lock,del);host.append(actions)}
let activeTemplateFilter='all';
const templateThumbnailCache=new Map();
function renderLegacyTemplateThumb(thumb,t){
 thumb.classList.add('template-thumb-legacy');thumb.style.background=t.bg||'#080b10';
 const analog=t.objects?.some(object=>object.type==='analog-clock');
 if(analog){const dial=document.createElement('div');dial.className='legacy-mini-dial';['hour','minute'].forEach(kind=>{const hand=document.createElement('i');hand.className='legacy-mini-hand '+kind;dial.append(hand)});const cap=document.createElement('i');cap.className='legacy-mini-cap';dial.append(cap);thumb.append(dial);return}
 const time=document.createElement('span');time.className='legacy-mini-time';time.textContent=t.id==='weather'?'10:08':t.id==='mono'?'10:08':'10:08';thumb.append(time);
 const secondary=document.createElement('span');secondary.className='legacy-mini-secondary';secondary.textContent=t.id==='weather'?'27 C':t.id==='sunrise'?'RISE 05:48':t.id==='mono'?'LOCAL TIME':t.id==='simple'?'FRI · 07 NOV':'FRI · 07 NOV';thumb.append(secondary);
}
function renderTemplates(){
 const g=$('#templateGrid');if(!g)return;g.innerHTML='';
 const filterHost=$('#templateFilters');
 if(filterHost&&!filterHost.dataset.bound){filterHost.dataset.bound='true';filterHost.addEventListener('click',event=>{const button=event.target.closest('[data-template-filter]');if(!button)return;activeTemplateFilter=button.dataset.templateFilter;renderTemplates()})}
 if(filterHost)filterHost.querySelectorAll('[data-template-filter]').forEach(button=>button.classList.toggle('active',button.dataset.templateFilter===activeTemplateFilter));
 const presetModule=globalThis.WfsWatchFacePresets;
 const cards=[...templates,...(presetModule?.SPECS||[])];
 cards.forEach(t=>{
  const category=t.category||(t.objects?.some(object=>object.type==='analog-clock')?'analog':'digital');
  if(activeTemplateFilter!=='all'&&category!==activeTemplateFilter)return;
  const isPreset=!!t.category&&!!presetModule;
  const b=document.createElement('button');b.className='template-card';b.dataset.category=category;
  const thumb=document.createElement('div');thumb.className='template-thumb';
  if(isPreset&&t.id.startsWith('ref-')&&typeof presetModule.renderLivePreview==='function'){
   const preview=document.createElement('canvas');preview.className='template-thumb-image';preview.width=480;preview.height=480;preview.dataset.templateLive=t.id;
   presetModule.renderLivePreview(t,preview,new Date());thumb.append(preview);
  }else if(isPreset&&typeof presetModule.renderThumbnail==='function'){
   let image=templateThumbnailCache.get(t.id);
   if(!image){image=presetModule.renderThumbnail(t);templateThumbnailCache.set(t.id,image)}
   const img=document.createElement('img');img.className='template-thumb-image';img.alt=t.name+' watch face preview';img.src=image;thumb.append(img);
  }else renderLegacyTemplateThumb(thumb,t);
  const title=document.createElement('strong');title.textContent=t.name;
  const description=document.createElement('small');description.textContent=t.description||(category==='analog'?'Analog · live hands':'Digital · live time');
  b.append(thumb,title,description);
  b.onclick=async()=>{
   if(state.design.objects.length&&!confirm('Replace the current design with this template?'))return;
   try{
    if(isPreset){
     if(typeof presetModule.renderBackground!=='function'||typeof presetModule.createObjects!=='function')throw Error('Preset renderer is incomplete');
     const assetId='preset_art_'+t.id;
     const data=presetModule.renderBackground(t);
     if(typeof data!=='string'||!data.startsWith('data:image/png'))throw Error('Preset artwork did not produce a PNG image');
     const asset={id:assetId,name:t.name+' artwork.png',data};
     await saveAsset(asset);
     const merged=new Map(state.images.map(item=>[item.id,item]));merged.set(assetId,asset);state.images=[...merged.values()];
     const design=blankDesign();design.name=t.name;design.canvas.backgroundColor=t.bg||'#080b10';design.objects=presetModule.createObjects(t,assetId);
     state.design=design;state.selected=design.objects[1]?.id||design.objects[0]?.id||null;
    }else{
     state.design=fromTemplate(t);state.selected=state.design.objects[0]?.id||null;
    }
    saveDraft();
    try{await pruneUnusedPresetAssets()}catch(error){console.warn('Could not prune unused preset artwork',error)}
    showView('editor');toast('Template loaded · live time enabled');
   }catch(error){toast('Could not load template: '+error.message)}
  };
  g.append(b);
 });
}
function renderLibrary(){const g=$('#libraryGrid');g.innerHTML='';const list=getDesigns();if(!list.length){g.innerHTML='<div class="empty-state">Your saved designs will appear here.</div>';return}list.forEach(d=>{const card=document.createElement('article');card.className='design-card';const preview=document.createElement('div');preview.className='design-preview';preview.style.background=d.canvas.backgroundColor;preview.textContent=d.objects.find(o=>o.type==='digital-clock')?'10:08':'◷';const title=document.createElement('h3');title.textContent=d.name;const desc=document.createElement('p');desc.textContent=d.objects.length+' layers · '+new Date(d.updatedAt).toLocaleDateString();const row=document.createElement('div');row.className='field-row';const open=document.createElement('button');open.className='btn small';open.textContent='Open';open.onclick=()=>loadDesign(d);const remove=document.createElement('button');remove.className='btn small danger';remove.textContent='Delete';remove.onclick=()=>{localStorage.setItem(STORAGE_KEY,JSON.stringify(getDesigns().filter(x=>x.designId!==d.designId)));renderLibrary()};row.append(open,remove);card.append(preview,title,desc,row);g.append(card)})}
function showView(view){state.view=view;document.body.dataset.view=view;document.querySelectorAll('[data-view]').forEach(el=>el.classList.toggle('hidden',el.dataset.view!==view));document.querySelectorAll('[data-nav]').forEach(el=>el.classList.toggle('active',el.dataset.nav===view));if(view==='library')renderLibrary();if(view==='templates')renderTemplates();if(view==='settings')renderSettings();if(view==='editor')render();syncLivePreviewLoop()}
function render(){if(!state.design)return;$('#designName').value=state.design.name;renderCanvas();renderObjects();renderInspector();updateProfileButton();$('#modeHint').textContent='Select a layer to adjust its position, size, appearance and behavior.';syncLivePreviewLoop()}
function updateLiveEditorObjects(now=new Date()){
 const canvas=$('#watchCanvas');if(!canvas||!state.design)return;
 const objects=new Map(state.design.objects.map(object=>[object.id,object]));
 canvas.querySelectorAll('.watch-object[data-id]').forEach(element=>{
  const object=objects.get(element.dataset.id);if(!object||object.visible===false)return;
  if(object.type==='wave'){renderWavePreview(element,object,now);return;}
  if(object.type==='digital-clock'||object.type==='date'){
   const glyph=element.querySelector('span');if(glyph)glyph.textContent=objectText(object,now);
   return;
  }
  if(object.type!=='analog-clock')return;
  const svg=element.querySelector('svg');if(!svg)return;
  const width=Math.max(1,roundFirmwarePixel(object.transform?.width??100));
  const height=Math.max(1,roundFirmwarePixel(object.transform?.height??100));
  const cx=width/2,cy=height/2,radius=Math.min(width,height)/2-2,cfg=object.handConfig||{};
  const seconds=now.getSeconds()+now.getMilliseconds()/1000;
  const minutes=now.getMinutes()+seconds/60;
  const hours=(now.getHours()%12)+minutes/60;
  const angles={hour:hours*30-90,minute:minutes*6-90,second:seconds*6-90};
  const defaults={hour:{length:48,tail:4},minute:{length:72,tail:5},second:{length:86,tail:18}};
  svg.querySelectorAll('line[data-live-hand]').forEach(line=>{
   const key=line.getAttribute('data-live-hand'),hand={...defaults[key],...(cfg[key]||{})};
   if(!Object.prototype.hasOwnProperty.call(angles,key))return;
   const angle=angles[key]*Math.PI/180;
   const endRadius=radius*Math.max(0,Math.min(100,Number(hand.length)||0))/100;
   const tailRadius=radius*Math.max(0,Number(hand.tail)||0)/100;
   line.setAttribute('x1',String(cx-Math.cos(angle)*tailRadius));
   line.setAttribute('y1',String(cy-Math.sin(angle)*tailRadius));
   line.setAttribute('x2',String(cx+Math.cos(angle)*endRadius));
   line.setAttribute('y2',String(cy+Math.sin(angle)*endRadius));
  });
 });
}
function renderLiveTemplateCards(now=new Date()){
 const module=globalThis.WfsWatchFacePresets;if(typeof module?.renderLivePreview!=='function')return;
 document.querySelectorAll('canvas[data-template-live]').forEach(canvas=>{
  const spec=module.SPECS.find(item=>item.id===canvas.dataset.templateLive);
  if(spec)module.renderLivePreview(spec,canvas,now);
 });
}
let livePreviewRaf=null,lastLivePreviewFrame=0;
function livePreviewIsActive(){
 if(state.view==='templates')return !!document.querySelector('canvas[data-template-live]');
 if(state.view==='editor')return !!state.design?.objects?.some(object=>object.visible!==false&&['analog-clock','digital-clock','date','wave'].includes(object.type));
 return false;
}
function runLivePreviewFrame(timestamp){
 livePreviewRaf=null;
 if(timestamp-lastLivePreviewFrame>=32){
  const now=new Date();
  if(state.view==='templates')renderLiveTemplateCards(now);
  else if(state.view==='editor')updateLiveEditorObjects(now);
  lastLivePreviewFrame=timestamp;
 }
 if(livePreviewIsActive())livePreviewRaf=window.requestAnimationFrame(runLivePreviewFrame);
}
function syncLivePreviewLoop(){
 if(livePreviewRaf!==null&&typeof window.cancelAnimationFrame==='function')window.cancelAnimationFrame(livePreviewRaf);
 livePreviewRaf=null;lastLivePreviewFrame=0;
 if(livePreviewIsActive()&&typeof window.requestAnimationFrame==='function')livePreviewRaf=window.requestAnimationFrame(runLivePreviewFrame);
}

function download(name,data,type){const a=document.createElement('a');const url=URL.createObjectURL(new Blob([data],{type}));a.href=url;a.download=name;a.click();URL.revokeObjectURL(url)}
async function exportJSON(){try{const usedCustomFonts=state.design.objects.some(object=>String(object.textStyle?.fontFamily||'').startsWith('WFSFont_'));if(usedCustomFonts)throw Error('This project uses imported fonts stored only in this browser. Portable font bundling is not implemented yet; switch those layers to a built-in font before exporting.');await ensureSchemaLoaded();const errors=validateDesign(state.design);if(errors.length){toast('Fix '+errors.length+' design issue(s) before export');return}const assetIds=[...new Set(state.design.objects.filter(o=>o.type==='image').map(o=>o.assetId))];const assets=assetIds.map(id=>state.images.find(a=>a.id===id));if(assets.some(a=>!a))throw Error('One or more image layers have missing source assets');const project={format:'watch-face-studio-project',version:1,design:serializeDesign(state.design),assets:assets.map(a=>({id:a.id,name:a.name,data:a.data}))};if(assets.reduce((total,a)=>total+a.data.length,0)>8000000)throw Error('Bundled image data exceeds the 8 MB portable project limit');const projectSchema=await ensureProjectSchemaLoaded();const projectErrors=validateJsonSchema(projectSchema,project);if(projectErrors.length)throw Error(projectErrors[0]);download((state.design.name.toLowerCase().replace(/[^a-z0-9]+/g,'-')||'watch-face')+'.wfsproject.json',JSON.stringify(project,null,2),'application/json');toast('Portable project exported with '+assets.length+' image asset(s)')}catch(e){toast('Export blocked: '+e.message)}}
function resolveSchemaRef(ref,root){if(typeof ref!=='string'||!ref.startsWith('#/'))return null;let value=root;for(const part of ref.slice(2).split('/')){const key=part.replace(/~1/g,'/').replace(/~0/g,'~');value=value?.[key]}return value||null}
function validateJsonSchema(schema,value,root=schema,path='$',depth=0){const errors=[];if(depth>64)return[path+': schema recursion limit'];if(!schema||typeof schema!=='object')return errors;if(schema.$ref){const target=resolveSchemaRef(schema.$ref,root);return target?validateJsonSchema(target,value,root,path,depth+1):[path+': unresolved schema reference '+schema.$ref]}const add=m=>{if(errors.length<30)errors.push(path+': '+m)};
 if(schema.allOf)for(const part of schema.allOf)errors.push(...validateJsonSchema(part,value,root,path,depth+1));
 if(schema.anyOf){const valid=schema.anyOf.some(part=>validateJsonSchema(part,value,root,path,depth+1).length===0);if(!valid)add('does not match any allowed schema')}
 if(schema.oneOf){const count=schema.oneOf.filter(part=>validateJsonSchema(part,value,root,path,depth+1).length===0).length;if(count!==1)add('must match exactly one allowed schema')}
 if(schema.if){const condition=validateJsonSchema(schema.if,value,root,path,depth+1).length===0;const branch=condition?schema.then:schema.else;if(branch)errors.push(...validateJsonSchema(branch,value,root,path,depth+1))}
 if(schema.type){const types=Array.isArray(schema.type)?schema.type:[schema.type];const matches=types.some(t=>t==='null'?value===null:t==='object'?value!==null&&typeof value==='object'&&!Array.isArray(value):t==='array'?Array.isArray(value):t==='integer'?Number.isInteger(value):t==='number'?typeof value==='number'&&Number.isFinite(value):t==='string'?typeof value==='string':t==='boolean'?typeof value==='boolean':false);if(!matches){add('expected '+types.join(' or '));return errors}}
 if(Object.prototype.hasOwnProperty.call(schema,'const')&&JSON.stringify(value)!==JSON.stringify(schema.const))add('must equal the required constant');
 if(schema.enum&&!schema.enum.some(item=>JSON.stringify(item)===JSON.stringify(value)))add('value is not in the allowed set');
 if(typeof value==='string'){if(schema.minLength!==undefined&&value.length<schema.minLength)add('is shorter than '+schema.minLength+' characters');if(schema.maxLength!==undefined&&value.length>schema.maxLength)add('exceeds '+schema.maxLength+' characters');if(schema.pattern){try{if(!(new RegExp(schema.pattern)).test(value))add('does not match the required pattern')}catch(e){add('has an invalid schema pattern')}}if(schema.format==='date-time'&&Number.isNaN(Date.parse(value)))add('must be a valid date-time')}
 if(typeof value==='number'){if(schema.minimum!==undefined&&value<schema.minimum)add('is below minimum '+schema.minimum);if(schema.maximum!==undefined&&value>schema.maximum)add('is above maximum '+schema.maximum);if(schema.exclusiveMinimum!==undefined&&value<=schema.exclusiveMinimum)add('must be greater than '+schema.exclusiveMinimum);if(schema.exclusiveMaximum!==undefined&&value>=schema.exclusiveMaximum)add('must be less than '+schema.exclusiveMaximum)}
 if(Array.isArray(value)){if(schema.minItems!==undefined&&value.length<schema.minItems)add('has fewer than '+schema.minItems+' items');if(schema.maxItems!==undefined&&value.length>schema.maxItems)add('has more than '+schema.maxItems+' items');if(schema.uniqueItems&&new Set(value.map(v=>JSON.stringify(v))).size!==value.length)add('contains duplicate items');if(schema.items&&typeof schema.items==='object')value.forEach((item,i)=>errors.push(...validateJsonSchema(schema.items,item,root,path+'['+i+']',depth+1)))}
 if(value&&typeof value==='object'&&!Array.isArray(value)){for(const key of schema.required||[])if(!Object.prototype.hasOwnProperty.call(value,key))add('is missing required property '+key);const properties=schema.properties||{};for(const [key,item] of Object.entries(value)){if(Object.prototype.hasOwnProperty.call(properties,key))errors.push(...validateJsonSchema(properties[key],item,root,path+'.'+key,depth+1));else if(schema.additionalProperties===false)add('contains unsupported property '+key);else if(schema.additionalProperties&&typeof schema.additionalProperties==='object')errors.push(...validateJsonSchema(schema.additionalProperties,item,root,path+'.'+key,depth+1))}}
 return errors.slice(0,30)}
function validateDesign(d){if(!d||typeof d!=='object'||Array.isArray(d))return ['Design must be a JSON object'];const e=[];if(!d.name?.trim())e.push('Name is required');if(!d.canvas||d.canvas.width<1||d.canvas.height<1)e.push('Canvas dimensions are invalid');if(!Array.isArray(d.objects))e.push('Objects must be an array');else{if(d.objects.length>128)e.push('Maximum 128 objects');for(const o of d.objects){if(!o.id||!o.type||!o.transform)e.push('Every object needs id, type and transform');if(o.type==='image'&&!o.assetId)e.push('Image layer is missing an asset');if(['digital-clock','date'].includes(o.type)&&!o.dataBinding)e.push(o.name+' needs a data binding')}}if(state.schema)e.push(...validateJsonSchema(state.schema,d));return [...new Set(e)].slice(0,30)}
async function ensureSchemaLoaded(){if(state.schema)return state.schema;const res=await fetch('./shared/schemas/watch-face.schema.json');if(!res.ok)throw Error('Shared Watch Face schema is unavailable');state.schema=await res.json();return state.schema}
async function ensureProjectSchemaLoaded(){if(state.projectSchema)return state.projectSchema;const res=await fetch('./shared/schemas/watch-face-project.schema.json');if(!res.ok)throw Error('Portable project schema is unavailable');state.projectSchema=await res.json();return state.projectSchema}
 async function validateAgainstSchema(){try{const schema=await ensureSchemaLoaded();const errors=validateJsonSchema(schema,state.design);if(errors.length)toast('Schema found '+errors.length+' issue(s): '+errors[0]);else toast('Design matches shared Watch Face schema')}catch(e){toast('Schema validation unavailable: '+e.message)}}
async function saveAssets(assets){if(!assets.length)return;const db=await openAssetDB();return new Promise((resolve,reject)=>{const tx=db.transaction('assets','readwrite');const store=tx.objectStore('assets');assets.forEach(asset=>store.put(asset));tx.oncomplete=()=>{db.close();resolve()};tx.onerror=()=>{db.close();reject(tx.error)};tx.onabort=()=>{db.close();reject(tx.error||Error('Asset import transaction aborted'))}})}
function importJSON(file){if(!file)return;const input=$('#jsonInput');const resetInput=()=>{if(input)input.value=''};if(file.size>12*1024*1024){toast('Import file exceeds the 12 MB safety limit');resetInput();return}const reader=new FileReader();reader.onerror=()=>{toast('Could not read the selected project file');resetInput()};reader.onabort=()=>{toast('Project import was cancelled');resetInput()};reader.onload=async()=>{try{await ensureSchemaLoaded();const parsed=JSON.parse(reader.result);let d=parsed,assets=[];if(parsed?.format==='watch-face-studio-project'){const projectSchema=await ensureProjectSchemaLoaded();const projectErrors=validateJsonSchema(projectSchema,parsed);if(projectErrors.length)throw Error(projectErrors[0]);d=parsed.design;assets=parsed.assets;const ids=new Set();for(const asset of assets){if(ids.has(asset.id))throw Error('Project contains a duplicate image asset ID');ids.add(asset.id);const existing=state.images.find(local=>local.id===asset.id);if(existing&&existing.data!==asset.data)throw Error('Project image asset ID conflicts with a different image already stored in this browser')}const required=new Set((d.objects||[]).filter(o=>o.type==='image').map(o=>o.assetId));for(const id of required)if(!ids.has(id))throw Error('Portable project is missing image asset '+id);for(const id of ids)if(!required.has(id))throw Error('Portable project contains an unused image asset '+id);if(assets.reduce((total,a)=>total+a.data.length,0)>8000000)throw Error('Bundled image data exceeds the 8 MB import limit')}const errors=validateDesign(d);if(errors.length)throw Error(errors.join('; '));const requiredIds=(d.objects||[]).filter(o=>o.type==='image').map(o=>o.assetId);const bundledIds=new Set(assets.map(a=>a.id));for(const id of requiredIds)if(!bundledIds.has(id)&&!state.images.some(a=>a.id===id))throw Error('Image asset '+id+' is not available in this browser or project file');await saveAssets(assets);if(assets.length){const merged=new Map(state.images.map(a=>[a.id,a]));assets.forEach(a=>merged.set(a.id,a));state.images=[...merged.values()]}loadDesign(d);toast('Design imported with '+assets.length+' bundled image asset(s)')}catch(e){toast('Import failed: '+e.message)}finally{resetInput()}};reader.readAsText(file)}
function openAssetDB(){return new Promise((resolve,reject)=>{const req=indexedDB.open('watch-face-studio-assets',2);req.onupgradeneeded=()=>{const db=req.result;if(!db.objectStoreNames.contains('assets'))db.createObjectStore('assets',{keyPath:'id'});if(!db.objectStoreNames.contains('fonts'))db.createObjectStore('fonts',{keyPath:'id'})};req.onsuccess=()=>resolve(req.result);req.onerror=()=>reject(req.error)})}
async function saveFont(font){const db=await openAssetDB();return new Promise((resolve,reject)=>{const tx=db.transaction('fonts','readwrite');tx.objectStore('fonts').put(font);tx.oncomplete=()=>{db.close();resolve()};tx.onerror=()=>{db.close();reject(tx.error)};tx.onabort=()=>{db.close();reject(tx.error||Error('Font storage transaction aborted'))}})}
async function loadFonts(){try{const db=await openAssetDB();state.fonts=await new Promise((resolve,reject)=>{const req=db.transaction('fonts').objectStore('fonts').getAll();req.onsuccess=()=>resolve(req.result||[]);req.onerror=()=>reject(req.error)});db.close();for(const font of state.fonts){try{const face=new FontFace(font.family,font.data,{style:'normal',weight:'100 900'});await face.load();document.fonts.add(face)}catch(error){console.warn('Could not restore imported font',font.name,error)}}}catch(error){console.warn('Custom font storage unavailable',error)}}
async function addFont(file){if(!file)return;const input=$('#fontInput');try{const ext=(file.name.split('.').pop()||'').toLowerCase();if(!['ttf','otf','woff','woff2'].includes(ext))throw Error('Choose a .ttf, .otf, .woff or .woff2 font file');if(file.size===0||file.size>2*1024*1024)throw Error('Font file must be between 1 byte and 2 MB');if(state.fonts.length>=12)throw Error('A browser library can store up to 12 imported fonts');const data=await file.arrayBuffer();const id=uid().replace(/[^A-Za-z0-9_-]/g,'_');const family='WFSFont_'+id;const face=new FontFace(family,data,{style:'normal',weight:'100 900'});await face.load();document.fonts.add(face);const font={id,family,name:file.name,data,format:ext,size:file.size};await saveFont(font);state.fonts.push(font);const selected=selectedObject();if(selected){selected.textStyle=selected.textStyle||{};selected.textStyle.fontFamily=family;saveDraft()}render();toast('Font imported for Web Studio preview. Device rendering is not enabled yet.')}catch(error){toast('Font import failed: '+(error?.message||error))}finally{if(input)input.value=''}}
async function saveAsset(asset){const db=await openAssetDB();return new Promise((resolve,reject)=>{const tx=db.transaction('assets','readwrite');tx.objectStore('assets').put(asset);tx.oncomplete=()=>{db.close();resolve()};tx.onerror=()=>{db.close();reject(tx.error)}})}
async function loadAssets(){try{const db=await openAssetDB();state.images=await new Promise((resolve,reject)=>{const req=db.transaction('assets').objectStore('assets').getAll();req.onsuccess=()=>resolve(req.result||[]);req.onerror=()=>reject(req.error)});db.close()}catch(e){console.warn('Image asset storage unavailable',e)}}
function collectReferencedAssetIds(){
 const ids=new Set(),add=design=>(design?.objects||[]).forEach(object=>{if(object?.type==='image'&&typeof object.assetId==='string'&&object.assetId)ids.add(object.assetId)});
 add(state.design);getDesigns().forEach(add);
 try{const draft=JSON.parse(localStorage.getItem(DRAFT_KEY)||'null');add(draft)}catch{}
 return ids;
}
async function pruneUnusedPresetAssets(){
 const used=collectReferencedAssetIds();
 const presetNames=new Set((globalThis.WfsWatchFacePresets?.SPECS||[]).map(spec=>spec.name+' artwork.png'));const stale=state.images.filter(asset=>(String(asset.id).startsWith('preset_art_')||presetNames.has(asset.name))&&!used.has(asset.id));
 if(!stale.length)return;
 const db=await openAssetDB();
 await new Promise((resolve,reject)=>{
  const tx=db.transaction('assets','readwrite'),store=tx.objectStore('assets');
  stale.forEach(asset=>store.delete(asset.id));
  tx.oncomplete=resolve;tx.onerror=()=>reject(tx.error);tx.onabort=()=>reject(tx.error||Error('Preset asset cleanup aborted'));
 });
 db.close();const removed=new Set(stale.map(asset=>asset.id));state.images=state.images.filter(asset=>!removed.has(asset.id));
}
function addImage(file){
 const input=$('#imageInput');
 const resetInput=()=>{if(input)input.value=''};
 if(!file)return;
 if(!file.type.startsWith('image/')){toast('Please select a supported image file');resetInput();return}
 if(file.size>5*1024*1024){toast('Image exceeds the 5 MB source-file limit');resetInput();return}
 const reader=new FileReader();
 reader.onerror=()=>{toast('Could not read the selected image');resetInput()};
 reader.onabort=()=>{toast('Image import was cancelled');resetInput()};
 reader.onload=async()=>{
  try{
   if(typeof reader.result!=='string'||!reader.result.startsWith('data:image/'))throw Error('The selected file did not produce a valid image');
   if(reader.result.length>8000000)throw Error('Encoded image exceeds the 8 MB portable asset limit');
   const usedIds=new Set((state.design?.objects||[]).filter(o=>o.type==='image').map(o=>o.assetId));
   if(usedIds.size>=16)throw Error('A portable project can contain at most 16 image assets');
   const existingBytes=state.images.filter(asset=>usedIds.has(asset.id)).reduce((total,asset)=>total+asset.data.length,0);
   if(existingBytes+reader.result.length>8000000)throw Error('Images in this design exceed the 8 MB portable project limit');
   const id=uid(),asset={id,data:reader.result,name:file.name};
   await saveAsset(asset);
   state.images.push(asset);
   const o={id:uid(),type:'image',name:file.name.slice(0,40),assetId:id,visible:true,locked:false,transform:{x:30,y:30,width:180,height:180,anchor:'top-left',zIndex:state.design.objects.length}};
   state.design.objects.push(o);state.selected=o.id;saveDraft();render();
   toast('Image saved in this browser and added to the design');
  }catch(e){toast('Could not add image: '+e.message)}
  finally{resetInput()}
 };
 try{reader.readAsDataURL(file)}catch(e){toast('Could not start image import: '+e.message);resetInput()}
}
async function sendLegacyCommand(command){if(!state.bleChar){toast('Connect to the watch first');return false}try{const bytes=new TextEncoder().encode(command);if(state.bleChar.properties.write&&state.bleChar.writeValueWithResponse)await state.bleChar.writeValueWithResponse(bytes);else if(state.bleChar.writeValueWithoutResponse)await state.bleChar.writeValueWithoutResponse(bytes);else await state.bleChar.writeValue(bytes);return true}catch(e){toast('BLE command failed: '+e.message);return false}}
function legacyStatus(message){const el=$('#legacyStatus');if(el)el.textContent=message;const studio=$('#templateTransferStatus');if(studio)studio.textContent=message}
function handleLegacyNotification(event){const chunk=new TextDecoder().decode(event.target.value);if(chunk.startsWith('AUTO_SLEEP:')){$('#autoSleepSelect').value=chunk.split(':')[1];legacyStatus('Current auto-sleep setting received');return}if(chunk.startsWith('AUTO_SLEEP_OK:')){legacyStatus('Auto-sleep setting saved');return}if(chunk==='ERR_AUTO_SLEEP'||chunk==='ERR_AUTO_SLEEP_STORAGE'){legacyStatus('Watch rejected the auto-sleep setting');return}if(chunk==='WEATHER_STARTED'){legacyStatus('Weather update started on the watch');return}if(chunk==='WEATHER_OK'){legacyStatus('Weather updated successfully');return}if(chunk==='WEATHER_FAILED'||chunk==='ERR_WIFI'){legacyStatus('Weather update failed; cached weather should remain on the watch');return}if(chunk==='WIFI_SCAN_STARTED'){legacyStatus('Watch is scanning Wi-Fi networks…');return}if(chunk==='WIFI_SCAN_ERROR'){legacyStatus('Wi-Fi scan failed on the watch');return}if(chunk==='GPS_OK'||chunk==='TIME_OK'||chunk==='SLEEP_OK'){legacyStatus('Watch acknowledged: '+chunk);return}state.legacyBuffer+=chunk;if(state.legacyBuffer.length>8192){state.legacyBuffer='';legacyStatus('Wi-Fi response was too large or incomplete');return}if(state.legacyBuffer.trim().endsWith(']')){try{const networks=JSON.parse(state.legacyBuffer);if(Array.isArray(networks)){const select=$('#wifiSelect');select.innerHTML='<option value="">Select a network</option>';networks.forEach(ssid=>{const op=document.createElement('option');op.value=ssid;op.textContent=ssid;select.append(op)});legacyStatus('Found '+networks.length+' Wi-Fi networks')}state.legacyBuffer=''}catch(e){state.legacyBuffer='';legacyStatus('Could not parse Wi-Fi scan response')}}}

const WFS_UUID={service:'f2c6b100-2f3a-4c1b-9d70-8e4a5c6b7100',controlRx:'f2c6b101-2f3a-4c1b-9d70-8e4a5c6b7100',controlTx:'f2c6b102-2f3a-4c1b-9d70-8e4a5c6b7100',dataRx:'f2c6b103-2f3a-4c1b-9d70-8e4a5c6b7100',dataTx:'f2c6b104-2f3a-4c1b-9d70-8e4a5c6b7100'};
function wfsCrc16(bytes){let crc=0xffff;for(let i=0;i<bytes.length;i++){crc^=bytes[i]<<8;for(let b=0;b<8;b++)crc=(crc&0x8000)?((crc<<1)^0x1021)&0xffff:(crc<<1)&0xffff}return crc}
function wfsCrc32(bytes){let crc=0xffffffff;for(let i=0;i<bytes.length;i++){crc^=bytes[i];for(let b=0;b<8;b++)crc=(crc&1)?((crc>>>1)^0xedb88320):(crc>>>1)}return (crc^0xffffffff)>>>0}
function wfsHex(bytes){return [...bytes].map(v=>v.toString(16).padStart(2,'0')).join('')}
function wfsEncodeFrame(type,payload=new Uint8Array(),sessionOverride){const w=state.wfs;if(!w)throw Error('WFS is not connected');if(payload.length>224)throw Error('WFS frame payload exceeds 224 bytes');const frame=new Uint8Array(16+payload.length),view=new DataView(frame.buffer);frame[0]=0x57;frame[1]=0x46;frame[2]=1;frame[3]=0;frame[4]=type;frame[5]=0;view.setUint16(6,w.txSequence++,true);view.setUint32(8,sessionOverride===undefined?w.sessionId:sessionOverride,true);view.setUint16(12,payload.length,true);view.setUint16(14,wfsCrc16(frame.subarray(0,14)),true);frame.set(payload,16);return frame}
function wfsDecodeFrame(data){const bytes=new Uint8Array(data.buffer,data.byteOffset,data.byteLength);if(bytes.length<16||bytes[0]!==0x57||bytes[1]!==0x46||bytes[2]!==1||bytes[3]>0||bytes[5]!==0)throw Error('Invalid WFS frame header');const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);const length=view.getUint16(12,true);if(bytes.length!==16+length||view.getUint16(14,true)!==wfsCrc16(bytes.subarray(0,14)))throw Error('WFS frame length or CRC mismatch');return {type:bytes[4],sequence:view.getUint16(6,true),sessionId:view.getUint32(8,true),payload:bytes.slice(16)}}
function waitForWfsMessage(type,timeout=8000){const w=state.wfs;if(!w)return Promise.reject(Error('WFS is not connected'));let entry;const promise=new Promise((resolve,reject)=>{entry={resolve,reject,timer:null};w.pending.set(type,entry);entry.timer=setTimeout(()=>{if(w.pending.get(type)===entry){w.pending.delete(type);reject(Error('WFS response timeout: 0x'+type.toString(16))) }},timeout)});promise.cancel=()=>{if(w.pending.get(type)===entry){w.pending.delete(type);clearTimeout(entry.timer);entry.resolve(null)}};return promise}
function handleWfsNotification(event){const w=state.wfs;if(!w)return;try{const frame=wfsDecodeFrame(event.target.value);if(w.sessionId&&frame.sessionId!==w.sessionId)throw Error('WFS session mismatch');if(frame.type===0x7f){const detail=new TextDecoder().decode(frame.payload);const error=Error('Device rejected request: '+detail);for(const entry of w.pending.values()){clearTimeout(entry.timer);entry.reject(error)}w.pending.clear();legacyStatus(error.message);return}if(frame.type===0x02)w.sessionId=frame.sessionId;const entry=w.pending.get(frame.type);if(entry){w.pending.delete(frame.type);clearTimeout(entry.timer);entry.resolve(frame)}}catch(e){legacyStatus('WFS notification error: '+e.message)}}
async function sendWfsFrame(type,payload,channel='control',sessionOverride){const w=state.wfs;if(!w)throw Error('Connect to the watch first');const bytes=payload||new Uint8Array();const maxPayload=channel==='data'?224:220;if(bytes.length>maxPayload)throw Error('WFS '+channel+' payload exceeds '+maxPayload+'-byte limit');const characteristic=channel==='data'?w.dataRx:w.controlRx;const frame=wfsEncodeFrame(type,bytes,sessionOverride);if(characteristic.writeValueWithResponse)await characteristic.writeValueWithResponse(frame);else await characteristic.writeValue(frame)}
async function sendWfsFrameAndWait(type,payload,responseType,timeout=8000,channel='control',sessionOverride){if(!state.wfs)throw Error('WFS is not connected');const pending=waitForWfsMessage(responseType,timeout);try{await sendWfsFrame(type,payload,channel,sessionOverride);const frame=await pending;if(frame===null)throw Error('WFS response waiter was cancelled');return frame}catch(error){pending.cancel?.();throw error}}
async function sendWfsJsonAndWait(type,value,responseType,timeout=8000){const payload=new TextEncoder().encode(JSON.stringify(value||{}));return sendWfsFrameAndWait(type,payload,responseType,timeout,'control')}
async function sendWfsJson(type,value){const payload=new TextEncoder().encode(JSON.stringify(value||{}));await sendWfsFrame(type,payload,'control')}
async function connectWfsProtocol(server){const service=await server.getPrimaryService(WFS_UUID.service);const controlRx=await service.getCharacteristic(WFS_UUID.controlRx);const controlTx=await service.getCharacteristic(WFS_UUID.controlTx);const dataRx=await service.getCharacteristic(WFS_UUID.dataRx);const dataTx=await service.getCharacteristic(WFS_UUID.dataTx);state.wfs={controlRx,controlTx,dataRx,dataTx,sessionId:0,txSequence:0,pending:new Map()};await controlTx.startNotifications();await dataTx.startNotifications();controlTx.addEventListener('characteristicvaluechanged',handleWfsNotification);dataTx.addEventListener('characteristicvaluechanged',handleWfsNotification);const hello=await sendWfsFrameAndWait(0x01,new TextEncoder().encode(JSON.stringify({minMajor:1,maxMajor:1,client:'WatchFaceStudio'})),0x02,8000,'control',0);const helloData=JSON.parse(new TextDecoder().decode(hello.payload));state.wfs.sessionId=hello.sessionId;if(!state.wfs.sessionId)throw Error('Device did not create a WFS session');const caps=await sendWfsFrameAndWait(0x03,new Uint8Array(),0x04,8000);const capabilityPayload=JSON.parse(new TextDecoder().decode(caps.payload));const capabilityValidator=globalThis.WfsDeviceCompatibility;if(!capabilityValidator||typeof capabilityValidator.validateCapabilities!=='function')throw Error('WFS capability validator is unavailable; reload Watch Face Studio.');state.wfsCapabilities=capabilityValidator.validateCapabilities(capabilityPayload);await refreshWfsStatus();legacyStatus('WFS v1 ready · '+helloData.device+' · package transfer '+(state.wfsCapabilities.upload?'available':'unavailable'));return state.wfsCapabilities}
async function refreshWfsStatus(){if(!state.wfs)return null;const frame=await sendWfsFrameAndWait(0x05,new Uint8Array(),0x06,8000);state.wfsStatus=JSON.parse(new TextDecoder().decode(frame.payload));const status=state.wfsStatus;if($('#deviceStatus'))$('#deviceStatus').textContent='Connected · '+(status.wifiConnected?'Wi-Fi online':'Wi-Fi offline');return status}
async function refreshWfsFaceStatus(){if(!state.wfs)throw Error('WFS is not connected');const frame=await sendWfsFrameAndWait(0x07,new Uint8Array(),0x08,8000);return JSON.parse(new TextDecoder().decode(frame.payload))}
// Canonical WFS wire format:// Canonical WFS wire format: RGB888 input -> RGB565 little-endian bytes.
function writeRgb888AsRgb565LE(red,green,blue,output,offset){
 const rgb565=((red>>3)<<11)|((green>>2)<<5)|(blue>>3);
 output[offset]=rgb565&0xff;
 output[offset+1]=(rgb565>>8)&0xff;
}
async function convertImageToRgb565(object,design){
 const source=state.images.find(a=>a.id===object.assetId);
 if(!source)throw Error(object.name+': image source not found');
 const image=new Image();image.src=source.data;
 if(image.decode)await image.decode();
 else await new Promise((resolve,reject)=>{image.onload=resolve;image.onerror=()=>reject(Error('Could not decode '+source.name))});
 const transform=object.transform||{};
 const x=Number(transform.x)||0,y=Number(transform.y)||0;
 const width=Number(transform.width),height=Number(transform.height);
 if(!Number.isFinite(x)||!Number.isFinite(y)||!Number.isFinite(width)||!Number.isFinite(height)||width<=0||height<=0)
  throw Error(object.name+': image position or size is invalid');
 const fitScale=Math.min(width/image.naturalWidth,height/image.naturalHeight);
 const drawWidth=image.naturalWidth*fitScale,drawHeight=image.naturalHeight*fitScale;
 const drawX=x+(width-drawWidth)/2,drawY=y+(height-drawHeight)/2;
 const {width:displaySize,height:displayHeight,centerX,centerY,radius}=WFS_FIRMWARE_DISPLAY;
 // Export bounds are the raster pixels that can actually be seen: source-image
 // coverage AND the circular LCD aperture. The editor keeps the original asset
 // and transform; this crop is performed only for the upload package.
 let left=displaySize,top=displayHeight,right=0,bottom=0;
 for(let py=0;py<displayHeight;py++){
  const cy=py+0.5-centerY;
  for(let px=0;px<displaySize;px++){
   const cx=px+0.5-centerX;
   if(cx*cx+cy*cy>=radius*radius)continue;
   if(px+0.5<drawX||px+0.5>=drawX+drawWidth||py+0.5<drawY||py+0.5>=drawY+drawHeight)continue;
   left=Math.min(left,px);top=Math.min(top,py);right=Math.max(right,px+1);bottom=Math.max(bottom,py+1);
  }
 }
 const outputWidth=right-left,outputHeight=bottom-top;
 if(outputWidth<=0||outputHeight<=0)throw Error(object.name+': image is outside the visible watch area');
 const imagePosition=design.objects.indexOf(object),imageZ=transform.zIndex??0;
 const intersectsRoundDisplay=(rect)=>{
  const nearestX=Math.max(rect.x,Math.min(centerX,rect.x+rect.width));
  const nearestY=Math.max(rect.y,Math.min(centerY,rect.y+rect.height));
  const dx=nearestX-centerX,dy=nearestY-centerY;
  return dx*dx+dy*dy<radius*radius;
 };
 const visibleImageRect={x:drawX,y:drawY,width:drawWidth,height:drawHeight};
 const hasUnderlyingLayer=design.objects.some((candidate,index)=>{
  if(candidate===object||candidate.visible===false)return false;
  const t=candidate.transform||{};
  const lowerOrder=(t.zIndex??0)<imageZ||((t.zIndex??0)===imageZ&&index<imagePosition);
  const candidateRect={x:Number(t.x)||0,y:Number(t.y)||0,width:Number(t.width)||0,height:Number(t.height)||0};
  const overlapLeft=Math.max(candidateRect.x,visibleImageRect.x);
  const overlapTop=Math.max(candidateRect.y,visibleImageRect.y);
  const overlapRight=Math.min(candidateRect.x+candidateRect.width,visibleImageRect.x+visibleImageRect.width);
  const overlapBottom=Math.min(candidateRect.y+candidateRect.height,visibleImageRect.y+visibleImageRect.height);
  const overlapRect={x:overlapLeft,y:overlapTop,width:overlapRight-overlapLeft,height:overlapBottom-overlapTop};
  return lowerOrder&&overlapRect.width>0&&overlapRect.height>0&&intersectsRoundDisplay(overlapRect);
 });
 // Probe alpha only within the cropped raster and the circular aperture.
 const alphaCanvas=document.createElement('canvas');alphaCanvas.width=outputWidth;alphaCanvas.height=outputHeight;
 const alphaCtx=alphaCanvas.getContext('2d',{willReadFrequently:true});
 alphaCtx.drawImage(image,drawX-left,drawY-top,drawWidth,drawHeight);
 const sourcePixels=alphaCtx.getImageData(0,0,outputWidth,outputHeight).data;let hasTransparency=false;
 for(let i=3,pixel=0;i<sourcePixels.length;i+=4,pixel++){
  const pixelX=left+(pixel%outputWidth)+0.5-centerX;
  const pixelY=top+Math.floor(pixel/outputWidth)+0.5-centerY;
  if(pixelX*pixelX+pixelY*pixelY<radius*radius&&sourcePixels[i]!==255){hasTransparency=true;break}
 }
 if(hasTransparency&&object.visible!==false&&hasUnderlyingLayer)
  throw Error(object.name+': transparent overlay images are not supported yet; place the transparent image below every other visible layer');
 const canvas=document.createElement('canvas');canvas.width=outputWidth;canvas.height=outputHeight;
 const ctx=canvas.getContext('2d',{willReadFrequently:true});
 ctx.fillStyle=design.canvas.backgroundColor||'#000000';ctx.fillRect(0,0,outputWidth,outputHeight);
 ctx.save();ctx.beginPath();ctx.arc(centerX-left,centerY-top,radius,0,Math.PI*2);ctx.clip();
 ctx.drawImage(image,drawX-left,drawY-top,drawWidth,drawHeight);ctx.restore();
 const rgba=ctx.getImageData(0,0,outputWidth,outputHeight).data;
 const bytes=new Uint8Array(outputWidth*outputHeight*2);
 for(let i=0,p=0;i<rgba.length;i+=4,p+=2){
  writeRgb888AsRgb565LE(rgba[i],rgba[i+1],rgba[i+2],bytes,p);
 }
 return {x:left,y:top,width:outputWidth,height:outputHeight,bytes};
}

async function compositeBottomImageLayers(design){
 const ordered=design.objects.map((object,index)=>({object,index}))
  .filter(entry=>entry.object.visible!==false)
  .sort((a,b)=>(Number(a.object.transform?.zIndex)||0)-(Number(b.object.transform?.zIndex)||0)||a.index-b.index);
 const bottomImages=[];
 for(const entry of ordered){
  if(entry.object.type!=='image')break;
  bottomImages.push(entry.object);
 }
 if(bottomImages.length<2)return null;

 const {width:displaySize,height:displayHeight,centerX,centerY,radius}=WFS_FIRMWARE_DISPLAY;
 const layers=[];
 let minX=displaySize,minY=displayHeight,maxX=0,maxY=0;
 for(const object of bottomImages){
  const source=state.images.find(asset=>asset.id===object.assetId);
  if(!source)throw Error(object.name+': image source not found');
  const image=new Image();
  image.src=source.data;
  if(image.decode)await image.decode();
  else await new Promise((resolve,reject)=>{
   image.onload=resolve;
   image.onerror=()=>reject(Error('Could not decode '+source.name));
  });
  const t=object.transform||{};
  const x=Number(t.x)||0,y=Number(t.y)||0;
  const width=Number(t.width),height=Number(t.height);
  if(!Number.isFinite(x)||!Number.isFinite(y)||!Number.isFinite(width)||!Number.isFinite(height)||width<=0||height<=0)
   throw Error(object.name+': image position or size is invalid');
  const scale=Math.min(width/image.naturalWidth,height/image.naturalHeight);
  const drawWidth=image.naturalWidth*scale,drawHeight=image.naturalHeight*scale;
  const drawX=x+(width-drawWidth)/2,drawY=y+(height-drawHeight)/2;
  layers.push({image,drawX,drawY,drawWidth,drawHeight});
  minX=Math.min(minX,drawX);minY=Math.min(minY,drawY);
  maxX=Math.max(maxX,drawX+drawWidth);maxY=Math.max(maxY,drawY+drawHeight);
 }
 let hasOverlap=false;
 for(let i=0;i<layers.length&&!hasOverlap;i++){
  for(let j=i+1;j<layers.length;j++){
   const a=layers[i],b=layers[j];
   if(Math.min(a.drawX+a.drawWidth,b.drawX+b.drawWidth)>Math.max(a.drawX,b.drawX)&&
      Math.min(a.drawY+a.drawHeight,b.drawY+b.drawHeight)>Math.max(a.drawY,b.drawY)){
    hasOverlap=true;break;
   }
  }
 }
 if(!hasOverlap)return null;
 const left=Math.max(0,Math.floor(minX)),top=Math.max(0,Math.floor(minY));
 const right=Math.min(displaySize,Math.ceil(maxX)),bottom=Math.min(displayHeight,Math.ceil(maxY));
 const outputWidth=right-left,outputHeight=bottom-top;
 if(outputWidth<=0||outputHeight<=0)throw Error('Composited background is outside the visible watch area');
 const nearestX=Math.max(left,Math.min(centerX,right));
 const nearestY=Math.max(top,Math.min(centerY,bottom));
 const dx=nearestX-centerX,dy=nearestY-centerY;
 if(dx*dx+dy*dy>=radius*radius)throw Error('Composited background is outside the circular display');

 const canvas=document.createElement('canvas');
 canvas.width=outputWidth;canvas.height=outputHeight;
 const ctx=canvas.getContext('2d',{willReadFrequently:true});
 if(!ctx)throw Error('Could not create the image compositing canvas');
 ctx.fillStyle=design.canvas.backgroundColor||'#000000';
 ctx.fillRect(0,0,outputWidth,outputHeight);
 ctx.save();
 ctx.beginPath();
 ctx.arc(centerX-left,centerY-top,radius,0,Math.PI*2);
 ctx.clip();
 ctx.globalCompositeOperation='source-over';
 for(const layer of layers){
  ctx.drawImage(layer.image,layer.drawX-left,layer.drawY-top,layer.drawWidth,layer.drawHeight);
 }
 ctx.restore();
 const rgba=ctx.getImageData(0,0,outputWidth,outputHeight).data;
 const bytes=new Uint8Array(outputWidth*outputHeight*2);
 for(let i=0,p=0;i<rgba.length;i+=4,p+=2){
  writeRgb888AsRgb565LE(rgba[i],rgba[i+1],rgba[i+2],bytes,p);
 }
 return {
  objectId:bottomImages[0].id,
  objectIds:bottomImages.map(object=>object.id),
  converted:{x:left,y:top,width:outputWidth,height:outputHeight,bytes}
 };
}

async function buildWfsPackage(design){
 const packageDesign=serializeDesign(design);
 // Preview-only analog styling is not part of the WFS v1 wire contract.
 for(const object of packageDesign.objects||[]){
  if(object.type!=='analog-clock'||!object.handConfig)continue;
  for(const key of ['hour','minute','second']){
   const hand=object.handConfig[key];if(!hand)continue;
   const opacity=normalizeHandOpacity(hand.opacity);
   if(opacity<1)throw Error((object.name||'Analog clock')+': per-hand opacity is saved in the project and shown in Web preview, but current ESP32 firmware does not support per-hand transparency. Set the '+key+' hand opacity to 100% before uploading.');
   delete hand.opacity;
  }
 }
 let hasPreviewOnlyClockForm=false;
 for(const object of packageDesign.objects||[])if(object.textStyle&&Object.prototype.hasOwnProperty.call(object.textStyle,'clockForm')){hasPreviewOnlyClockForm=true;delete object.textStyle.clockForm}
 // Stage 1: schema/data validity. Invalid WFS v1 documents always block.
 const schema=await ensureSchemaLoaded(),schemaErrors=validateJsonSchema(schema,packageDesign);
 if(schemaErrors.length)throw Error('Schema validation failed: '+schemaErrors[0]);
 // Stage 2: the shared firmware parser/renderer contract. Every rule remains blocking.
 const caps=state.wfsCapabilities||{};
 // Consume the negotiated capability envelope, but fail closed if the advertised raster profile differs from this 240px encoder.
 const advertisedProfileId=caps.pid;
 const advertisedWidth=caps.cw;
 const advertisedHeight=caps.ch;
 const advertisedShape=caps.cs;
 if(advertisedProfileId!==WFS_FIRMWARE_PROFILE_ID||advertisedWidth!==WFS_FIRMWARE_DISPLAY.width||advertisedHeight!==WFS_FIRMWARE_DISPLAY.height||advertisedShape!=='circle'){
  throw Error('Connected firmware advertises a display profile that the current WFS v1 rasterizer cannot safely package');
 }
 const effectiveCaps={
  ...caps,
  pid:advertisedProfileId,cw:advertisedWidth,ch:advertisedHeight,cs:advertisedShape,
  bw:caps.bw,bh:caps.bh,obj:caps.obj,
  assets:caps.assets,json:caps.json,img:caps.img,stage:caps.stage,el:caps.el,wc:caps.wc
 };
 const availableAssetIds=new Set(state.images.map(asset=>asset.id));
 const compatibilityModule=globalThis.WfsDeviceCompatibility;
 if(!compatibilityModule||typeof compatibilityModule.errors!=='function')throw Error('Device compatibility validator is unavailable; reload Watch Face Studio before uploading.');
 // The current integrated firmware advertises exactly text + shape (t,s).
 // Apply the strict R1 scene contract to every package for that profile, while
 // keeping the generic WFS1 exporter fixtures/profiles independent of R1 limits.
 const advertisedElementCodes=typeof caps.el==='string'?caps.el.split(','):[];
 const isR1OnlyProfile=caps.img===false&&advertisedElementCodes.length===2&&advertisedElementCodes.includes('t')&&advertisedElementCodes.includes('s');
 if(isR1OnlyProfile){
  if(typeof compatibilityModule.validateR1Design!=='function')throw Error('R1 renderer compatibility validator is unavailable; reload Watch Face Studio before uploading.');
  const r1Errors=compatibilityModule.validateR1Design(packageDesign);
  if(r1Errors.length)throw Error('R1 rendering profile validation failed:\n'+r1Errors.join('\\n'));
 }
 const compatibilityErrors=[...new Set(compatibilityModule.errors(packageDesign,effectiveCaps,availableAssetIds))];
 if(compatibilityErrors.length)throw Error('Firmware compatibility validation failed:\n'+compatibilityErrors.join('\n'));
 // Stage 3: package safety. Validate converted bitmaps and actual payload sizes before transfer.
 const packageAssets=[],assetBytes=[],assetIds=new Map(),preconvertedImages=new Map();let assetOffset=0;
 const compositeResult=await compositeBottomImageLayers(packageDesign);
 if(compositeResult){
  const first=packageDesign.objects.find(o=>o.id===compositeResult.objectId);
  if(!first)throw Error('Composited background object disappeared during package preparation');
  first.name='Composited background';first.assetId='asset_composited_background';
  Object.assign(first.transform,{x:compositeResult.converted.x,y:compositeResult.converted.y,width:compositeResult.converted.width,height:compositeResult.converted.height,rotation:0,opacity:1});
  const removed=new Set(compositeResult.objectIds.slice(1));
  packageDesign.objects=packageDesign.objects.filter(o=>!removed.has(o.id));preconvertedImages.set(first.id,compositeResult.converted);
 }
 for(const object of packageDesign.objects.filter(o=>o.type==='image')){
  const converted=preconvertedImages.get(object.id)||await convertImageToRgb565(object,packageDesign);
  const maxBitmapWidth=Math.min(WFS_FIRMWARE_DISPLAY.width,effectiveCaps.bw);
  const maxBitmapHeight=Math.min(WFS_FIRMWARE_DISPLAY.height,effectiveCaps.bh);
  if(converted.width<1||converted.height<1||converted.width>maxBitmapWidth||converted.height>maxBitmapHeight||converted.bytes.length>maxBitmapWidth*maxBitmapHeight*2)throw Error(object.name+': cropped visible RGB565 image exceeds device bitmap limit ('+maxBitmapWidth+' × '+maxBitmapHeight+')');
  const originalId=object.assetId,sourceTransform=object.transform;
  const key=originalId+':'+sourceTransform.x+','+sourceTransform.y+','+sourceTransform.width+'x'+sourceTransform.height+'->'+converted.x+','+converted.y+','+converted.width+'x'+converted.height;
  let packageAssetId=assetIds.get(key);
  if(!packageAssetId){
   packageAssetId='asset_'+packageAssets.length+'_'+converted.width+'x'+converted.height;
   const digest=new Uint8Array(await crypto.subtle.digest('SHA-256',converted.bytes));
   packageAssets.push({assetId:packageAssetId,mediaType:'image/rgb565',encoding:'rgb565le',width:converted.width,height:converted.height,byteLength:converted.bytes.length,offset:assetOffset,sha256:wfsHex(digest)});
   assetBytes.push(converted.bytes);assetOffset+=converted.bytes.length;assetIds.set(key,packageAssetId);
  }
  object.assetId=packageAssetId;Object.assign(object.transform,{x:converted.x,y:converted.y,width:converted.width,height:converted.height});
 }
 const maxAssets=effectiveCaps.assets;
 if(packageAssets.length>maxAssets)throw Error('This firmware supports at most '+maxAssets+' image assets per face');
 const layoutBytes=new TextEncoder().encode(JSON.stringify(packageDesign)),maxJsonBytes=effectiveCaps.json;
 if(layoutBytes.length>maxJsonBytes)throw Error('Design JSON exceeds device limit ('+maxJsonBytes+' bytes)');
 const layoutDigest=new Uint8Array(await crypto.subtle.digest('SHA-256',layoutBytes));
 const required=[...new Set(packageDesign.objects.map(o=>({'text':'text.basic','digital-clock':'clock.digital','analog-clock':'clock.analog','date':'date.basic','weather':'weather.temperature','shape':'shape.basic','image':'image.rgb565','wave':'wave.parametric'}[o.type])).filter(Boolean))];
 if(packageDesign.objects.some(o=>o.type==='weather'&&Array.isArray(o.weatherFields)&&o.weatherFields.includes('condition')))required.push('weather.condition');
 const manifest={packageFormatVersion:1,designId:packageDesign.designId,name:packageDesign.name,schemaVersion:1,deviceProfileId:packageDesign.deviceProfileId,requiredCapabilities:required,layoutSha256:wfsHex(layoutDigest),assets:packageAssets};
 const manifestBytes=new TextEncoder().encode(JSON.stringify(manifest)),payloadLength=manifestBytes.length+layoutBytes.length+assetOffset;
 const maxStageBytes=effectiveCaps.stage;
 if(maxStageBytes<=0||payloadLength+64>maxStageBytes)throw Error('Package exceeds currently available staging storage on the watch');
 const payload=new Uint8Array(payloadLength);let cursor=0;
 payload.set(manifestBytes,cursor);cursor+=manifestBytes.length;payload.set(layoutBytes,cursor);cursor+=layoutBytes.length;
 for(const bytes of assetBytes){payload.set(bytes,cursor);cursor+=bytes.length}
 const payloadDigest=new Uint8Array(await crypto.subtle.digest('SHA-256',payload));
 const header=new Uint8Array(64),view=new DataView(header.buffer);header.set([0x57,0x46,0x53,0x31],0);
 view.setUint16(4,1,true);view.setUint16(6,64,true);view.setUint32(8,manifestBytes.length,true);view.setUint32(12,layoutBytes.length,true);
 view.setUint16(16,packageAssets.length,true);view.setUint16(18,0,true);view.setUint32(20,payload.length,true);header.set(payloadDigest,24);
 view.setUint32(56,wfsCrc32(header.subarray(0,56)),true);
 return {blob:new Blob([header,payload],{type:'application/octet-stream'}),payloadSha256:wfsHex(payloadDigest),designId:packageDesign.designId,packageLength:header.length+payload.length,hasPreviewOnlyClockForm};
}
async function sendWfsChunkWithRetry(transferId,chunkIndex,chunk,expectedReceivedBytes,maxAttempts=3){const payload=new Uint8Array(8+chunk.length),view=new DataView(payload.buffer);view.setUint32(0,transferId,true);view.setUint32(4,chunkIndex,true);payload.set(chunk,8);const w=state.wfs;if(!w)throw Error('WFS disconnected during transfer');const frame=wfsEncodeFrame(0x22,payload);let lastError=null;for(let attempt=1;attempt<=maxAttempts;attempt++){const ackWait=waitForWfsMessage(0x23,8000);try{if(w.dataRx.writeValueWithResponse)await w.dataRx.writeValueWithResponse(frame);else await w.dataRx.writeValue(frame);const ack=await ackWait;if(ack.payload.length<14)throw Error('Device returned a malformed chunk acknowledgement');const ackView=new DataView(ack.payload.buffer,ack.payload.byteOffset,ack.payload.byteLength);if(ackView.getUint32(0,true)!==transferId||ackView.getUint32(4,true)!==chunkIndex)throw Error('Device acknowledged an unexpected chunk');const status=ack.payload[12];if(status!==0)throw Error('Device rejected chunk '+chunkIndex+' (status '+status+')');if(ackView.getUint32(8,true)!==expectedReceivedBytes)throw Error('Device byte counter does not match the sent chunk');return;}catch(error){ackWait.cancel?.();lastError=error;if(attempt===maxAttempts)break;legacyStatus('Retrying chunk '+(chunkIndex+1)+' · attempt '+(attempt+1)+'/'+maxAttempts);}}throw Error('Chunk '+chunkIndex+' failed after '+maxAttempts+' attempts: '+(lastError?.message||'acknowledgement timeout'));}
async function uploadCurrentDesign(){
 if(!state.wfs||!state.wfsCapabilities){legacyStatus('Connect to a WFS v1 watch first');toast('Connect to a WFS v1 watch first');return}
 if(!state.wfsCapabilities.upload){legacyStatus('This firmware does not currently accept face packages');toast('This firmware does not currently accept face packages');return}
 const button=$('#transferBtn'),original=button?.textContent||'↑ Upload to watch';if(button)button.disabled=true;
 let transferId=0,transferStarted=false;
 try{
  legacyStatus('Checking design compatibility…');
  const pack=await buildWfsPackage(state.design);
  if(pack.hasPreviewOnlyClockForm&&!confirm('This design uses a clock form that is preview-only. It will be removed from the WFS v1 package, and the watch will use its built-in font. Continue with upload?')){
   legacyStatus('Upload cancelled. The current watch face was not changed.');return;
  }
  const bytes=new Uint8Array(await pack.blob.arrayBuffer());transferId=crypto.getRandomValues(new Uint32Array(1))[0]||1;transferStarted=true;
  const readyFrame=await sendWfsJsonAndWait(0x20,{transferId,packageLength:pack.packageLength,payloadSha256:pack.payloadSha256,designId:pack.designId},0x21,10000);
  const ready=JSON.parse(new TextDecoder().decode(readyFrame.payload));
  if(ready.transferId!==transferId)throw Error('Device returned an invalid transfer reservation');
  const chunkSize=WfsDeviceCompatibility.validateChunkSize(ready.chunkSize);let chunkIndex=0;
  for(let offset=0;offset<bytes.length;offset+=chunkSize){
   const chunk=bytes.subarray(offset,Math.min(bytes.length,offset+chunkSize));
   await sendWfsChunkWithRetry(transferId,chunkIndex,chunk,offset+chunk.length,3);chunkIndex++;
   const percent=Math.round(Math.min(bytes.length,offset+chunk.length)/bytes.length*100);
   if(button)button.textContent='↑ Uploading '+percent+'%';legacyStatus('Transferring watch face · '+percent+'%');
  }
  const verifyFrame=await sendWfsJsonAndWait(0x24,{transferId},0x25,20000),verify=JSON.parse(new TextDecoder().decode(verifyFrame.payload));
  if(!verify.ok)throw Error('Package verification failed: '+(verify.error||'unknown error'));
  let applied;
  try{const applyFrame=await sendWfsJsonAndWait(0x26,{transferId},0x27,10000);applied=JSON.parse(new TextDecoder().decode(applyFrame.payload))}
  catch(error){
   if(!String(error?.message||error).includes('WFS response timeout: 0x27'))throw error;
   let faceStatus=null;try{faceStatus=await refreshWfsFaceStatus()}catch{}
   if(faceStatus?.faceId!==pack.designId||faceStatus?.transfer!=='COMPLETE')throw error;
   applied={ok:true,designId:faceStatus.faceId};legacyStatus('Apply acknowledgement was lost; active face confirmed on watch');
  }
  if(!applied.ok)throw Error('Device could not activate the new face');
  try{await refreshWfsStatus()}catch{}
  legacyStatus('Installed watch face · '+applied.designId);
  toast(pack.hasPreviewOnlyClockForm?'Uploaded. Preview-only clock form was omitted; watch uses its built-in font.':'Watch face uploaded and activated');
 }catch(e){
  if(transferStarted&&state.wfs){try{await sendWfsJson(0x28,{transferId})}catch{}}
  legacyStatus('Upload failed: '+e.message);toast('Upload failed: '+e.message);
 }finally{if(button){button.disabled=false;button.textContent=original}}
}
async function connectBLE(){if(!navigator.bluetooth){toast('Web Bluetooth is unavailable in this browser');return}try{const d=await navigator.bluetooth.requestDevice({filters:[{namePrefix:'ESP32_Watch'}],optionalServices:['4fafc201-1fb5-459e-8fcc-c5c9c331914b',WFS_UUID.service]});state.bleDevice=d;d.addEventListener('gattserverdisconnected',()=>{const oldWfs=state.wfs;if(oldWfs){for(const entry of oldWfs.pending.values()){clearTimeout(entry.timer);entry.reject(Error('WFS disconnected'))}oldWfs.pending.clear()}$('#deviceStatus').textContent='Disconnected';$('#deviceDot').classList.remove('online');state.bleChar=null;state.wfs=null;state.wfsCapabilities=null;state.wfsStatus=null;legacyStatus('Watch disconnected')});const server=await d.gatt.connect();const service=await server.getPrimaryService('4fafc201-1fb5-459e-8fcc-c5c9c331914b');state.bleChar=await service.getCharacteristic('beb5483e-36e1-4688-b7f5-ea07361b26a8');await state.bleChar.startNotifications();state.bleChar.addEventListener('characteristicvaluechanged',handleLegacyNotification);$('#deviceStatus').textContent='Connected';$('#deviceDot').classList.add('online');legacyStatus('Connected · checking WFS protocol…');try{await connectWfsProtocol(server)}catch(wfsError){state.wfs=null;state.wfsCapabilities=null;legacyStatus('Connected in legacy mode · WFS v1 unavailable: '+wfsError.message)}await sendLegacyCommand('GET_AUTO_SLEEP');toast('Watch connected')}catch(e){toast('Bluetooth connection failed: '+e.message)}}
async function syncLegacyTime(){if(await sendLegacyCommand('SYNC_TIME:'+Math.floor(Date.now()/1000)))legacyStatus('Time synchronization command sent')}
async function syncLegacyWeather(){if(await sendLegacyCommand('SYNC_WEATHER'))legacyStatus('Weather refresh requested')}
async function sleepLegacyWatch(){if(await sendLegacyCommand('SLEEP_ON'))legacyStatus('Light Sleep requested · use the BOOT button to wake the watch')}
async function sendPhoneLocation(){if(!navigator.geolocation){toast('Geolocation is not supported by this browser');return}legacyStatus('Requesting phone location permission…');navigator.geolocation.getCurrentPosition(async pos=>{const p=pos.coords;const ok=await sendLegacyCommand('GPS:'+p.latitude.toFixed(6)+','+p.longitude.toFixed(6));if(ok){await sendLegacyCommand('SYNC_TIME:'+Math.floor(Date.now()/1000));legacyStatus('Phone location and time sent to the watch')}},err=>{legacyStatus('Could not get location: '+err.message)},{enableHighAccuracy:true,maximumAge:30000,timeout:15000})}
async function scanLegacyWifi(){state.legacyBuffer='';if(await sendLegacyCommand('SCAN_WIFI'))legacyStatus('Wi-Fi scan requested')}
async function saveLegacyWifi(){const ssid=$('#wifiSsid').value.trim()||$('#wifiSelect').value;const password=$('#wifiPassword').value;if(!ssid){toast('Enter or select a Wi-Fi network');return}if(await sendLegacyCommand('WIFI:'+ssid+','+password))legacyStatus('Wi-Fi configuration sent to the watch')}
async function saveLegacyAutoSleep(){const seconds=$('#autoSleepSelect').value;if(await sendLegacyCommand('AUTO_SLEEP:'+seconds))legacyStatus('Auto-sleep setting sent')}

function addFromSidebar(type){showView('editor');if(type==='image')$('#imageInput').click();else addObject(type)}
function bindEvents(){if(!$('#fontInput')){const fontInput=document.createElement('input');fontInput.type='file';fontInput.id='fontInput';fontInput.accept='.ttf,.otf,.woff,.woff2,font/ttf,font/otf,font/woff,font/woff2';fontInput.hidden=true;fontInput.addEventListener('change',event=>addFont(event.target.files?.[0]));document.body.append(fontInput)}$$('[data-nav]').forEach(b=>b.onclick=()=>showView(b.dataset.nav));$('#connectBtn').onclick=connectBLE;$('#syncTimeBtn').onclick=syncLegacyTime;$('#syncWeatherBtn').onclick=syncLegacyWeather;$('#sleepWatchBtn').onclick=sleepLegacyWatch;$('#sendLocationBtn').onclick=sendPhoneLocation;$('#scanWifiBtn').onclick=scanLegacyWifi;$('#saveWifiBtn').onclick=saveLegacyWifi;$('#saveAutoSleepBtn').onclick=saveLegacyAutoSleep;$('#wifiSelect').onchange=e=>{$('#wifiSsid').value=e.target.value};$('#addText').onclick=()=>addFromSidebar('text');$('#addDigital').onclick=()=>addFromSidebar('digital-clock');$('#addWeather').onclick=()=>addFromSidebar('weather');$('#addDate').onclick=()=>addFromSidebar('date');$('#addImage').onclick=()=>addFromSidebar('image');$('#imageInput').onchange=e=>addImage(e.target.files[0]);$('#addShape').onclick=()=>addFromSidebar('shape');$('#quickAddBtn').onclick=()=>{const type=$('#quickAddSelect').value;if(type==='image')$('#imageInput').click();else addObject(type)};$('#addAnalog').onclick=()=>addFromSidebar('analog-clock');$('#saveBtn').onclick=persistDesign;$('#exportBtn').onclick=exportJSON;$('#importBtn').onclick=()=>$('#jsonInput').click();$('#jsonInput').onchange=e=>e.target.files[0]&&importJSON(e.target.files[0]);$('#designName').oninput=e=>{state.design.name=e.target.value;saveDraft();$('#canvasName').textContent=state.design.name};$('#bgColor').oninput=e=>{state.design.canvas.backgroundColor=e.target.value;saveDraft();renderCanvas()};$('#undoZoom').onclick=()=>{state.zoom=Math.max(.7,state.zoom-.1);$('#watchCanvas').style.transform='scale('+state.zoom+')'};$('#redoZoom').onclick=()=>{state.zoom=Math.min(1.3,state.zoom+.1);$('#watchCanvas').style.transform='scale('+state.zoom+')'};$('#transferBtn').onclick=uploadCurrentDesign;$('#newDesign').onclick=()=>{if(confirm('Start a new design? Your saved designs will remain available.')){state.design=blankDesign();state.selected=null;state.history=[];state.future=[];state.lastSnapshot=historySnapshot();showView('editor')}};$('#deviceSettings').onclick=openDeviceProfileDialog;$('#langBtn').onclick=toggleLanguage;$('#undoBtn').onclick=undoDesign;$('#redoBtn').onclick=redoDesign;document.addEventListener('keydown',e=>{if(e.target?.matches?.('input,textarea,select,[contenteditable="true"]'))return;if((e.ctrlKey||e.metaKey)&&e.key.toLowerCase()==='z'){e.preventDefault();e.shiftKey?redoDesign():undoDesign()}else if((e.ctrlKey||e.metaKey)&&e.key.toLowerCase()==='y'){e.preventDefault();redoDesign()}});$('#themeLight').onclick=()=>setTheme('light');$('#themeDark').onclick=()=>setTheme('dark');$('#themeSystem').onclick=()=>setTheme('system');$('#languageSelect').onchange=e=>setLanguage(e.target.value);$('#autoSaveToggle').onchange=e=>{localStorage.setItem(AUTOSAVE_KEY,String(e.target.checked));if(e.target.checked&&state.design)saveDraft();toast(e.target.checked?'Automatic draft saving enabled':'Automatic draft saving disabled')};const bgQuick=$('#bgQuick');if(bgQuick)bgQuick.oninput=e=>{$('#bgColor').value=e.target.value;state.design.canvas.backgroundColor=e.target.value;renderCanvas();saveDraft()};$('#deleteAll').onclick=()=>{if(confirm('Delete all saved designs from this browser?')){localStorage.removeItem(STORAGE_KEY);renderLibrary()}};$('#deviceProfileForm').addEventListener('submit',e=>{e.preventDefault();applyDeviceProfile()});$('#deviceProfileClose').onclick=()=>$('#deviceProfileDialog').close();$('#deviceProfileCancel').onclick=()=>$('#deviceProfileDialog').close();$('#deviceProfileApply').onclick=applyDeviceProfile;$('#deviceProfileReset').onclick=resetDeviceProfileFields;$('#profileExportBtn').onclick=exportDeviceProfile;$('#profileImportBtn').onclick=()=>$('#profileImportInput').click();$('#profileImportInput').onchange=e=>importDeviceProfile(e.target.files[0]);$('#profilePresetSelect').onchange=e=>{const selected=getSavedProfiles().find(profile=>profile.id===e.target.value);if(selected){state.profile=WFSDeviceProfile.clone(selected);fillProfileForm(state.profile);updateProfileCompatibilityHint()}};['profileName','profileWidth','profileHeight','profileShape','profileRotation','profileColorFormat','profileSafeTop','profileSafeRight','profileSafeBottom','profileSafeLeft'].forEach(id=>$('#'+id).addEventListener('input',updateProfileCompatibilityHint));}
async function init(){applyTheme(localStorage.getItem(THEME_KEY)||'system');state.language=localStorage.getItem(LANG_KEY)||'en';let draft=null;try{const candidate=JSON.parse(localStorage.getItem(DRAFT_KEY)||'null');if(candidate&&typeof candidate==='object'&&!Array.isArray(candidate)&&typeof candidate.name==='string'&&candidate.canvas&&typeof candidate.canvas==='object'&&Array.isArray(candidate.objects))draft=candidate;else if(candidate!==null)console.warn('Ignoring malformed saved draft')}catch{console.warn('Ignoring unreadable saved draft')}await loadAssets();await loadFonts();state.design=normalizeDesignOpacity(draft||fromTemplate(templates[0]));state.selected=state.design.objects[0]?.id||null;state.history=[];state.future=[];state.lastSnapshot=historySnapshot();document.body.dataset.view='editor';$('#designName').value=state.design.name;$('#bgColor').value=state.design.canvas.backgroundColor;bindEvents();render();renderSettings();applyLanguage(state.language);validateAgainstSchema();if(!draft)saveDraft();if(window.matchMedia)matchMedia('(prefers-color-scheme: light)').addEventListener?.('change',()=>{if((localStorage.getItem(THEME_KEY)||'system')==='system')applyTheme('system')});window.dispatchEvent(new CustomEvent('wfs:ready'))}
document.addEventListener('DOMContentLoaded',init);
