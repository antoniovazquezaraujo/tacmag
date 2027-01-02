// Fit the existing grid into the available rectangle; the LED cells stay square.
export function fitBoard(width,height,cols,rows,gap=4,padX=18,padY=18){
  const cell=Math.max(0,Math.min((width-padX-(cols-1)*gap)/cols,
                               (height-padY-(rows-1)*gap)/rows));
  return Math.max(0,Math.floor(cell*cols+(cols-1)*gap+padX));
}

// Native fullscreen is optional (e.g. embedded views and mobile Safari).
// The same live board is used for both modes; never clone or restart it.
export function setupFullscreen({panel,viewport,board,button,onChange,releaseTouches}){
  let expanded=false,native=false,pending=false,restore=[];
  const historyKey="tacmagStudioFullscreen",token=String(Date.now())+"-"+Math.random();
  const isFallbackEntry=()=>history.state?.[historyKey]===token;
  function resize(){
    if(!expanded)return;
    const style=getComputedStyle(board),n=name=>parseFloat(style.getPropertyValue(name))||0;
    const cols=Number(board.dataset.cols)||8,rows=Number(board.dataset.rows)||8;
    const padX=n("padding-left")+n("padding-right")+n("border-left-width")+n("border-right-width");
    const padY=n("padding-top")+n("padding-bottom")+n("border-top-width")+n("border-bottom-width");
    const width=fitBoard(viewport.clientWidth,viewport.clientHeight,cols,rows,n("column-gap"),padX,padY);
    board.style.width=width+"px";
  }
  function show(value){
    if(expanded===value)return;
    releaseTouches();expanded=value;
    panel.classList.toggle("is-expanded",value);
    document.body.classList.toggle("studio-expanded",value);
    button.setAttribute("aria-pressed",String(value));
    if(value){
      // Hide other regions from keyboard navigation, including in CSS fallback.
      for(let child=panel;child.parentElement&&child!==document.body;child=child.parentElement)
        for(const sibling of child.parentElement.children)
          if(sibling!==child&&!sibling.inert){restore.push(sibling);sibling.inert=true;}
      onChange(true);resize();viewport.focus({preventScroll:true});
    }else{
      for(const el of restore)el.inert=false;
      restore=[];board.style.removeProperty("width");onChange(false);
      button.focus({preventScroll:true});
    }
  }
  function addHistoryEntry(){
    if(!expanded||isFallbackEntry())return;
    // Install a same-document entry before attempting native fullscreen.
    // Back must dismiss the enlarged view even if a browser treats Back
    // as history navigation rather than as an OS fullscreen exit.
    try{history.pushState({...history.state,[historyKey]:token},"",location.href);}catch{}
  }
  async function close(){
    if(isFallbackEntry()){history.back();return;}
    native=false;show(false);
    if(document.fullscreenElement===panel&&document.exitFullscreen)
      try{await document.exitFullscreen();}catch{}
  }
  async function toggle(){
    if(pending)return;
    if(expanded){await close();return;}
    show(true);addHistoryEntry();
    if(panel.requestFullscreen&&document.fullscreenEnabled!==false){
      pending=true;
      try{
        await panel.requestFullscreen();
        native=document.fullscreenElement===panel;
        if(!expanded&&native){native=false;await document.exitFullscreen();}
      }catch{/* CSS fill is already active. */}
      finally{pending=false;resize();}
    }
  }
  button.addEventListener("click",toggle);
  document.addEventListener("fullscreenchange",()=>{
    if(document.fullscreenElement===panel){
      if(!expanded){native=false;document.exitFullscreen?.().catch(()=>{});return;}
      native=true;resize();
    }else if(native){
      native=false;show(false);
      // The OS may exit fullscreen without a history traversal (Esc or
      // Android Back). Remove the entry only if it is still current.
      setTimeout(()=>{if(!expanded&&isFallbackEntry())history.back();},0);
    }
  });
  window.addEventListener("popstate",()=>{
    if(expanded&&!isFallbackEntry()){
      native=false;show(false);
      if(document.fullscreenElement===panel)
        document.exitFullscreen?.().catch(()=>{});
    }else if(!expanded&&isFallbackEntry())show(true);
  });
  document.addEventListener("keydown",event=>{
    if(event.key==="Escape"&&expanded&&document.fullscreenElement!==panel){
      event.preventDefault();close();
    }
  });
  // No visible close affordance. Double-click/tap the empty margin if
  // a host WebView intercepts Back rather than honoring browser history.
  viewport.addEventListener("dblclick",event=>{if(expanded&&event.target===viewport)close();});
  if(typeof ResizeObserver==="function")new ResizeObserver(resize).observe(viewport);
  window.addEventListener("resize",resize);
  return {resize,isExpanded:()=>expanded};
}
