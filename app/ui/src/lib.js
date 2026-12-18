/* lib: bridge to the C agent + presentation helpers. No business logic here. */

const bridge = window.chrome?.webview;

let rid = 0;

export function call(payload, { timeoutMs = 60000 } = {}) {
  return new Promise((resolve, reject) => {
    if (!bridge) return reject(new Error('sem bridge WebView2'));
    const id = ++rid;
    let timer;
    const onMessage = (e) => {
      const data = e.data;
      if (!data || data.rid !== id) return; // not our reply
      bridge.removeEventListener('message', onMessage);
      clearTimeout(timer);
      resolve(data.reply);
    };
    bridge.addEventListener('message', onMessage);
    if (timeoutMs > 0) timer = setTimeout(() => {
      bridge.removeEventListener('message', onMessage);
      reject(new Error('timeout'));
    }, timeoutMs);
    try { bridge.postMessage({ token: window.__SS_TOKEN__ || '', rid: id, ...payload }); }
    catch (e) { clearTimeout(timer); bridge.removeEventListener('message', onMessage); reject(e); }
  });
}

/* Statuses come from sync_decide() in the C agent; this is only the wording. */
export const STATUS = {
  'needs upload': {
    tone: 'violet',
    label: 'Backup pendente',
    action: 'Enviar',
    icon: 'upload',
    hint: 'Enviar o save local para a nuvem.',
  },
  'needs download': {
    tone: 'cyan',
    label: 'Save disponível',
    action: 'Baixar',
    icon: 'download',
    hint: 'A nuvem tem uma versão mais nova que a sua.',
  },
  'in sync': {
    tone: 'green',
    label: 'Sincronizado',
    action: null,
    icon: 'check',
    hint: 'Local e nuvem estão idênticos.',
  },
  unknown: {
    tone: 'muted',
    label: 'Sem estado confirmado',
    action: 'Sincronizar',
    icon: 'cloudOff',
    hint: 'Consulte o estado do save antes de sincronizar.',
  },
  'no directory set': {
    tone: 'amber',
    label: 'Pasta não configurada',
    action: null,
    icon: 'alert',
    hint: 'Configure o caminho do save para sincronizar.',
  },
};

export function statusOf(game) {
  if(game.recoveryPending)return {tone:'amber',label:'Recuperado neste PC',action:'Revisar recuperação',icon:'history',hint:'A sincronização aguarda uma escolha nos detalhes.'};
  if (game.statsPending) return { tone: 'muted', label: 'Verificando save…', action: 'Sincronizar', icon: 'spinner', hint: 'O estado está sendo verificado em segundo plano. A biblioteca já está disponível.' };
  if (game.conflict === true || game.status === 'conflict') return {
    tone: 'amber', label: 'Conflito encontrado', action: 'Resolver conflito', icon: 'alert',
    hint: 'Escolha entre o save local e o da nuvem nos detalhes.',
  };
  return STATUS[game.status] || STATUS.unknown;
}

export function initials(name) {
  const parts = String(name || '?')
    .replace(/[^\p{L}\p{N} ]/gu, ' ')
    .split(/\s+/)
    .filter(Boolean);
  if (!parts.length) return '?';
  if (parts.length === 1) return parts[0].slice(0, 2).toUpperCase();
  return (parts[0][0] + parts[parts.length - 1][0]).toUpperCase();
}

/* deterministic hue from the id so a game always gets the same artwork tone */
export function hueOf(id) {
  let h = 0;
  for (let i = 0; i < String(id).length; i++) h = (h * 31 + String(id).charCodeAt(i)) % 360;
  /* keep every fallback inside the brand arc (cyan -> violet) */
  return 188 + (h % 116);
}

export function formatBytes(bytes) {
  if (!Number.isFinite(bytes) || bytes < 0) return '—';
  if (bytes === 0) return '0 B';
  const units = ['B', 'KB', 'MB', 'GB'];
  let v = bytes;
  let i = 0;
  while (v >= 1024 && i < units.length - 1) {
    v /= 1024;
    i++;
  }
  return `${v >= 10 || i === 0 ? Math.round(v) : v.toFixed(1)} ${units[i]}`;
}

function startOfDay(d) {
  const x = new Date(d);
  x.setHours(0, 0, 0, 0);
  return x;
}

export function dayLabel(iso) {
  const stamp = String(iso || '').match(/^(\d{4})(\d{2})(\d{2})-(\d{2})(\d{2})(\d{2})$/);
  const d = stamp ? new Date(+stamp[1], +stamp[2] - 1, +stamp[3], +stamp[4], +stamp[5], +stamp[6]) : new Date(iso);
  if (Number.isNaN(d.getTime())) return '';
  const today = startOfDay(new Date());
  const that = startOfDay(d);
  const diff = Math.round((today - that) / 86400000);
  if (diff === 0) return 'Hoje';
  if (diff === 1) return 'Ontem';
  return d.toLocaleDateString('pt-BR', { day: '2-digit', month: '2-digit', year: 'numeric' });
}

export function timeLabel(iso) {
  const stamp = String(iso || '').match(/^(\d{4})(\d{2})(\d{2})-(\d{2})(\d{2})(\d{2})$/);
  const d = stamp ? new Date(+stamp[1], +stamp[2] - 1, +stamp[3], +stamp[4], +stamp[5], +stamp[6]) : new Date(iso);
  if (Number.isNaN(d.getTime())) return '—';
  return d.toLocaleTimeString('pt-BR', { hour: '2-digit', minute: '2-digit' });
}

export function relativeLabel(iso) {
  if (!iso) return 'nunca';
  const d = new Date(iso);
  if (Number.isNaN(d.getTime())) return 'nunca';
  const seconds = Math.max(0, Math.round((Date.now() - d.getTime()) / 1000));
  if (seconds < 60) return 'agora';
  if (seconds < 3600) return `há ${Math.round(seconds / 60)} min`;
  if (seconds < 86400) return `há ${Math.round(seconds / 3600)} h`;
  const days = Math.round(seconds / 86400);
  if (days === 1) return 'ontem';
  if (days < 30) return `há ${days} dias`;
  return d.toLocaleDateString('pt-BR');
}

export function shortPath(path) {
  if (!path) return '';
  const parts = String(path).split('\\');
  if (parts.length <= 3) return path;
  return `${parts[0]}\\…\\${parts.slice(-2).join('\\')}`;
}

export const EVENT_TEXT = {
  add: { icon: 'plus', title: 'Jogo adicionado à biblioteca', flow: '' },
  edit: { icon: 'check', title: 'Cadastro do jogo atualizado', flow: '' },
  upload: { icon: 'upload', title: 'Save enviado para a nuvem', flow: 'PC → Nuvem' },
  download: { icon: 'download', title: 'Save baixado da nuvem', flow: 'Nuvem → PC' },
  remove: {icon:'library',title:'Jogo removido do SaveSync',flow:''},
  cleanup: {icon:'history',title:'Limpeza do histórico de backups',flow:''},
  'restore-local': {icon:'history',title:'Save recuperado somente neste PC',flow:'Cópia local → PC'},
  restore: { icon: 'history', title: 'Save restaurado e republicado', flow: 'Nuvem → PC' },
  conflict: { icon: 'alert', title: 'Conflito detectado (cópia local preservada)', flow: 'PC × Nuvem' },
  detect: { icon: 'search', title: 'Detecção de jogos executada', flow: '' },
};
