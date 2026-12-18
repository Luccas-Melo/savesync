import { useCallback, useId, useLayoutEffect, useRef, useState } from 'react';
import { call } from '../lib';
import useDialog from '../hooks/useDialog';
import Icon from './Icon';
import Select from './Select';
import Checkbox from './Checkbox';
import Accordion from './Accordion';
import GameSuggestionAutocomplete from './GameSuggestionAutocomplete';
import './GameManagerDialog.css';

const pathKey=value=>(value||'').replaceAll('\\','/').replace(/\/+$/,'').toLocaleLowerCase();
const candidateKey=item=>item.path?pathKey(item.path):pathKey(item.installPath)+'|'+item.name;
const existingGame=(item,games)=>{if(item.id)return games.find(game=>game.id===item.id)||item;if(item.path)return games.find(game=>pathKey(game.path)===pathKey(item.path));const matches=games.filter(game=>game.name.toLocaleLowerCase()===item.name?.toLocaleLowerCase()&&game.exe?.toLocaleLowerCase()===item.exe?.toLocaleLowerCase());return matches.length===1?matches[0]:null;};
const candidateStatus=(item,games)=>existingGame(item,games)?'existing':item.needsPath||!item.path?'configure':'ready';
const blank = () => ({ name: '', path: '', exe: '', steamId: 0, autoSync: false });
const fromGame = (game) => ({ ...game, autoSync: Boolean(game.auto), existingId: game.id });

function GameFields({ value, onChange, busy, onPicking }) {
  const id = useId();
  const [error, setError] = useState('');
  const patch = (changes) => onChange({ ...value, ...changes, error: '' });
  const pick = async (folders) => {
    onPicking(true); setError('');
    try {
      const res = await call({ cmd: folders ? 'pick-folder' : 'pick-file' }, { timeoutMs: 0 });
      if (!res?.ok) throw new Error(res?.error || 'Não foi possível abrir o seletor.');
      if (res.path && !res.cancelled) patch(folders ? { path: res.path } : { exe: res.path });
    } catch (e) { setError(e.message); }
    finally { onPicking(false); }
  };
  return <div className="game-fields">
    {(value.error || error) && <p className="game-form-error" role="alert">{value.error || error}</p>}
    <div className="game-field"><label htmlFor={id + '-name'}>Nome do jogo</label>
      <GameSuggestionAutocomplete id={id + '-name'} value={value.name} busy={busy}
        onChange={(name) => patch({ name, steamId: 0 })}
        onSelect={(item) => patch({ name: item.name, path: item.path || value.path, exe: item.exe || '', steamId: item.steamId || 0 })} />
    </div>
    <div className="game-field"><label htmlFor={id + '-path'}>Pasta de saves neste PC</label><div className="game-path-input">
      <input id={id + '-path'} value={value.path} disabled={busy} onChange={(e) => patch({ path: e.target.value })} placeholder="C:\\Users\\…\\Saves" />
      <button className="btn ghost" type="button" disabled={busy} onClick={() => pick(true)}>Procurar pasta</button>
    </div></div>
    <div className="game-field"><label htmlFor={id + '-exe'}>Executável <span>(opcional)</span></label><div className="game-path-input">
      <input id={id + '-exe'} value={value.exe} disabled={busy} onChange={(e) => patch({ exe: e.target.value })} placeholder="game.exe" />
      <button className="btn ghost" type="button" disabled={busy} onClick={() => pick(false)}>Procurar executável</button>
    </div><small>Usado para identificar quando o jogo está em execução.</small></div>
    <Checkbox className="game-auto" disabled={busy} checked={value.autoSync} onChange={autoSync => patch({autoSync})}>Sincronizar automaticamente</Checkbox>

  </div>;
}

export default function GameManagerDialog({ mode, games, suggestions, scanError, scanReport, onClose, onSave }) {
  const [rows, setRows] = useState(mode === 'manual' ? [{ ...blank(), key: 0 }] : []);
  const [saving, setSaving] = useState(false);
  const [picking, setPicking] = useState(false);
  const [query, setQuery] = useState('');
  const [source, setSource] = useState('detected');
  const [notice, setNotice] = useState('');
  const [analyzed, setAnalyzed] = useState([]);
  const [statusFilter,setStatusFilter]=useState('all');
  const [analysisReport,setAnalysisReport]=useState(null);
  const report=analysisReport||scanReport;
  const detected = [...analyzed, ...suggestions.filter(item => !analyzed.some(found => candidateKey(found) === candidateKey(item)))];
  const readyCount=detected.filter(item=>candidateStatus(item,games)==='ready').length,configureCount=detected.filter(item=>candidateStatus(item,games)==='configure').length,existingCount=detected.filter(item=>candidateStatus(item,games)==='existing').length;
  const analyzeFolder = async () => {
    setPicking(true);setNotice('');
    try {const folder=await call({cmd:'pick-folder',installation:true},{timeoutMs:0});if(!folder?.ok)throw Error(folder?.error||'Não foi possível abrir o seletor.');if(folder.cancelled||!folder.path)return;const reply=await call({cmd:'detect',root:folder.path,includeExisting:true,includeIncomplete:true});if(!reply?.ok)throw Error(reply?.error||'Não foi possível analisar a pasta.');setAnalysisReport(reply.scan||null);setAnalyzed(previous=>[...reply.found,...previous.filter(item=>!reply.found.some(found=>candidateKey(found)===candidateKey(item)))]);setSource('detected');setStatusFilter('all');setQuery('');setNotice(reply.count?reply.count+' candidato(s) encontrado(s). Revise o save antes de adicionar.':'Nenhum perfil corresponde a essa pasta. Escolha o executável e a pasta de saves em Adicionar.');}catch(error){setNotice(error.message);}finally{setPicking(false);}
  };
  const selectionAnchor=useRef(null);
  const nextKey = useRef(1), ref = useRef(null), locked = useRef(false);
  useLayoutEffect(() => { locked.current = saving || picking; }, [saving, picking]);
  const close = useCallback(() => { if (!locked.current) onClose(); }, [onClose]);
  useDialog(ref, close);
  const busy = saving || picking;
  const stage = (item) => {
    const existing = existingGame(item,games);
    const entry = existing ? fromGame(existing) : { ...blank(), ...item,error:item.needsPath?'Executável encontrado; a pasta de saves ainda não foi localizada. Abra o jogo uma vez ou escolha a pasta correta.':'' };
    if (rows.some((row) => entry.existingId ? row.existingId === entry.existingId : item.path && row.sourceKey === candidateKey(item))) return;
    setRows((list) => [...list, { ...entry,sourceKey:candidateKey(item), key: nextKey.current++ }]);
    setNotice('');
  };
  const candidates = (source === 'detected' ? detected : games).filter((item) => item.name.toLocaleLowerCase().includes(query.toLocaleLowerCase())&&(source!=='detected'||statusFilter==='all'||candidateStatus(item,games)===statusFilter));
  const staged=item=>{const existing=existingGame(item,games);return rows.some(row=>existing?row.existingId===existing.id:row.sourceKey===candidateKey(item));};
  const selectedCount=candidates.filter(staged).length;
  const selectItems=(items,selected)=>setRows(previous=>{
    const keys=new Set(items.map(candidateKey));
    if(!selected)return previous.filter(row=>!keys.has(row.sourceKey));
    const additions=items.filter(item=>!previous.some(row=>row.sourceKey===candidateKey(item)||existingGame(item,games)?.id&&row.existingId===existingGame(item,games).id)).map(item=>{const existing=existingGame(item,games);return {...(existing?fromGame(existing):{...blank(),...item}),sourceKey:candidateKey(item),key:nextKey.current++};});
    return [...previous,...additions];
  });
  const selectCandidate=(item,index,selected,event)=>{const anchor=candidates.findIndex(candidate=>candidateKey(candidate)===selectionAnchor.current);const range=event.nativeEvent?.shiftKey&&anchor>=0?candidates.slice(Math.min(anchor,index),Math.max(anchor,index)+1):[item];selectItems(range,selected);selectionAnchor.current=candidateKey(item);};
  const save = async (e) => {
    e.preventDefault();
    if (busy || !rows.length) return;
    const invalid = rows.some((row) => !row.name.trim() || !row.path.trim());
    if (invalid) {
      setRows((list) => list.map((row) => ({ ...row, error: !row.name.trim() || !row.path.trim() ? 'Preencha o nome e a pasta de saves.' : '' })));
      return;
    }
    setSaving(true); setNotice('');
    try {
      const results = await onSave(rows);
      const failed = rows.flatMap((row, index) => results[index]?.ok ? [] : [{ ...row, error: results[index]?.error || 'Não foi possível salvar. Tente novamente.' }]);
      if (!failed.length) { onClose(); return; }
      setRows(failed);
      setNotice((rows.length - failed.length) + ' salvo(s). Revise os jogos que continuam na fila.');
    } catch (e) { setNotice(e.message); }
    finally { setSaving(false); }
  };
  return <div className="overlay sheet-overlay" onClick={close} role="presentation">
    <section ref={ref} className={'sheet game-manager ' + (mode === 'quick' ? 'quick-manager' : '')} onClick={(e) => e.stopPropagation()}
      role="dialog" aria-modal="true" aria-labelledby="game-manager-title" tabIndex={-1}>
      <div className="sheet-head"><div><h2 id="game-manager-title">{mode === 'quick' ? 'Adição rápida' : 'Adicionar jogo'}</h2>
        <p>{mode === 'quick' ? 'Selecione os jogos e confira os saves.' : 'Digite qualquer nome ou use uma sugestão do catálogo.'}</p></div>
        <button type="button" className="icon-btn" data-dialog-close disabled={busy} onClick={close} aria-label="Fechar cadastro"><Icon name="close" size={18} /></button>
      </div>
      <form onSubmit={save} className="game-manager-form">
        <div className="game-manager-body">
          {mode === 'quick' && <aside className="game-candidates">
            <label className="game-field">Buscar jogos<input value={query} onChange={(e) => setQuery(e.target.value)} type="search" /></label>
            <div className="game-source" role="group" aria-label="Origem dos jogos">
              <button type="button" className={'btn ' + (source === 'detected' ? 'accent' : 'ghost')} onClick={() => setSource('detected')}>Detectados ({detected.length})</button>
              <button type="button" className={'btn ' + (source === 'existing' ? 'accent' : 'ghost')} onClick={() => setSource('existing')}>Cadastrados ({games.length})</button>
            </div>
            {source==='detected'&&<Select ariaLabel="Filtrar detecção" value={statusFilter} onChange={setStatusFilter} options={[{value:'all',label:'Todos · '+detected.length},{value:'ready',label:'Prontos · '+readyCount},{value:'configure',label:'Configurar · '+configureCount},{value:'existing',label:'Cadastrados · '+existingCount}]}/>}
            <div className="candidate-tools"><button type="button" className="btn ghost" disabled={busy} onClick={analyzeFolder}><Icon name="folder" size={18}/>Analisar pasta</button><span>{rows.length} selecionados</span></div>
            {report&&<Accordion title="Detalhes da busca" className="scan-details"><p className="game-help">{report.foldersVisited} pastas analisadas.{report.limited?' Busca limitada; escolha uma pasta específica.':''}{report.unavailableRoots>0?' Há pastas indisponíveis.':''}{report.settingsError?' Confira as configurações da busca.':''}</p></Accordion>}
            {candidates.length>0&&<Checkbox className="select-all-games" checked={selectedCount===candidates.length} indeterminate={selectedCount>0&&selectedCount<candidates.length} disabled={busy} onChange={value=>selectItems(candidates,value)}>Selecionar todos <span className="muted">{selectedCount}/{candidates.length}</span></Checkbox>}
            {scanError && source === 'detected' && <p className="game-form-error" role="alert">{scanError}</p>}
            {!candidates.length && <p className="game-help">{source === 'detected' ? 'Nenhuma sugestão encontrada. Você pode incluir um jogo manualmente.' : 'Nenhum jogo encontrado nesta seleção.'}</p>}
            <ul className="game-candidate-list">{candidates.map((item,index)=><li key={candidateKey(item)}>
              <Checkbox className="game-candidate-choice" checked={staged(item)} disabled={busy} label={'Selecionar '+item.name} onChange={(value,event)=>selectCandidate(item,index,value,event)}>
                <strong title={item.name}>{item.name}</strong><small title={item.path||item.installPath}>{({ready:'Pronto',configure:'Escolher pasta de saves',existing:'Cadastrado'})[candidateStatus(item,games)]}</small>
              </Checkbox>
            </li>)}</ul>
          </aside>}
          <div className="game-queue">
            {mode === 'quick' && <div className="game-queue-head"><h3>Selecionados ({rows.length})</h3><button className="btn ghost" type="button" disabled={busy} onClick={() => stage(blank())}><Icon name="plus" size={14} />Novo jogo</button>
</div>}
            {!rows.length && <div className="game-queue-empty"><Icon name="plus" size={24} /><h3>Escolha os jogos que quer configurar</h3><p>Use Shift para selecionar um intervalo.</p></div>}
            {rows.map((row, index) => <Accordion className="game-queue-row" key={row.key} title={row.name || 'Novo jogo'} reveal={Boolean(row.error)} defaultOpen={mode !== 'quick' || !row.path}>
              {mode === 'quick' && <div className="game-row-head"><strong>{row.existingId ? 'Editar jogo' : 'Novo jogo'} · {index + 1}</strong><button type="button" className="btn ghost" disabled={busy} onClick={() => setRows((list) => list.filter((item) => item.key !== row.key))}>Remover da fila</button></div>}
              {row.needsPath&&<p className="game-help">Instalação reconhecida: {row.installPath}. A instalação não será usada automaticamente como pasta de saves.</p>}
              <GameFields value={row} busy={busy} onPicking={setPicking} onChange={(value) => setRows((list) => list.map((item) => item.key === row.key ? value : item))} />
            </Accordion>)}
          </div>
        </div>
        {notice && <p className="game-notice" role="status">{notice}</p>}
        <div className="sheet-foot"><span className="game-help">O cadastro não move nem sobrescreve seus saves.</span><button type="button" className="btn ghost" disabled={busy} onClick={close}>Cancelar</button>
          <button type="submit" className="btn accent" disabled={busy || !rows.length} aria-busy={saving}>{saving ? 'Salvando…' : mode === 'quick' ? 'Salvar seleção' : 'Adicionar jogo'}</button>
        </div>
      </form>
    </section>
  </div>;
}
