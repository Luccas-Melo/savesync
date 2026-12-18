import {useEffect,useRef,useState} from 'react';
import {gameIconKey,loadGameIcon} from '../icon-loader';
import Icon from './Icon';
export default function GameExecutableIcon({game}){
 const ref=useRef(null),[visible,setVisible]=useState(false),[retry,setRetry]=useState(0),[state,setState]=useState(null),key=gameIconKey(game);
 useEffect(()=>{if(!ref.current)return;if(!window.IntersectionObserver){setVisible(true);return;}const observer=new IntersectionObserver(entries=>{if(entries.some(entry=>entry.isIntersecting)){setVisible(true);observer.disconnect();}},{rootMargin:'120px'});observer.observe(ref.current);return()=>observer.disconnect();},[]);
 useEffect(()=>{if(!visible||!game?.id)return;let alive=true;loadGameIcon(game).then(image=>{if(alive)setState({key,image});});return()=>{alive=false;};},[visible,key,retry]);
 useEffect(()=>{const again=()=>setRetry(n=>n+1);window.addEventListener('online',again);window.addEventListener('focus',again);return()=>{window.removeEventListener('online',again);window.removeEventListener('focus',again);};},[]);
 return <span ref={ref} className="history-game-icon" aria-busy={visible&&state?.key!==key}>{state?.key===key&&state.image?<img className="executable-icon" src={state.image} alt="" draggable="false"/>:<span className={'executable-icon-fallback'+(visible&&state?.key!==key?' icon-pending':'')}><Icon name="gamepad" size={26}/></span>}</span>;
}
