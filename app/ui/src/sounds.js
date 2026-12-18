import {call} from './lib';
export function playSound(kind){if(kind==='silent')return;call({cmd:'play-sound',kind},{timeoutMs:3000}).catch(()=>{});}
