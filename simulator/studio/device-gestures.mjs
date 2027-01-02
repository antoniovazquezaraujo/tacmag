// Device shell gestures. No DOM or wall clock here, making all timing testable.
export const GESTURES={gap:260,edgeWindow:150,backHold:400,powerHold:1300,maxReplayTap:550};
const same=(a,b)=>a.x===b.x&&a.y===b.y;
export function meshGeometry(cells){
  const xs=cells.map(c=>c.x),ys=cells.map(c=>c.y);
  const minX=Math.min(...xs),maxX=Math.max(...xs),minY=Math.min(...ys),maxY=Math.max(...ys);
  const master=cells.find(c=>c.master);
  const wide=maxX-minX>=2&&cells.some(c=>c.x>minX&&c.x<maxX);
  return {minX,maxX,minY,maxY,master,wide,region:p=>!wide?"single":p.x===minX?"left":p.x===maxX?"right":"center"};
}
export function createGestures({geometry,getMode,emit}){
  const held=new Map();
  let series=[],deadline=null,chord=null;
  function reset(){
    for(const h of held.values())if(h.sent)emit({type:"app-touch",p:h.p,down:false});
    held.clear();series=[];deadline=null;chord=null;
  }
  function send(h,down){emit({type:"app-touch",p:h.p,down});h.sent=down;}
  function deliver(h,now){
    if(getMode()!=="app")return;
    if(h.end!=null){emit({type:"app-replay",p:h.p,taps:[{start:0,duration:Math.min(h.end-h.start,GESTURES.maxReplayTap)}]});}
    else if(!h.sent)send(h,true);
  }
  function flush(now){
    if(!series.length)return;
    const clicks=series;series=[];deadline=null;
    const mode=getMode();
    if(clicks.length===3){emit({type:"back"});return;}
    if(mode==="menu"){
      emit({type:clicks.length===2?"enter":"next"});return;
    }
    if(mode==="app"){
      emit({type:"app-replay",p:clicks[0].p,taps:clicks.map(c=>({start:c.start-clicks[0].start,duration:Math.min(c.end-c.start,GESTURES.maxReplayTap)}))});
    }
  }
  function advance(now){
    for(const h of held.values()){
      if(h.master&&!h.consumed&&!chord&&now-h.start>=GESTURES.powerHold){
        h.consumed=true;series=[];deadline=null;
        if(h.sent)send(h,false);
        emit({type:"power"});return;
      }
    }
    if(chord&&!chord.consumed&&now-chord.start>=GESTURES.backHold){
      chord.consumed=true;
      for(const h of chord.members)h.consumed=true;
      emit({type:"back"});return;
    }
    if(deadline!==null&&now>=deadline&&!([...held.values()].some(h=>h.single&&!h.consumed)))flush(now);
    if(chord)return;
    for(const h of held.values()){
      if(h.consumed||h.sent||h.single||h.master||getMode()!=="app")continue;
      if(now-h.start>=GESTURES.edgeWindow)deliver(h,now);
    }
  }
  function press(pointer,p,now){
    advance(now);if(held.has(pointer))return;
    if([...held.values()].some(h=>same(h.p,p)))return;
    const mode=getMode(),region=geometry.region(p),master=same(p,geometry.master);
    const h={p,start:now,region,master,single:!geometry.wide&&master,sent:false,consumed:false,end:null};
    held.set(pointer,h);
    if(mode==="off")return;
    if(geometry.wide&&["left","right"].includes(region)&&!chord){
      const other=[...held.values()].find(q=>q!==h&&!q.sent&&!q.consumed&&q.region!==region&&["left","right"].includes(q.region)&&now-q.start<=GESTURES.edgeWindow);
      if(other){chord={members:[other,h],start:now,consumed:false};return;}
    }
    if(mode==="app"&&!h.single&&!master&&(!geometry.wide||region==="center"))send(h,true);
  }
  function release(pointer,now){
    advance(now);const h=held.get(pointer);if(!h)return;held.delete(pointer);h.end=now;
    if(chord?.members.includes(h)){
      const current=chord;chord=null;
      for(const q of current.members){
        if(current.consumed){q.consumed=true;continue;}
        if(getMode()==="app")deliver(q,now);
        else q.consumed=true; // unfinished chord navigates nowhere
      }
      return;
    }
    if(h.consumed)return;
    const mode=getMode();
    if(mode==="off")return;
    if(h.single){
      if(now-h.start>=GESTURES.maxReplayTap){series=[];deadline=null;return;}
      series.push(h);deadline=now+GESTURES.gap;
      if(series.length===3)flush(now);
      return;
    }
    if(mode==="menu"){
      if(!geometry.wide&&!h.master)return;
      if(now-h.start<GESTURES.powerHold)emit({type:h.region==="left"?"previous":h.region==="right"?"next":"enter"});
      return;
    }
    if(mode==="app"){
      if(h.sent)send(h,false);else deliver(h,now);
    }
  }
  function move(pointer,p,now){
    const h=held.get(pointer);
    if(!h||same(h.p,p)||h.consumed||chord?.members.includes(h))return;
    if(getMode()!=="app"){cancel(pointer);return;}
    if(h.single||[...held.values()].some(q=>q!==h&&same(q.p,p)))return;
    // A continuous slide is an application gesture, not a simultaneous
    // press at both edges. Preserve the overlap used by the Lua mixer.
    if(!h.sent)send(h,true);
    emit({type:"app-touch",p,down:true});
    send(h,false);
    h.p=p;h.region=geometry.region(p);h.start=now;h.master=false;h.sent=true;
  }
  function cancel(pointer){
    const h=held.get(pointer);if(!h)return;
    if(chord?.members.includes(h)){for(const q of chord.members)q.consumed=true;chord=null;}
    if(h.sent)send(h,false);
    held.delete(pointer);series=[];deadline=null;
  }
  return {press,release,move,advance,reset,cancel};
}
