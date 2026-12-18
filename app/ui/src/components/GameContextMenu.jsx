import {useLayoutEffect,useRef} from 'react';
import {createPortal} from 'react-dom';
import Icon from './Icon';
import {syncAction} from '../library';
import './GameActions.css';
export default function GameContextMenu({position,game,onClose,onOpen,onAction,onToggleAuto,onRemove,disabled}) {
 const ref=useRef(null),action=syncAction(game);
 useLayoutEffect(()=>{const menu=ref.current,previous=document.activeElement;const r=menu.getBoundingClientRect();menu.style.left=Math.max(8,Math.min(position.x,innerWidth-r.width-8))+'px';menu.style.top=Math.max(36,Math.min(position.y,innerHeight-r.height-8))+'px';menu.querySelector('button').focus({preventScroll:true});
 const outside=e=>{if(!menu.contains(e.target))onClose();};const close=()=>onClose();
 document.addEventListener('pointerdown',outside);window.addEventListener('resize',close);window.addEventListener('blur',close);document.addEventListener('scroll',close,true);
 return()=>{document.removeEventListener('pointerdown',outside);window.removeEventListener('resize',close);window.removeEventListener('blur',close);document.removeEventListener('scroll',close,true);if(menu.contains(document.activeElement)&&previous?.isConnected)previous.focus();};
 },[position,onClose]);
 const run=fn=>{onClose();fn();};
 return createPortal(<div ref={ref} className="game-context-menu" role="menu" aria-label={'Ações de '+game.name} onContextMenu={e=>e.preventDefault()} onKeyDown={e=>{const items=[...ref.current.querySelectorAll('button:not(:disabled)')],i=items.indexOf(document.activeElement);if(['ArrowDown','ArrowUp','Home','End'].includes(e.key)){e.preventDefault();items[e.key==='Home'?0:e.key==='End'?items.length-1:(i+(e.key==='ArrowDown'?1:-1)+items.length)%items.length]?.focus();}if(e.key==='Escape'||e.key==='Tab'){if(e.key==='Escape')e.preventDefault();onClose();}}}>
 <button role="menuitem" onClick={()=>run(()=>onOpen(game))}><Icon name="info" size={18}/>Ver detalhes</button>
 <button role="menuitem" disabled={disabled||game.status==='no directory set'} onClick={()=>run(()=>action?.details?onOpen(game):onAction(game,action?.dir))}><Icon name={action?.icon||'refresh'} size={18}/>{action?.details?action.label:'Sincronizar agora'}</button>
 <button role="menuitem" disabled={disabled} onClick={()=>run(()=>onToggleAuto(game,!game.auto))}><Icon name={game.auto?'close':'check'} size={18}/>{game.auto?'Pausar sincronização automática':'Ativar sincronização automática'}</button>
 <div role="separator"/><button role="menuitem" className="context-remove" disabled={disabled} onClick={()=>run(()=>onRemove(game))}><Icon name="trash" size={18}/>Remover do SaveSync</button>
 </div>,document.body);
}

