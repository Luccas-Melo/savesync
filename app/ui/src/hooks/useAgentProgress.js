import {useEffect,useState} from 'react';
import {call} from '../lib';
export default function useAgentProgress(activeHint){
 const [activity,setActivity]=useState(null);
 useEffect(()=>{let alive=true,timer,running=false;
  const poll=async()=>{if(!alive||running)return;clearTimeout(timer);if(document.hidden){timer=setTimeout(poll,10000);return;}running=true;let delay=5000;
   try{const reply=await call({cmd:'sync-progress'},{timeoutMs:2000});if(alive&&reply?.ok){const next={agent:reply.agent,active:reply.active||null,recent:Array.isArray(reply.recent)?reply.recent:[]};setActivity(previous=>JSON.stringify(previous)===JSON.stringify(next)?previous:next);if(next.active)delay=650;}else if(alive)setActivity(null);}
   catch{if(alive)setActivity(null);}finally{running=false;if(alive)timer=setTimeout(poll,delay);}
  };
  const visible=()=>{if(!document.hidden)poll();};document.addEventListener('visibilitychange',visible);poll();
  return()=>{alive=false;clearTimeout(timer);document.removeEventListener('visibilitychange',visible);};
 },[activeHint]);
 return activity;
}
