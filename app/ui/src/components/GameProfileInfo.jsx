import {useEffect,useId,useLayoutEffect,useRef,useState} from 'react';
import './GameActions.css';
import Icon from './Icon';
function plain(value) {
  const textarea = document.createElement('textarea');
  textarea.innerHTML = String(value || '').replace(/<[^>]*>/g, ' ');
  return textarea.value.trim();
}
export default function GameProfileInfo({ game, metadata }) {
  const data = metadata.data;
  const [expanded,setExpanded]=useState(false),[overflow,setOverflow]=useState(false),descriptionRef=useRef(null),descriptionId=useId();
  useEffect(()=>setExpanded(false),[game.id,data?.short_description]);
  useLayoutEffect(()=>{const node=descriptionRef.current;if(!node)return;const measure=()=>setOverflow(node.scrollHeight>parseFloat(getComputedStyle(node).lineHeight)*3+1);measure();const observer=new ResizeObserver(measure);observer.observe(node);return()=>observer.disconnect();},[data?.short_description,metadata.loading,expanded]);
  const facts = [
    ['Desenvolvimento', data?.developers?.join(', ')],
    ['Distribuição', data?.publishers?.join(', ')],
    ['Lançamento', data?.release_date?.date],
    ['Plataforma monitorada', [game.platform, game.system].filter(Boolean).join(' · ')],
  ].filter(([, value]) => value);
  return <section className="game-about" aria-label="Sobre o jogo" aria-busy={metadata.loading}>
    <h3>Sobre o jogo</h3>
    {metadata.loading ? <p className="profile-loading" role="status"><Icon name="spinner" size={17} />Carregando informações do jogo…</p>
      : data?.short_description ? <><p ref={descriptionRef} id={descriptionId} className={'game-description'+(expanded?'':' is-collapsed')}>{plain(data.short_description)}</p>{(overflow||expanded)&&<button className="btn ghost description-toggle" aria-controls={descriptionId} aria-expanded={expanded} onClick={()=>setExpanded(v=>!v)}>{expanded?'Mostrar menos':'Mostrar mais'}</button>}</>
        : <p className="muted">{metadata.disabled ? 'A busca online está desativada nas configurações.' : metadata.error || 'Ainda não há uma descrição disponível para este jogo.'}</p>}
    {metadata.error && <button className="btn ghost" onClick={metadata.retry}>Tentar novamente</button>}
    {data?.genres?.length > 0 && <ul className="game-genres" aria-label="Gêneros">{data.genres.map((genre) => <li key={genre.id}>{plain(genre.description)}</li>)}</ul>}
    {facts.length > 0 && <dl className="game-profile-facts">{facts.map(([label, value]) => <div key={label}><dt>{label}</dt><dd>{plain(value)}</dd></div>)}</dl>}
    {data && <button className="btn ghost" disabled={metadata.loading} onClick={metadata.retry}><Icon name="refresh" size={18} />Atualizar informações</button>}
    {data && <p className="game-info-source">{metadata.source === 'Nintendo eShop' ? 'Informações da Nintendo eShop' : metadata.source === 'Wikipedia' ? 'Informações da Wikipédia' : 'Informações da Steam'}{metadata.stale ? ' · última cópia disponível' : ''}</p>}
  </section>;
}
