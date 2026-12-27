/* Sugarat local photo manager. All network mutations follow an explicit user action. */
(() => {
  'use strict';
  const copy = {
    en: {
      language:'Language',headline:'Carry what you love',subtitle:'Your next cover starts with a photo',showing:'Now on your badge',stored:'Saved on your badge',gallery:'My photos',manage:'Manage',add:'＋ Upload photo',offline:'Photos stay on your badge · Works offline',cropTitle:'Adjust cover',steps:'Choose photo　 ›　 Adjust　 ›　 Upload',circle:'The circle shows what your badge displays. Drag to move.',smaller:'Less',larger:'More',rotate:'Rotate 90°',reset:'Reset crop',preview:'Round screen preview',upload:'Upload to badge',afterUpload:'The badge will show this cover after upload.',show:'Set as cover',delete:'Delete photo',confirmDelete:'Tap again to delete',close:'Close',done:'Done',photo:'Photo',current:'Current cover',uploading:'Uploading…',saved:'Uploaded. Your badge is showing the new cover.',empty:'Your gallery is empty. Upload your first photo.',network:'Connection lost. Keep this page open, reconnect to the badge Wi-Fi and retry.',token:'Open the page QR code shown on your badge.',decode:'This photo cannot be opened. Try a JPEG or PNG.',tooLarge:'Photo is too large. Try another image.',picker:'This Wi-Fi sign-in window cannot open photos. Open http://192.168.4.1 in your browser, or scan the page QR code on your badge.',storage:'Badge storage is unavailable, so photos cannot be added. Restart the badge and reopen this page.',shellTitle:'Open in your phone browser',shellBody:'This Wi-Fi sign-in window has limited permissions. You may be unable to access your photo library here.',shellConnection:'Keep your phone connected to the badge Wi-Fi and open this address in your phone’s browser.',shellCopy:'Copy address',shellContinue:'Continue in this window',shellAddress:'Badge web address',shellQR:'You can also scan the page QR code on your badge with your phone’s camera.',copied:'Address copied. Open your browser and paste it into the address bar.',copyFailed:'Copy is unavailable in this window. Enter the address above in your browser.',shellSteps:['Close this window. If your phone says there’s no internet, choose to stay connected to the badge Wi-Fi. If it disconnects, rejoin in Wi-Fi settings.','Open your phone’s browser and type or paste the address into the address bar.'],errors:['','Invalid request. Try again.','Choose the photo and crop it again.','Gallery is full. Delete a photo first.','Could not save. Keep the original and retry.','Settings could not be saved. Restart and retry.','Choose another cover before deleting this photo.','Connection timed out. Retry.','Cancelled. Your cover is unchanged.','Session expired. Scan the page QR again.','Wireless unavailable. Restart the badge.','Not enough memory. Close sharing and retry.','Photo is damaged. Upload it again.','Save unconfirmed. Check your gallery before retrying.']
    },
    zh: {
      language:'语言',headline:'把喜欢，带在身上',subtitle:'上传照片，成为你的下一张封面',showing:'设备正在展示',stored:'已保存在徽章中',gallery:'我的图片',manage:'管理',add:'＋ 上传图片',offline:'图片保存在徽章中 · 断网也能展示',cropTitle:'调整封面',steps:'选择照片　 ›　 调整构图　 ›　 上传',circle:'圆圈内就是徽章展示的内容，可以拖动调整',smaller:'缩小',larger:'放大',rotate:'旋转 90°',reset:'重置构图',preview:'圆屏预览',upload:'上传到徽章',afterUpload:'上传后，徽章会自动展示这张封面。',show:'设为封面',delete:'删除图片',confirmDelete:'再点一次确认删除',close:'关闭',done:'完成',photo:'图片',current:'当前封面',uploading:'正在上传…',saved:'上传成功。徽章已切换到新封面。',empty:'相册中还没有图片，上传第一张照片吧',network:'连接已断开，请保留此页面，重新连接徽章 Wi-Fi 后重试',token:'请扫描徽章显示的页面二维码进入',decode:'无法打开这张图片，请尝试 JPEG 或 PNG',tooLarge:'图片过大，请换一张图片',picker:'连接 Wi-Fi 后弹出的窗口无法选择图片。请在手机浏览器打开 http://192.168.4.1，或扫描徽章上的页面二维码',storage:'徽章存储不可用，暂时无法添加图片。请重启徽章后重新打开此页面',shellTitle:'在手机浏览器中打开',shellBody:'这是连接徽章 Wi-Fi 后自动弹出的窗口，浏览器功能和权限受限，可能无法访问相册。',shellConnection:'请保持连接徽章 Wi-Fi，再用手机浏览器打开下面的 IP 地址。',shellCopy:'复制地址',shellContinue:'继续在当前窗口使用',shellAddress:'徽章网页地址',shellQR:'也可用手机相机扫描徽章屏幕上的页面二维码。',copied:'地址已复制，请打开浏览器并粘贴到地址栏。',copyFailed:'当前窗口无法复制，请在浏览器地址栏输入上方地址。',shellSteps:['关闭此弹窗。如果手机提示无互联网，请选择继续使用此 Wi-Fi。若已断开，请到 Wi-Fi 设置重新连接徽章热点。','打开手机浏览器，在地址栏输入或粘贴上方地址。'],errors:['','请求无效，请重试','图片无法读取，请重新裁剪上传','相册已满，请先删除一张图片','保存失败，原图片已保留，请重试','设置保存失败，请重启后重试','请先更换当前封面，再删除这张图片','连接超时，请重试','已取消，当前封面保持不变','管理会话已失效，请重新扫描页面二维码','无线连接不可用，请重启设备','内存不足，请退出传图后重试','图片已损坏，请重新上传','未确认是否保存，请先检查相册再重试']
    }
  };
  const $ = id => document.getElementById(id);
  // Wi-Fi sign-in windows: iOS opens the page in a web view without the Safari token, older Android in a system WebView (wv).
  const shell = /iPhone|iPad|iPod/.test(navigator.userAgent)&&!/Safari\//.test(navigator.userAgent)?'ios':/Android/.test(navigator.userAgent)&&/; wv\)/.test(navigator.userAgent)?'android':'';
  const state = { locale:'en',token:location.hash.slice(1),library:null,urls:new Map(),busy:false,manage:false,detail:null,image:null,zoom:1,angle:0,x:0,y:0,drag:null,failure:'',armed:0 };
  const t = key => copy[state.locale][key];
  const say = text => { $('notice').textContent=text; $('notice').hidden=!text; };
  const dialogSay = text => { $('dialog-note').textContent=text; $('dialog-note').hidden=!text; };
  // The deletion step lives in the dialog: iOS Wi-Fi sign-in windows answer confirm() with false without showing it.
  const disarm = () => { clearTimeout(state.armed);state.armed=0;$('delete-photo').classList.remove('danger');$('delete-photo').textContent=t('delete'); };
  function localize() {
    document.documentElement.lang=state.locale;
    document.querySelectorAll('[data-copy]').forEach(node => { node.textContent=t(node.dataset.copy); });
    $('language').value=state.locale;$('language').setAttribute('aria-label',t('language'));
    $('back').setAttribute('aria-label',state.locale==='zh'?'返回相册':'Back to gallery');
    $('zoom').setAttribute('aria-label',state.locale==='zh'?'缩放图片':'Zoom photo');
    $('photos').setAttribute('aria-label',t('gallery'));$('canvas').setAttribute('aria-label',t('preview'));
    $('manage').textContent=t(state.manage?'done':'manage');
    $('upload').textContent=t(state.busy?'uploading':'upload');
    if(state.failure)$('upload-note').textContent=state.failure;
    if(shell){
      $('shell-url').setAttribute('aria-label',t('shellAddress'));
      $('shell-steps').replaceChildren(...t('shellSteps').map(text=>{const item=document.createElement('li');item.textContent=text;return item;}));
    }
  }
  async function api(path, options={}) {
    const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),20000);
    try {
      const response=await fetch(path,{...options,headers:{...options.headers,'X-Cover-Token':state.token},signal:controller.signal,cache:'no-store'});
      if(!response.ok){let error=1;try{error=(await response.json()).error;}catch(cause){console.warn('Invalid device error response',cause);}throw Error(t('errors')[error]||t('network'));}
      return response;
    } catch(error) { if(error instanceof TypeError||error.name==='AbortError')throw Error(t('network'));throw error; }
    finally {clearTimeout(timeout);}
  }
  async function imageURL(id) {
    if(state.urls.has(id))return state.urls.get(id);
    const response=await api('/api/image/'+id),url=URL.createObjectURL(await response.blob());state.urls.set(id,url);return url;
  }
  async function refresh() {
    const response=await api('/api/state');state.library=await response.json();
    state.locale=state.library.locale==='zh'?'zh':'en';localize();
    $('badge').textContent=state.library.badge;$('count').textContent=state.library.photos.length+' / '+state.library.limit;
    $('current').hidden=!state.library.current;$('choose').disabled=!state.library.writable||state.busy;
    const grid=$('photos');grid.replaceChildren();
    for(const [index,photo] of state.library.photos.entries()) {
      const button=document.createElement('button');button.className='tile';button.type='button';
      const img=document.createElement('img');img.alt=t('photo')+' '+(index+1);img.src=await imageURL(photo.id);button.append(img);
      if(photo.id===state.library.current){const tag=document.createElement('span');tag.className='tag';tag.textContent=t('current');button.append(tag);$('current-image').src=img.src;$('current-image').alt=img.alt;$('current-name').textContent=img.alt;}
      const caption=document.createElement('span');caption.className='caption';caption.textContent=img.alt;button.append(caption);
      button.onclick=()=>openPhoto(photo,index);grid.append(button);
    }
    if(!state.library.photos.length){const empty=document.createElement('p');empty.className='empty';empty.textContent=t('empty');grid.append(empty);}
    if(!state.library.writable)say(t('storage'));else if(state.library.error)say(t('errors')[state.library.error]||t('network'));
  }
  async function openPhoto(photo,index) {
    state.detail=photo;$('detail-image').src=await imageURL(photo.id);$('detail-image').alt=t('photo')+' '+(index+1);$('detail-name').textContent=$('detail-image').alt;
    $('delete-photo').disabled=photo.id===state.library.current||!state.library.writable;
    $('show-photo').disabled=photo.id===state.library.current||!state.library.writable;
    $('delete-photo').hidden=!state.manage;$('show-photo').hidden=state.manage;
    disarm();dialogSay(state.manage&&photo.id===state.library.current?t('errors')[6]:'');
    $('photo-dialog').showModal();
  }
  function clampCrop() {
    if(!state.image)return;
    const rotated=state.angle%180!==0,w=rotated?state.image.height:state.image.width,h=rotated?state.image.width:state.image.height;
    const scale=Math.max(360/w,360/h)*state.zoom;
    state.x=Math.max(-(w*scale-360)/2,Math.min((w*scale-360)/2,state.x));
    state.y=Math.max(-(h*scale-360)/2,Math.min((h*scale-360)/2,state.y));
    const ctx=$('canvas').getContext('2d');ctx.save();ctx.clearRect(0,0,360,360);ctx.translate(180+state.x,180+state.y);ctx.rotate(state.angle*Math.PI/180);ctx.scale(scale,scale);ctx.drawImage(state.image,-state.image.width/2,-state.image.height/2);ctx.restore();
  }
  function resetCrop(){state.zoom=1;state.angle=0;state.x=0;state.y=0;$('zoom').value=1;clampCrop();}
  async function choose(file) {
    if(!file)return;if(file.size>30*1024*1024){say(t('tooLarge'));return;}
    let image,url;
    try {url=URL.createObjectURL(file);image=new Image();image.src=url;await image.decode();if(!image.width||image.width*image.height>50000000)throw Error('dimensions');}
    catch(error){say(t('decode'));return;}
    finally {if(url)URL.revokeObjectURL(url);}
    state.image=image;resetCrop();$('library').hidden=true;$('crop-page').hidden=false;window.scrollTo(0,0);
  }
  async function action(operation) {
    if(state.busy)return;state.busy=true;state.failure='';localize();$('upload').disabled=true;$('choose').disabled=true;$('language').disabled=true;
    const dialog=$('photo-dialog'),dialogButtons=[$('show-photo'),$('delete-photo'),$('close-dialog')],enabled=dialogButtons.map(button=>!button.disabled);
    dialogButtons.forEach(button=>{button.disabled=true;});
    try {await operation();}
    catch(error){if(dialog.open)dialogSay(error.message);else{state.failure=error.message;say(error.message);$('upload-note').textContent=error.message;}}
    finally {state.busy=false;localize();$('upload').disabled=false;$('choose').disabled=!state.library?.writable;$('language').disabled=false;dialogButtons.forEach((button,index)=>{button.disabled=!enabled[index];});}
  }
  // Android's Wi-Fi sign-in window shows no picker: nothing happens, or the input reports cancel at once.
  // An opened picker hides or blurs the page first, which clears the pending instruction.
  let pickerCheck=0,pickerAt=0;
  const pickerOpened=()=>{clearTimeout(pickerCheck);pickerCheck=0;};
  const pickerMissing=()=>{pickerOpened();say(t('picker'));};
  ['blur','pagehide'].forEach(type=>window.addEventListener(type,pickerOpened));
  document.addEventListener('visibilitychange',()=>{if(document.hidden)pickerOpened();});
  $('file').addEventListener('cancel',()=>{if(pickerCheck&&Date.now()-pickerAt<500)pickerMissing();else pickerOpened();});
  $('choose').onclick=()=>{
    if(state.busy)return;
    if(/Android/i.test(navigator.userAgent)){pickerOpened();pickerAt=Date.now();pickerCheck=setTimeout(pickerMissing,1500);}
    $('file').click();
  };
  $('file').onchange=()=>{pickerOpened();choose($('file').files[0]);$('file').value='';};
  $('back').onclick=()=>{if(!state.busy){$('library').hidden=false;$('crop-page').hidden=true;state.image=null;}};
  $('zoom').oninput=()=>{state.zoom=Number($('zoom').value);clampCrop();};
  $('rotate').onclick=()=>{if(!state.busy){state.angle=(state.angle+90)%360;state.x=state.y=0;clampCrop();}};
  $('reset').onclick=()=>{if(!state.busy)resetCrop();};
  $('crop').onpointerdown=event=>{if(state.busy)return;state.drag={x:event.clientX,y:event.clientY,ox:state.x,oy:state.y};$('crop').setPointerCapture(event.pointerId);};
  $('crop').onpointermove=event=>{if(!state.drag)return;const scale=360/$('crop').getBoundingClientRect().width;state.x=state.drag.ox+(event.clientX-state.drag.x)*scale;state.y=state.drag.oy+(event.clientY-state.drag.y)*scale;clampCrop();};
  $('crop').onpointerup=$('crop').onpointercancel=()=>{state.drag=null;};
  $('upload').onclick=()=>action(async()=>{
    if(!state.image)return;
    const blob=await new Promise(resolve=>$('canvas').toBlob(resolve,'image/jpeg',.88));
    if(!blob||blob.size>state.library.maxBytes)throw Error(t('tooLarge'));
    await api('/api/photos',{method:'POST',headers:{'Content-Type':'image/jpeg'},body:blob});
    state.token='';state.image=null;$('crop-page').hidden=true;$('upload-complete').hidden=false;window.scrollTo(0,0);
  });
  $('show-photo').onclick=()=>action(async()=>{await api('/api/current/'+state.detail.id,{method:'PUT'});$('photo-dialog').close();await refresh();say('');});
  $('delete-photo').onclick=()=>{
    if(state.busy)return;
    if(!state.armed){$('delete-photo').classList.add('danger');$('delete-photo').textContent=t('confirmDelete');dialogSay('');state.armed=setTimeout(disarm,4000);return;}
    disarm();action(async()=>{await api('/api/image/'+state.detail.id,{method:'DELETE'});const url=state.urls.get(state.detail.id);if(url)URL.revokeObjectURL(url);state.urls.delete(state.detail.id);$('photo-dialog').close();await refresh();});
  };
  $('close-dialog').onclick=()=>{if(!state.busy)$('photo-dialog').close();};
  $('photo-dialog').addEventListener('close',disarm);
  $('photo-dialog').addEventListener('cancel',event=>{if(state.busy)event.preventDefault();});
  // iOS ignores user-scalable=no; cancelling its pinch gesture keeps the page at its layout scale.
  ['gesturestart','gesturechange'].forEach(type=>document.addEventListener(type,event=>event.preventDefault(),{passive:false}));
  $('photo-dialog').onclick=event=>{if(event.target===$('photo-dialog')&&!state.busy)$('photo-dialog').close();};
  $('manage').onclick=()=>{state.manage=!state.manage;localize();};
  $('language').onchange=()=>{const selected=$('language').value;action(async()=>{await api('/api/language/'+selected,{method:'PUT'});await refresh();});};
  window.addEventListener('pagehide',()=>{for(const url of state.urls.values())URL.revokeObjectURL(url);state.urls.clear();});
  window.addEventListener('online',()=>{if(state.token&&!state.busy)refresh().catch(error=>say(error.message));});
  const shellSay = text => { $('shell-status').textContent=text; $('shell-status').hidden=!text; };
  $('shell-copy').onclick=()=>{
    // navigator.clipboard needs a secure context, which http://192.168.4.1 is not.
    const field=$('shell-url');field.focus();field.select();field.setSelectionRange(0,field.value.length);
    let copied=false;try{copied=document.execCommand('copy');}catch(error){console.warn('Copy command rejected',error);}
    if(copied)$('shell-copy').focus();
    shellSay(t(copied?'copied':'copyFailed'));
  };
  $('shell-continue').onclick=()=>{$('shell-mask').close();$('shell-mask').hidden=true;document.body.style.overflow='';};
  $('shell-mask').addEventListener('cancel',event=>{event.preventDefault();$('shell-continue').click();});
  if(shell){$('shell-url').value=location.origin;$('shell-mask').hidden=false;$('shell-mask').showModal();document.body.style.overflow='hidden';}
  $('choose').disabled=true;localize();if(/^[a-f0-9]{32}$/.test(state.token))refresh().catch(error=>say(error.message));else{say(t('token'));$('choose').disabled=true;}
})();
