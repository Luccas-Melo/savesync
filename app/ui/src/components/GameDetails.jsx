import { useEffect, useId, useRef, useState } from 'react';
import Icon from './Icon';
import RemoveGameDialog from './RemoveGameDialog';
import Accordion from './Accordion';
import Artwork from './GameArtwork';
import SyncStatus from './SyncStatus';
import useDialog from '../hooks/useDialog';
import { call, formatBytes, dayLabel, timeLabel } from '../lib';
import { hasConflict, isEmulatorEntry, syncAction } from '../library';
import Toggle from './Toggle';
import GameProfileInfo from './GameProfileInfo';
import RestorePreview,{LocalRecoveries,ImportBackup} from './RestorePreview';
import ConflictComparison from './ConflictComparison';
import HistoryStorage from './HistoryStorage';
import useGameInfo from '../hooks/useGameInfo';
import './GameDetails.css';
import './GameProfile.css';

export default function GameDetails({ game, device, onClose, onAction, onToggleAuto, onRestore,
  onNotify, onRemove, busy, actionsDisabled, recentConflict, onRefresh, cloudConnection, presentation = 'drawer' }) {
  const ref = useRef(null), titleId = useId();
  const isPage = presentation === 'page';
  useDialog(ref, onClose, !isPage);
  const metadata = useGameInfo(game, true);
  useEffect(() => {
    if (isPage) { ref.current?.querySelector('h2')?.focus(); const scroll = ref.current?.closest('.scroll'); if (scroll) scroll.scrollTop = 0; }
  }, [isPage, game.id]);
  const [versions, setVersions] = useState({ key: null, entries: [], error: null });
  const [retry, setRetry] = useState(0);
  const [removeId,setRemoveId]=useState(null);
  const [conflictChoice,setConflictChoice]=useState(null);
  const conflictKey=game.id+'|'+game.remoteRevision+'|'+game.status;
  const pendingChoice=conflictChoice?.key===conflictKey?conflictChoice.dir:null;
  const restoreReturnFocus=useRef(null),restoreGeneration=useRef(0);
  const [restoreChoice,setRestoreChoice]=useState(null);
  const restoreSelection=restoreChoice?.gameId===game.id?restoreChoice.selection:null;
  const setRestoreSelection=selection=>{if(selection&&!restoreSelection)restoreReturnFocus.current=document.activeElement;setRestoreChoice(selection?{gameId:game.id,selection,generation:++restoreGeneration.current}:null);if(!selection)requestAnimationFrame(()=>{if(restoreReturnFocus.current?.isConnected)restoreReturnFocus.current.focus();else ref.current?.querySelector('[data-dialog-close]')?.focus();});};
  const requestKey = `${game.id}|${game.syncedAt || ''}|${retry}`;
  const historyUnavailable=cloudConnection?.phase==='error';
  const loadingHistory = !historyUnavailable&&versions.key !== requestKey;
  const action = syncAction(game);
  const conflict = hasConflict(game);
  const disabled = busy || actionsDisabled || game.running;

  useEffect(() => {
    let alive = true;
    if(historyUnavailable)return;
    call({ cmd: 'history', id: game.id }).then((response) => {
      if (!response?.ok) throw new Error(response?.error || 'Não foi possível carregar as versões.');
      if (alive) setVersions({ key: requestKey, entries: response.entries || [], error: null });
    }).catch(() => { if (alive) setVersions({ key: requestKey, entries: [], error: 'Não foi possível carregar as versões.' }); });
    return () => { alive = false; };
  }, [game.id, requestKey,historyUnavailable]);

  const copyPath = async () => {
    try { await navigator.clipboard.writeText(game.path); onNotify('Caminho copiado', 'success'); }
    catch { onNotify('Não foi possível copiar o caminho', 'error'); }
  };


  return <div className={isPage ? "game-page" : "overlay drawer-overlay"} onClick={isPage ? undefined : onClose} role={isPage ? undefined : "presentation"}>
    <section ref={ref} className={isPage ? "game-profile" : "details"} onClick={(e) => e.stopPropagation()} role={isPage ? "article" : "dialog"} aria-modal={isPage ? undefined : true} aria-labelledby={titleId} tabIndex={-1}>
      {isPage ? <button className="btn ghost profile-back" onClick={onClose}><span aria-hidden="true">←</span>Voltar para Nuvem</button> : <button className="icon-btn close" data-dialog-close onClick={onClose} aria-label="Fechar detalhes"><Icon name="close" size={18} /></button>}
      <div className="details-hero"><Artwork game={game} variant={isPage ? "hero" : "cover"} eager /><div className="art-shade" aria-hidden="true" /></div>
      <div className="details-body">
        <div className="details-title">
          <p className="details-eyebrow">{isEmulatorEntry(game) ? 'Emulador' : game.platform}{game.system ? ` · ${game.system}` : ''}</p>
          <h2 id={titleId} tabIndex={isPage ? -1 : undefined}>{game.name}</h2>
          <SyncStatus game={game} busy={busy} />
        </div>

        <div className="profile-information"><GameProfileInfo game={game} metadata={metadata} />
          {restoreSelection&&<RestorePreview key={game.id+'|'+(restoreSelection.archive||restoreSelection.conflict||restoreSelection.recovery||restoreSelection.rev)+'|'+Boolean(restoreSelection.localOnly)+'|'+restoreChoice.generation} game={game} selection={restoreSelection} onModeChange={localOnly=>setRestoreSelection({...restoreSelection,localOnly})} onCancel={()=>setRestoreSelection(null)} onRestore={onRestore} disabled={disabled} busy={busy} onDone={()=>setRestoreSelection(null)} onUpdated={()=>setRetry(n=>n+1)} />}
        <Accordion title="Histórico de versões">
        <section className="details-history" aria-busy={loadingHistory}><div className="section-heading"><h3><Icon name="history" size={15} />Histórico de versões</h3>
          {!loadingHistory && !versions.error && versions.entries.length > 0 && <span className="muted small">{versions.entries.length}</span>}
        </div>

          {historyUnavailable?<p className="muted" role="status">Histórico da nuvem indisponível. As cópias locais abaixo continuam disponíveis para recuperação offline.</p>:loadingHistory ? <p className="muted history-loading"><Icon name="spinner" size={14} />Carregando versões…</p>
            : versions.error ? <div className="history-error"><p>{versions.error}</p><button className="btn ghost" onClick={() => setRetry((value) => value + 1)}>Tentar novamente</button></div>
              : versions.entries.length ? <ul className="mini-list">{versions.entries.map((entry) => <li key={`${entry.revision}-${entry.stamp}`}>
                <span className="rev">v{entry.revision}</span><div className="version-info"><strong>{dayLabel(entry.stamp)} · {timeLabel(entry.stamp)}</strong><span>{[entry.device, Number.isFinite(entry.bytes) ? formatBytes(entry.bytes) : ''].filter(Boolean).join(' · ')}</span></div>
                <button className="btn ghost" disabled={disabled} onClick={() => setRestoreSelection({rev:entry.revision})} aria-label={`Restaurar revisão ${entry.revision}`}>Restaurar</button>
              </li>)}</ul> : <p className="muted small">Nenhuma versão arquivada. O histórico começa a partir do segundo envio.</p>}
        </section>
        </Accordion>
        <Accordion title="Histórico e espaço"><HistoryStorage key={game.id+'|'+(cloudConnection?.key||'')} game={game} disabled={disabled} onUpdated={()=>{setRetry(n=>n+1);onRefresh?.(game);}}/></Accordion>
        <Accordion title="Cópias locais de recuperação"><LocalRecoveries key={game.id} game={game} version={requestKey} onChoose={setRestoreSelection} disabled={disabled} /></Accordion>
        <Accordion title="Importar backup ZIP"><ImportBackup key={game.id+"-import"} onChoose={setRestoreSelection} disabled={disabled} /></Accordion>
</div>
        <div className={isPage ? "profile-save-panel" : "details-save-content"}>
        {isPage && <h3 className="profile-save-heading">Seus saves</h3>}
        {game.recoveryPending&&<div className="restore-preview" role="status"><h3>Recuperado neste PC</h3><p>A sincronização deste jogo está pausada até você comparar as versões e escolher como retomá-la. Seus saves locais podem ser usados normalmente.</p>{onRefresh&&<button className="btn ghost" disabled={disabled||game.statsPending} onClick={()=>onRefresh(game)}>Atualizar comparação</button>}{!game.remoteChecked&&<p className="field-hint">Conecte o destino e atualize a comparação antes de publicar ou usar o save da nuvem.</p>}</div>}
        {conflict && <div className="conflict-box" role="alert"><Icon name="alert" size={17} /><div>
          <strong>{game.recoveryPending?'Escolha como retomar a sincronização':'Conflito encontrado'}</strong><span>Confira o save local e as informações conhecidas da nuvem abaixo. Datas de última sincronização não indicam necessariamente a última alteração dos arquivos.</span>
          {game.remoteRevision>0&&<span>Revisão atual da nuvem: v{game.remoteRevision}</span>}

        </div></div>}
        {!conflict && recentConflict && <p className="recovery-note"><Icon name="history" size={14} />Há um conflito registrado no histórico. Consulte as cópias preservadas antes de restaurar.</p>}

        <div className="memory-card" aria-label="Save local e nuvem">
          <section className="mc-side"><h3 className="mc-label"><Icon name="monitor" size={14} />Save local</h3>
            {Number.isFinite(game.bytes) && <strong>{formatBytes(game.bytes)}</strong>}
            {Number.isFinite(game.files) && <span>{game.files} {game.files === 1 ? 'arquivo monitorado' : 'arquivos monitorados'}</span>}
            {game.localUpdatedAt && <span>{dayLabel(game.localUpdatedAt)} · {timeLabel(game.localUpdatedAt)}</span>}
            {device && <span className="mc-device" title={device}>{device}</span>}
          </section>
          <div className="mc-flow" aria-hidden="true"><Icon name={game.status === 'needs download' ? 'download' : game.status === 'needs upload' ? 'upload' : 'refresh'} size={16} /></div>
          <section className="mc-side"><h3 className="mc-label"><Icon name="cloud" size={14} />Nuvem</h3>
            {game.recoveryPending&&game.remoteChecked&&game.remoteRevision===0?<span>Nenhuma revisão publicada no destino</span>:game.cloudUpdatedAt ? <><strong>{dayLabel(game.cloudUpdatedAt)} · {timeLabel(game.cloudUpdatedAt)}</strong><span>Publicação da revisão na nuvem</span></> : game.syncedAt ? <><strong>{dayLabel(game.syncedAt)} · {timeLabel(game.syncedAt)}</strong><span>Última sincronização conhecida neste PC</span></> : <span>Data da nuvem não informada</span>}
            {Number.isFinite(game.cloudBytes) ? <span>{formatBytes(game.cloudBytes)}</span> : <span>Tamanho da nuvem não informado</span>}
            {game.remoteRevision>0&&<span>Revisão v{game.remoteRevision}</span>}
            {!(game.recoveryPending&&game.remoteChecked&&!game.remoteRevision)&&(game.cloudDevice||game.syncedFrom) && <span className="mc-device" title={game.cloudDevice||game.syncedFrom}>via {game.cloudDevice||game.syncedFrom}</span>}
          </section>
        </div>

        {conflict&&<ConflictComparison key={[game.id,game.remoteRevision,game.status,game.localUpdatedAt,game.bytes,game.files,cloudConnection?.key].join('|')} game={game} disabled={disabled} onRefresh={onRefresh}/>}
        {conflict&&<section className="conflict-decision" aria-label="Escolher versão do save">          <div className="conflict-choices"><button className="btn" disabled={disabled} onClick={() => setConflictChoice({key:conflictKey,dir:'resolve-upload'})}>Usar save local</button><button className="btn" disabled={disabled||(game.recoveryPending&&!game.remoteRevision)} onClick={() => setConflictChoice({key:conflictKey,dir:'resolve-download'})}>Usar save da nuvem</button></div>
          {pendingChoice&&<div className="conflict-confirm"><strong>{pendingChoice==='resolve-upload'?'Usar o save deste PC?':'Usar o save da nuvem?'}</strong><p>{pendingChoice==='resolve-upload'?(game.recoveryPending&&!game.remoteRevision?'O save recuperado neste PC será publicado como a primeira revisão neste destino.':'O save local será publicado. A revisão atual da nuvem será arquivada no histórico antes da substituição.'):'O save da nuvem substituirá o local. A pasta local será preservada como cópia de recuperação ao lado da original.'}</p><p>Se a revisão da nuvem mudar, a decisão será recusada para você comparar novamente.</p><div className="conflict-choices"><button className="btn accent" disabled={disabled||(game.recoveryPending?!game.remoteChecked:game.remoteRevision<=0||!game.remoteRevision)} onClick={()=>{setConflictChoice(null);onAction(game,game.recoveryPending&&pendingChoice==='resolve-upload'?'recovery-publish':pendingChoice);}}>Confirmar versão escolhida</button><button className="btn ghost" disabled={busy} onClick={()=>setConflictChoice(null)}>Voltar à comparação</button></div></div>}
        </section>}
        {game.path && <section className="save-path"><div className="section-heading"><h3>Caminho do save</h3>
          {Boolean(navigator.clipboard?.writeText) && <button className="icon-btn" onClick={copyPath} aria-label="Copiar caminho do save" title="Copiar caminho"><Icon name="copy" size={15} /></button>}
        </div><p title={game.path}>{game.path}</p></section>}
        {game.exe && <dl className="facts"><div><dt>Processo do jogo</dt><dd title={game.exe}>{game.exe}</dd></div></dl>}

        <div className="details-actions">
          {!conflict && game.status !== 'no directory set' && <button className="btn accent details-primary" disabled={disabled} onClick={() => onAction(game, action?.dir)}>
            <Icon name={busy ? 'spinner' : action?.icon || 'refresh'} size={15} />{busy ? 'Sincronizando…' : action ? `${action.label} agora` : 'Sincronizar agora'}
          </button>}
          <div className="details-auto"><span>Sincronização automática</span><Toggle checked={game.auto} disabled={disabled} label="Sincronização automática deste jogo" onChange={(value) => onToggleAuto(game, value)} /></div>

        </div>
        {game.running && <p className="muted small">Feche o jogo antes de sincronizar ou restaurar o save.</p>}
        {!conflict && <Accordion title="Mais opções de sincronização"><div className="details-options"><div>
          <button className="btn ghost" disabled={disabled} onClick={() => onAction(game, 'upload')}><Icon name="upload" size={14} />Enviar save local</button>
          <button className="btn ghost" disabled={disabled} onClick={() => onAction(game, 'download')}><Icon name="download" size={14} />Baixar save da nuvem</button>
        </div></div></Accordion>}

        {onRemove&&<section className="remove-game-section"><button className="btn remove-game-button" disabled={disabled} onClick={()=>setRemoveId(game.id)}><Icon name="trash" size={18}/>Remover do SaveSync</button>{removeId===game.id&&<RemoveGameDialog game={game} disabled={disabled} onClose={()=>setRemoveId(null)} onConfirm={onRemove}/>}</section>}
        </div>
      </div>
    </section>
  </div>;
}
