import {call} from './lib';
const successful=new Map(),pending=new Map(),queue=[];let active=0;
function pump(){while(active<3&&queue.length){const task=queue.shift();active++;Promise.resolve().then(task.run).then(task.resolve,task.reject).finally(()=>{active--;pump();});}}
function slot(run){return new Promise((resolve,reject)=>{queue.push({run,resolve,reject});pump();});}
export function gameIconKey(game){return [game?.id,game?.steamId,game?.exe,game?.path].join('|');}
export function loadGameIcon(game){const key=gameIconKey(game);if(successful.has(key))return Promise.resolve(successful.get(key));if(pending.has(key))return pending.get(key);
 const promise=(async()=>{for(let attempt=0;attempt<3;attempt++){try{const reply=await slot(()=>call({cmd:'game-icon',id:game.id},{timeoutMs:18000}));if(reply?.ok&&reply.image?.startsWith('data:image/png;base64,')){successful.set(key,reply.image);return reply.image;}}catch{/* Transient bridge or network failure: retry outside the active slot. */}if(attempt<2)await new Promise(resolve=>setTimeout(resolve,1500*(attempt+1)));}return null;})().finally(()=>pending.delete(key));pending.set(key,promise);return promise;
}
