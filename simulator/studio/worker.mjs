import {makeEngine} from "./engine.mjs?v=presence-01";
const enginePromise=makeEngine({locateFile: file=>new URL("./runtime/"+file+"?v=presence-01",import.meta.url).href});
let running=false,epoch=0,last=performance.now(),engine;
function publish(){postMessage({type:"snapshot",epoch,...engine.snapshot()});}
enginePromise.then(e=>{engine=e;postMessage({type:"ready"});}).catch(e=>postMessage({type:"fatal",error:e.message}));
self.onmessage=async({data:m})=>{
  try{
    await enginePromise;
    if(m.type==="run"){
      epoch=m.epoch;running=false;
      const bytes=engine.run(m.cells,m.app);
      running=true;last=performance.now();
      postMessage({type:"running",epoch,bytes},[bytes.buffer]); publish();
    }else if(m.type==="stop"){
      epoch=m.epoch;running=false;engine.reset();postMessage({type:"stopped",epoch});
    }else if(m.epoch===epoch && running){
      if(m.type==="touch")engine.touch(m.x,m.y,m.down);
      if(m.type==="add")engine.add(m.x,m.y);
      if(m.type==="remove")engine.remove(m.x,m.y);
      publish();
    }
  }catch(e){postMessage({type:"error",epoch:m.epoch,error:e.message});if(m.type==="run")running=false;}
};
setInterval(()=>{
  if(!engine||!running)return;
  const now=performance.now(),dt=Math.max(0,Math.min(100,Math.floor(now-last)));last=now;
  try{engine.step(dt);publish();}catch(e){running=false;postMessage({type:"fatal",epoch,error:e.message});}
},50);
