// Presentation selectors only. Counts and states always come from the agent.
export const SORTS = [
  { value: 'recent', label: 'Última sincronização' },
  { value: 'name', label: 'Nome' },
  { value: 'pending', label: 'Pendentes' },
  { value: 'platform', label: 'Plataforma' },
];
const EMULATORS = new Set(['citron','eden','sudachi','dolphin', 'pcsx2', 'rpcs3', 'retroarch', 'cemu', 'yuzu', 'suyu', 'ryujinx', 'ppsspp', 'duckstation', 'citra', 'melonds', 'xemu', 'epsxe', 'snes9x', 'mgba', 'project64']);
const collator = new Intl.Collator('pt-BR', { sensitivity: 'base', numeric: true });
export function hasConflict(game) { return game.recoveryPending===true || game.status === 'conflict' || game.conflict === true; }
export function isPending(game) { return hasConflict(game) || ['needs upload', 'needs download', 'no directory set'].includes(game.status); }
export function usesEmulator(game) { return EMULATORS.has(String(game.platform || '').toLowerCase()); }
export function isEmulatorEntry(game) {
  return game.kind === 'emulator' || game.type === 'emulator' ||
    (usesEmulator(game) && !game.steamId && (String(game.name).toLowerCase() === String(game.platform).toLowerCase()||String(game.name).toLowerCase().startsWith(String(game.platform).toLowerCase()+' (')||String(game.name).toLowerCase().startsWith(String(game.platform).toLowerCase()+' - ')));
}
export function libraryFilters(games) {
  const filters = [{ id: 'all', label: 'Todos', count: games.length }, { id: 'pending', label: 'Pendentes', count: games.filter(isPending).length }];
  const pc = games.filter((g) => g.platform === 'PC').length;
  const emulators = games.filter(usesEmulator).length;
  if (pc) filters.push({ id: 'pc', label: 'PC', count: pc });
  if (emulators) filters.push({ id: 'emulators', label: 'Emuladores', count: emulators });
  const platforms = [...new Set(games.filter(usesEmulator).map((g) => g.platform))].sort(collator.compare);
  for (const platform of platforms) filters.push({ id: `platform:${platform}`, label: platform, count: games.filter((g) => g.platform === platform).length });
  return filters;
}
export function selectGames(games, { query = '', filter = 'all', sort = 'recent' } = {}) {
  const q = query.trim().toLocaleLowerCase('pt-BR');
  return games.filter((g) => {
    if (filter === 'pending' && !isPending(g)) return false;
    if (filter === 'pc' && g.platform !== 'PC') return false;
    if (filter === 'emulators' && !usesEmulator(g)) return false;
    if (filter.startsWith('platform:') && g.platform !== filter.slice(9)) return false;
    return !q || [g.name, g.exe, g.platform, g.system].some((value) => String(value || '').toLocaleLowerCase('pt-BR').includes(q));
  }).sort((a, b) => {
    let order = 0;
    if (sort === 'recent') order = (Date.parse(b.syncedAt) || 0) - (Date.parse(a.syncedAt) || 0);
    if (sort === 'pending') order = Number(isPending(b)) - Number(isPending(a));
    if (sort === 'platform') order = collator.compare(a.platform || '', b.platform || '');
    return order || collator.compare(a.name || '', b.name || '');
  });
}
export function readLibraryPreferences() {
  try { const saved = JSON.parse(localStorage.getItem('savesync.library.preferences') || '{}'); return { sort: SORTS.some((s) => s.value === saved.sort) ? saved.sort : 'recent' }; }
  catch { return { sort: 'recent' }; }
}
export function writeLibraryPreferences(sort) { try { localStorage.setItem('savesync.library.preferences', JSON.stringify({ sort })); } catch { /* Optional persistence. */ } }
export function syncAction(game) {
  if(game.recoveryPending)return {label:'Revisar recuperação',icon:'history',details:true};
  if (hasConflict(game)) return { label: 'Resolver conflito', icon: 'alert', details: true };
  if (game.status === 'needs upload') return { label: 'Enviar', icon: 'upload', dir: 'upload' };
  if (game.status === 'needs download') return { label: 'Baixar', icon: 'download', dir: 'download' };
  if (['no directory set', 'in sync'].includes(game.status)) return null;
  return { label: 'Sincronizar', icon: 'refresh' };
}
