import { memo } from 'react';
import Icon from './Icon';
import Artwork from './GameArtwork';
import SyncStatus from './SyncStatus';
import { formatBytes, relativeLabel, statusOf } from '../lib';
import { isEmulatorEntry, syncAction } from '../library';
import './GameCard.css';
export { default as Artwork } from './GameArtwork';
function GameCard({ game, onOpen, onAction, busy, onContextMenu, actionsDisabled = false }) {
  const state = statusOf(game), action = syncAction(game);
  const disabled = busy || actionsDisabled || game.running;
  return <article className={`card${busy ? ' busy' : ''}`} onContextMenu={onContextMenu} aria-busy={busy} data-game-id={game.id}>
    <div className="card-art">
      <Artwork game={game} /><div className="art-shade" aria-hidden="true" />
      <button className="card-open" onClick={() => onOpen(game)} aria-label={`Abrir detalhes de ${game.name}`} />
      {game.running && <span className="art-live"><span className="live-dot" />Em execução</span>}
      <div className="art-foot">
        <h3 className="art-name" title={game.name}>{game.name}</h3>
        <div className="card-reveal"><div>
          <p className="art-meta">{isEmulatorEntry(game) ? 'Emulador' : game.platform}
            {Number.isFinite(game.bytes) && <>{game.platform || isEmulatorEntry(game) ? ' · ' : ''}{formatBytes(game.bytes)}</>}
          </p>
          <p className={`art-sync ${state.tone}`}>
            {busy ? 'Sincronizando…' : game.running ? 'Jogo em execução' : state.label}
            {!busy && !game.running && game.status === 'in sync' && game.syncedAt ? ` ${relativeLabel(game.syncedAt)}` : ''}
          </p>
        </div></div>
      </div>
      <div className={`card-status${action ? ' with-action' : ''}`}><SyncStatus game={game} busy={busy} compact /></div>
      {action && <button className="card-action" disabled={disabled}
        onClick={() => action.details ? onOpen(game) : onAction(game, action.dir)}
        title={game.running ? 'Feche o jogo antes de sincronizar' : state.hint}>
        <Icon name={busy ? 'spinner' : action.icon} size={13} />{busy ? 'Sincronizando…' : action.label}
      </button>}
    </div>
  </article>;
}
export default memo(GameCard);
