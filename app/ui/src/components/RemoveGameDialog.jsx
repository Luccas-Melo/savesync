import {useEffect,useId,useRef,useState} from 'react';
import {createPortal} from 'react-dom';
import Icon from './Icon';
import './GameActions.css';
export default function RemoveGameDialog({game,onClose,onConfirm,disabled=false}) {
 const ref=useRef(null),title=useId(),description=useId(),[pending,setPending]=useState(false),[error,setError]=useState('');
 useEffect(()=>{const dialog=ref.current;dialog.showModal();return()=>dialog.close();},[]);
 const cancel=()=>{if(!pending)onClose();};
 return createPortal(<dialog ref={ref} className="remove-game-dialog" aria-labelledby={title} aria-describedby={description} onCancel={e=>{e.preventDefault();cancel();}} onKeyDown={e=>e.stopPropagation()} onClick={e=>{e.stopPropagation();if(e.target===ref.current){const r=ref.current.getBoundingClientRect();if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)cancel();}}}>
  <div className="sheet-head"><span className="remove-symbol"><Icon name="trash" size={24}/></span><div><h2 id={title}>Remover do SaveSync?</h2><p>{game.name}</p></div></div>
  <div className="remove-dialog-body" id={description}><p>O jogo deixará de aparecer na biblioteca e de ser monitorado.</p><p>Seus saves neste PC, backups na nuvem e cópias de recuperação serão mantidos.</p>{error&&<p role="alert">{error}</p>}</div>
  <div className="sheet-foot"><button autoFocus className="btn ghost" disabled={pending} onClick={cancel}>Manter jogo</button><button className="btn remove-game-button" disabled={disabled||pending} onClick={async()=>{if(pending)return;setPending(true);try{const ok=await onConfirm(game);if(ok!==false)onClose();}catch{setError('Não foi possível remover. Tente novamente.');}finally{setPending(false);}}}><Icon name={pending?'spinner':'trash'} size={18}/>{pending?'Removendo…':'Remover jogo'}</button></div>
 </dialog>,document.body);
}
