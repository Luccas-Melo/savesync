import {useCallback,useState} from 'react';
import GameCard from './GameCard';
import GameContextMenu from './GameContextMenu';
import RemoveGameDialog from './RemoveGameDialog';
export default function GameGrid({games,onOpen,onAction,onRemove,onToggleAuto,activeSync,operationBusy}) {
 const [menu,setMenu]=useState(null),[removing,setRemoving]=useState(null),closeMenu=useCallback(()=>setMenu(null),[]);
 const current=menu&&games.find(g=>g.id===menu.id);
 return <><div className="grid" aria-label="Biblioteca de jogos">{games.map(game=><GameCard key={game.id} game={game} onOpen={onOpen} onAction={onAction} busy={activeSync===game.id} actionsDisabled={operationBusy} onContextMenu={e=>{e.preventDefault();const r=e.currentTarget.getBoundingClientRect();setMenu({id:game.id,x:e.clientX||r.left+20,y:e.clientY||r.top+20});}}/>)}</div>
 {current&&<GameContextMenu position={menu} game={current} onClose={closeMenu} onOpen={onOpen} onAction={onAction} onToggleAuto={onToggleAuto} onRemove={setRemoving} disabled={operationBusy||activeSync===current.id||current.running}/>}
 {removing&&<RemoveGameDialog game={removing} onClose={()=>setRemoving(null)} onConfirm={onRemove} disabled={operationBusy||activeSync===removing.id||removing.running}/>}
 </>;
}
