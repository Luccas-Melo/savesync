import { useContext, useEffect, useState } from 'react';
import { call } from '../lib';
import PreferencesContext from '../PreferencesContext';
const pending = new Map();
export default function useGameInfo(game, enabled) {
  const { metadataOnline = true } = useContext(PreferencesContext);
  const active = enabled && metadataOnline;
  const id = typeof game === 'object' ? game?.id : null;
  const steamId = typeof game === 'object' ? game?.steamId : game;
  const name = typeof game === 'object' ? game?.name : '';
  const key = JSON.stringify([id, steamId, name]);
  const [state, setState] = useState(null), [attempt, setAttempt] = useState(0);
  useEffect(() => {
    if (!active || (!id && !steamId)) return;
    let alive = true;
    if (!pending.has(key)) {
      const request = call({ cmd: 'game-info', ...(id ? {id} : {steamId}), refresh: attempt > 0 }, { timeoutMs: 90000 })
        .then(reply => { if (!reply?.ok || !reply.data) throw new Error('As informações do jogo estão indisponíveis agora.'); return reply; })
        .catch(error => { pending.delete(key); throw error; });
      pending.set(key, request);
    }
    pending.get(key).then(reply => { if (alive) setState({key, attempt, reply}); })
      .catch(error => { if (alive) setState({key, attempt, error: error.message}); });
    return () => { alive = false; };
  }, [id, steamId, key, active, attempt]);
  const current = state?.key === key && state?.attempt === attempt ? state : null;
  return { data: metadataOnline ? current?.reply?.data : undefined, disabled: !metadataOnline, source: current?.reply?.source || 'Steam', sourceUrl: current?.reply?.sourceUrl,
    cached: current?.reply?.cached, stale: current?.reply?.stale, error: current?.error,
    loading: Boolean(active && (id || steamId) && !current),
    retry: () => { pending.delete(key); setAttempt(n => n + 1); } };
}
