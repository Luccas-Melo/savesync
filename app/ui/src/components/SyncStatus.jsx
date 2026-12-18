import Icon from './Icon';
import Tooltip from './Tooltip';
import { statusOf } from '../lib';
export default function SyncStatus({ game, busy = false, compact = false, className = '' }) {
  const state = busy ? { tone: 'cyan', icon: 'spinner', label: 'Sincronizando…', hint: 'Aguarde a conclusão da sincronização.' }
    : game.running ? { tone: 'muted', icon: 'gamepad', label: 'Em execução', hint: 'Feche o jogo antes de sincronizar o save.' } : statusOf(game);
  const body = <span className={`sync-status ${compact ? 'compact' : ''} ${state.tone} ${className}`}>
    <Icon name={state.icon} size={compact ? 14 : 15} />{!compact && <span>{state.label}</span>}
  </span>;
  return compact ? <Tooltip text={`${state.label} — ${state.hint}`}>{body}</Tooltip> : body;
}
