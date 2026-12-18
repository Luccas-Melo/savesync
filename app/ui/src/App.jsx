import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import Sidebar from './components/Sidebar';
import SyncCenter from './components/SyncCenter';
import useAgentProgress from './hooks/useAgentProgress';
import useDestinationConnection from './hooks/useDestinationConnection';
import TopBar from './components/TopBar';
import GameGrid from './components/GameGrid';
import { hasConflict, isPending, libraryFilters, readLibraryPreferences, selectGames, writeLibraryPreferences } from './library';
import GameDetails from './components/GameDetails';
import Toasts from './components/Toast';
import { EmptyState, HistoryView, CloudView, SettingsView } from './components/Views';
import Icon from './components/Icon';
import TitleBar from './components/TitleBar';
import PreferencesContext from './PreferencesContext';
import GameManagerDialog from './components/GameManagerDialog';
import { call } from './lib';
import {playSound} from './sounds';
import './App.css';
import './components/TitleBar.css';
import './Update.css';

const VIEW_META = {
  library: { title: 'Biblioteca', subtitle: 'Seus saves, em qualquer lugar.' },
  history: { title: 'Histórico', subtitle: 'Tudo que aconteceu com os seus saves.' },
  cloud: { title: 'Nuvem', subtitle: 'O que está guardado fora deste PC.' },
  settings: { title: 'Configurações', subtitle: 'Preferências, nuvem e sincronização.' },
};


export default function App() {
  const [view, setView] = useState('library');
  const [viewDirection, setViewDirection] = useState('forward');
  const navigate = (next) => {
    if (next === view) return;
    const order = Object.keys(VIEW_META);
    setViewDirection(order.indexOf(next) > order.indexOf(view) ? 'forward' : 'backward');
    setView(next);
  };
  const [sidebarCollapsed, setSidebarCollapsed] = useState(() => {
    try { const value = localStorage.getItem('savesync.sidebar.collapsed'); if (value !== null) return value === '1'; } catch { /* Preferences are optional. */ }
    return window.matchMedia('(max-width: 1000px)').matches;
  });
  const toggleSidebar = () => setSidebarCollapsed((previous) => {
    try { localStorage.setItem('savesync.sidebar.collapsed', previous ? '0' : '1'); } catch { /* Keep the current session usable. */ }
    return !previous;
  });
  const [preferences, setPreferences] = useState({notifyErrors:true,notifySuccess:false,startMinimized:false,closeBehavior:'tray',metadataOnline:false,ready:false,historyKeep:10,historyDays:0,historyMiB:0,pauseUntil:0});
  const [preferencesError, setPreferencesError] = useState('');
  const [scale, setScale] = useState(() => ['100','110','125'].includes(localStorage.getItem('interface.scale')) ? localStorage.getItem('interface.scale') : '100');
  useEffect(() => { window.chrome?.webview?.postMessage({cmd:'window-scale', scale:Number(scale)}); localStorage.setItem('interface.scale', scale); }, [scale]);
  useEffect(() => { let alive=true;const load=()=>call({cmd:'preferences'}).then(reply=>{if(alive&&reply?.ok)setPreferences({...reply,ready:true});}).catch(()=>{});load();const timer=setInterval(load,15000);return()=>{alive=false;clearInterval(timer);}; }, []);
  const savePreferences = async (patch) => {setPreferencesError('');try{const reply=await call({cmd:'set-preferences',...patch});if(!reply.ok)throw Error(reply.error||'Não foi possível salvar as preferências.');setPreferences({...reply,ready:true});return reply;}catch(error){setPreferencesError(error.message);throw error;}};
  const [games, setGames] = useState([]);
  const [info, setInfo] = useState({ device: '', transport: '', remote: '', interval: 0 });
  const [events, setEvents] = useState([]);
  const [loadingHistory, setLoadingHistory] = useState(true);
  const [historyError, setHistoryError] = useState(null);
  const [query, setQuery] = useState('');
  const [filter, setFilter] = useState('all');
  const [sort, setSort] = useState(() => readLibraryPreferences().sort);
  const [initialized, setInitialized] = useState(false);
  const {connection:destinationConnection,check:probe}=useDestinationConnection(info,initialized);
  const [showProgress,setShowProgress]=useState(()=>localStorage.getItem('interface.syncCenter.visible')!=='0');
  useEffect(()=>{try{localStorage.setItem('interface.syncCenter.visible',showProgress?'1':'0');}catch{}},[showProgress]);
  const [selected, setSelected] = useState(null);
  const [cloudGameId, setCloudGameId] = useState(null);
  useEffect(()=>{const bridge=window.chrome?.webview;if(!bridge)return;const receive=e=>{if(e.data?.kind==='show-game-status'){setSelected(null);setCloudGameId(null);setQuery('');setFilter('all');setViewDirection('backward');setView('library');setShowProgress(true);}};bridge.addEventListener('message',receive);bridge.postMessage({cmd:'status-listener-ready'});return()=>bridge.removeEventListener('message',receive);},[]);
  const cloudGame = games.find((game) => game.id === cloudGameId);
  const cloudHeading = useRef(null);
  const closeCloudGame = useCallback(() => { setCloudGameId(null); const id = cloudGameId; requestAnimationFrame(() => cloudHeading.current?.querySelector('[data-cloud-game="' + CSS.escape(id || '') + '"]')?.focus()); }, [cloudGameId]);
  const [detecting, setDetecting] = useState(false);
  const [suggestions, setSuggestions] = useState([]);
  const [addingId, setAddingId] = useState(null);
  const [syncingAll, setSyncingAll] = useState(false);
  const [syncSession,setSyncSession]=useState(null);
  const cancelQueue=useRef(false);
  const updateQueueItem=(id,patch)=>setSyncSession(s=>s?{...s,items:s.items.map(i=>i.id===id?{...i,...patch}:i)}:s);
  const startSession=(items)=>{cancelQueue.current=false;setSyncSession({running:true,stopping:false,cancelled:false,items:items.map(i=>({...i,state:'queued'}))});};
  const finishSession=()=>setSyncSession(s=>s?{...s,running:false,stopping:false,cancelled:cancelQueue.current,items:s.items.map(i=>i.state==='queued'?{...i,state:'cancelled'}:i)}:s);
  const stopQueue=()=>{cancelQueue.current=true;setSyncSession(s=>s?{...s,stopping:true}:s);};
  const [activeSync, setActiveSync] = useState(null);
  const agentActivity=useAgentProgress(syncingAll||activeSync!==null); // game id being synced
  const [toasts, setToasts] = useState([]);
  const [offline, setOffline] = useState(null);
  const [managerMode, setManagerMode] = useState(null);
  const [scanError, setScanError] = useState('');
  const [scanReport,setScanReport]=useState(null);
  const [accent, setAccent] = useState(() => /^#[0-9a-f]{6}$/i.test(localStorage.getItem('theme.accent') || '') ? localStorage.getItem('theme.accent') : '#55BAAF');
  const [highContrast, setHighContrast] = useState(() => localStorage.getItem('theme.highContrast') === '1');
  const [motion, setMotion] = useState(() => { const saved = localStorage.getItem('interface.motion'); return ['full', 'reduced', 'system'].includes(saved) ? saved : 'full'; });
  useEffect(() => { document.documentElement.dataset.motion = motion; localStorage.setItem('interface.motion', motion); }, [motion]);
  useEffect(() => { if(preferences.ready)call({cmd:'set-preferences',motion}).catch(()=>{}); }, [motion,preferences.ready]);
  const [appearance, setAppearance] = useState(() => {
    let saved={};try{saved=JSON.parse(localStorage.getItem('interface.appearance')||'{}')||{};}catch{}
    return {density:['comfortable','compact'].includes(saved.density)?saved.density:'comfortable',corners:['standard','angular','round'].includes(saved.corners)?saved.corners:'standard',pace:['normal','gentle','fast'].includes(saved.pace)?saved.pace:'normal'};
  });
  useEffect(()=>{const root=document.documentElement;for(const [key,value] of Object.entries(appearance))root.dataset[key]=value;try{localStorage.setItem('interface.appearance',JSON.stringify(appearance));}catch{}},[appearance]);
  const resetAppearance=()=>{setShowProgress(true);setAccent('#55BAAF');setHighContrast(false);setLight(false);setMotion('full');setScale('100');setAppearance({density:'comfortable',corners:'standard',pace:'normal'});};
  const [light, setLight] = useState(() => localStorage.getItem('theme.light') === '1');
  const [updateInfo, setUpdateInfo] = useState(null);
  const [updateBusy, setUpdateBusy] = useState(false);
  const [updateProgress, setUpdateProgress] = useState(0);
  const [updateError, setUpdateError] = useState('');
  const [updateRestart, setUpdateRestart] = useState(false);
  const [updateMenu, setUpdateMenu] = useState(false);

  const pickAndInstall = async () => {
    setUpdateMenu(false);
    try {
      const picked = await call({ cmd: 'pick-file', zip: true });
      if (!picked?.ok || picked?.cancelled || !picked?.path) return;
      setUpdateError(''); setUpdateBusy(true); setUpdateProgress(0);
      const done = await call({ cmd: 'update-install-file', zip: picked.path });
      if (!done?.ok) throw new Error(done?.error || 'Falha ao instalar.');
      setUpdateBusy(false); setUpdateRestart(true); setUpdateInfo(null);
    } catch (error) {
      setUpdateBusy(false); setUpdateError(error.message || 'Falha ao instalar.');
    }
  };

  const recheck = async () => {
    setUpdateMenu(false); setUpdateInfo(null);
    try {
      const reply = await call({ cmd: 'update-check' }, { timeoutMs: 15000 });
      if (reply?.ok && reply.update) setUpdateInfo(reply);
      else if (reply?.ok) setToasts((list) => [...list.slice(-2), { id: Math.random().toString(36).slice(2), text: 'Você está na última versão.', kind: 'success' }]);
      else setToasts((list) => [...list.slice(-2), { id: Math.random().toString(36).slice(2), text: reply?.error || 'Não foi possível verificar atualizações.', kind: 'error' }]);
    } catch { /* ignore */ }
  };

  const [appVersion, setAppVersion] = useState('');
  useEffect(() => {
    call({ cmd: 'version' }).then((r) => { if (r?.ok && r.version) setAppVersion(r.version); }).catch(() => {});
  }, []);

  useEffect(() => {
    let alive = true;
    const check = () => call({ cmd: 'update-check' }, { timeoutMs: 15000 })
      .then((reply) => { if (alive && reply?.ok && reply.update) setUpdateInfo(reply); })
      .catch(() => {});
    check();
    const timer = setInterval(check, 6 * 60 * 60 * 1000);
    return () => { alive = false; clearInterval(timer); };
  }, []);

  const startUpdate = async () => {
    setUpdateError(''); setUpdateBusy(true); setUpdateProgress(0);
    try {
      const start = await call({ cmd: 'update-start' });
      if (!start?.ok) throw new Error(start?.error || 'Não foi possível iniciar a atualização.');
      let last = null;
      for (let i = 0; i < 240; i++) {
        await new Promise((r) => setTimeout(r, 700));
        const st = await call({ cmd: 'update-status' }, { timeoutMs: 5000 });
        if (!st?.ok) continue;
        last = st;
        setUpdateProgress(st.progress || 0);
        if (st.state === 3) break;
        if (st.state === 4) throw new Error(st.error || 'Falha no download.');
      }
      if (!last || last.state !== 3) throw new Error('Tempo esgotado ao baixar a atualização. Verifique sua conexão e tente novamente.');
      const done = await call({ cmd: 'update-install' });
      if (!done?.ok) throw new Error(done?.error || 'Falha ao instalar.');
      setUpdateBusy(false); setUpdateRestart(true);
      setUpdateInfo(null);
    } catch (error) {
      setUpdateBusy(false); setUpdateError(error.message || 'Falha na atualização.');
    }
  };

  useEffect(() => { call({cmd: 'interface-theme', accent, light, contrast: highContrast}).catch(() => {}); }, [accent, light, highContrast]);
  const applyLight = (value) => {
    setLight(value);
    localStorage.setItem('theme.light', value ? '1' : '0');
  };

  useEffect(() => {
    localStorage.setItem('theme.accent', accent);
    localStorage.setItem('theme.highContrast', highContrast ? '1' : '0');
    document.documentElement.style.setProperty('--accent', accent);
    document.documentElement.style.setProperty('--accent-hover', accent);
    document.documentElement.style.setProperty('--accent-subtle', `${accent}12`);
  }, [accent, highContrast]);

  useEffect(() => {
    if (highContrast) {
      document.documentElement.style.setProperty('--bg', '#05060a');
      document.documentElement.style.setProperty('--sidebar', '#080a0e');
      document.documentElement.style.setProperty('--surface', '#0a0c10');
      document.documentElement.style.setProperty('--surface-2', '#1b1d25');
      document.documentElement.style.setProperty('--surface-3', '#2a2d38');
      document.documentElement.style.setProperty('--text', '#ffffff');
      document.documentElement.style.setProperty('--text-2', '#ffffff');
      document.documentElement.style.setProperty('--muted', '#d0d0d0');
      document.documentElement.style.setProperty('--line', 'rgb(255 255 255 / 12%)');
    } else if (light) {
      document.documentElement.style.setProperty('--bg', '#f2f2f7');
      document.documentElement.style.setProperty('--sidebar', '#ffffff');
      document.documentElement.style.setProperty('--surface', '#ffffff');
      document.documentElement.style.setProperty('--surface-2', '#f2f2f7');
      document.documentElement.style.setProperty('--surface-3', '#e8e8ed');
      document.documentElement.style.setProperty('--text', '#1a1a1a');
      document.documentElement.style.setProperty('--text-2', '#2c2c2e');
      document.documentElement.style.setProperty('--muted', '#6e6e73');
      document.documentElement.style.setProperty('--faint', '#8e8e93');
      document.documentElement.style.setProperty('--line', 'rgb(0 0 0 / 8%)');
      document.documentElement.style.setProperty('--accent-hover', accent);
    } else {
      document.documentElement.style.setProperty('--bg', '#090a0f');
      document.documentElement.style.setProperty('--sidebar', '#0c0d12');
      document.documentElement.style.setProperty('--surface', '#101116');
      document.documentElement.style.setProperty('--surface-2', '#15161c');
      document.documentElement.style.setProperty('--surface-3', '#1b1d25');
      document.documentElement.style.setProperty('--text', '#f5f5f7');
      document.documentElement.style.setProperty('--text-2', '#c3c5cf');
      document.documentElement.style.setProperty('--muted', '#9295a2');
      document.documentElement.style.setProperty('--faint', '#767b89');
      document.documentElement.style.setProperty('--line', 'rgb(255 255 255 / 6%)');
      document.documentElement.style.setProperty('--accent-hover', accent);
    }
  }, [highContrast, light, accent]);

  const operation = useRef(false);
  const closeDetails = useCallback(() => setSelected(null), []);
  const closeManager = useCallback(() => setManagerMode(null), []);
  const mounted = useRef(true);

  /* never let a render error leave the user with a blank window */
  useEffect(() => {
    const onError = (e) => {
      const text = e?.message || 'erro inesperado na interface';
      setToasts((list) => [
        ...list.slice(-2),
        { id: Math.random().toString(36).slice(2), text, kind: 'error' },
      ]);
    };
    window.addEventListener('error', onError);
    window.addEventListener('unhandledrejection', onError);
    return () => {
      window.removeEventListener('error', onError);
      window.removeEventListener('unhandledrejection', onError);
    };
  }, []);

  const startupSound=useRef(false);
  useEffect(()=>{if(initialized&&preferences.ready&&!startupSound.current){startupSound.current=true;playSound('startup');}},[initialized,preferences.ready]);
  const toast = useCallback((text, kind = 'success',sound='toast') => {
    playSound(kind==='error'?'error':sound);
    setToasts((list) => [...list.slice(-2), { id: Math.random().toString(36).slice(2), text, kind }]);
  }, []);

  const dismissToast = useCallback((id) => {
    setToasts((list) => list.filter((t) => t.id !== id));
  }, []);

  const inspections = useRef({ queue: [], running: false, checked: new Map(), keys: new Map(), versions: new Map(), epoch: 0 });
  const inspectGame = useCallback((game, priority = false) => {
    const worker = inspections.current, key = worker.keys.get(game.id);
    if (!key || Date.now() - (worker.checked.get(key) || 0) < 600000) return;
    const queued = worker.queue.findIndex((job) => job.key === key && job.epoch === worker.epoch);
    if (queued >= 0) { if (priority) worker.queue.unshift(...worker.queue.splice(queued, 1)); return; }
    if (worker.active === key && worker.activeEpoch === worker.epoch) return;
    const job = { game, key, epoch: worker.epoch };
    if (priority) worker.queue.unshift(job); else worker.queue.push(job);
    if (worker.running) return;
    worker.running = true;
    (async () => {
      try {
        while (worker.queue.length && mounted.current) {
          const job = worker.queue.shift();
          if (worker.keys.get(job.game.id) !== job.key || job.epoch !== worker.epoch) continue;
          worker.active = job.key; worker.activeEpoch = job.epoch;
          let details = null;
          try {
            const response = await call({ cmd: 'inspect-game', id: job.game.id }, { timeoutMs: 180000 });
            if (response?.ok) details = response.game;
          } catch { /* A failed check must not hide or block the library. */ }
          if (!mounted.current || worker.keys.get(job.game.id) !== job.key || worker.epoch !== job.epoch) continue;
          worker.checked.set(job.key, Date.now());
          const patch = details ? { status: details.status, bytes: details.bytes, files: details.files,
            syncedAt: details.syncedAt, syncedFrom: details.syncedFrom, localUpdatedAt:details.localUpdatedAt,cloudBytes:details.cloudBytes,cloudFiles:details.cloudFiles,cloudUpdatedAt:details.cloudUpdatedAt,cloudDevice:details.cloudDevice, remoteRevision: details.remoteRevision, recoveryPending:details.recoveryPending,remoteChecked:details.remoteChecked, running: details.running, statsPending: false }
            : { status: 'unknown', statsPending: false };
          setGames((list) => list.map((item) => item.id === job.game.id ? { ...item, ...patch } : item));
          setSelected((item) => item?.id === job.game.id ? { ...item, ...patch } : item);
        }
      } finally { worker.running = false; worker.active = null; }
    })();
  }, []);

  const refresh = useCallback(async (force = false) => {
    try {
      if (!performance.getEntriesByName('savesync-library-request').length) performance.mark('savesync-library-request');
      const res = await call({ cmd: 'library' }, { timeoutMs: 15000 });
      if (!mounted.current) return;
      if (!res?.ok) throw new Error(res?.error || 'erro');
      if (!performance.getEntriesByName('savesync-library-response').length) performance.mark('savesync-library-response');
      const worker = inspections.current;
      if (force === true) { worker.epoch++; worker.checked.clear(); worker.queue = []; }
      if (typeof force === 'string') worker.versions.set(force, (worker.versions.get(force) || 0) + 1);
      const signature = JSON.stringify([res.transport, res.remote]);
      const nextKeys = new Map((res.games || []).map((game) => [game.id, JSON.stringify([signature, game.id, game.path, worker.versions.get(game.id) || 0])]));
      const oldKeys = worker.keys; worker.keys = nextKeys;
      const combine = (game, previous) => {
        if (!previous || force === true || oldKeys.get(game.id) !== nextKeys.get(game.id)) return game;
        return { ...game, status: previous.status, bytes: previous.bytes, files: previous.files,
          syncedAt: previous.syncedAt, syncedFrom: previous.syncedFrom, localUpdatedAt:previous.localUpdatedAt,cloudBytes:previous.cloudBytes,cloudFiles:previous.cloudFiles,cloudUpdatedAt:previous.cloudUpdatedAt,cloudDevice:previous.cloudDevice, remoteRevision: previous.remoteRevision,remoteChecked:previous.remoteChecked, statsPending: previous.statsPending };
      };
      setGames((previous) => {
        const byId = new Map(previous.map((game) => [game.id, game]));
        return (res.games || []).map((game) => combine(game, byId.get(game.id)));
      });
      setInfo({ device: res.device || '', transport: res.transport || 'folder', remote: res.remote || '',
        interval: res.interval || 0, autostart: Boolean(res.autostart), rclonePath: res.rclonePath || '' });
      setOffline(null);
      setSelected((previous) => {
        const game = previous && (res.games || []).find((item) => item.id === previous.id);
        return game ? combine(game, previous) : null;
      });
      // Let React paint the library before queuing any expensive save checks.
      setTimeout(() => { if (mounted.current) for (const game of res.games || []) inspectGame(game); }, 80);
    } catch (e) { if (mounted.current) setOffline(e.message); }
    finally { if (mounted.current) setInitialized(true); }
  }, [inspectGame]);

  const loadTimeline = useCallback(async () => {
    try {
      const res = await call({ cmd: 'timeline' });
      if (!mounted.current) return;
      if (!res?.ok) throw new Error('Não foi possível carregar o histórico. Tente atualizar.');
      setEvents(res.events || []); setHistoryError(null);
    } catch {
      if (mounted.current) setHistoryError('Não foi possível carregar o histórico. Tente atualizar.');
    } finally {
      if (mounted.current) setLoadingHistory(false);
    }
  }, []);

  useEffect(() => {
    mounted.current = true;
    refresh(false);
    const timer = setInterval(() => refresh(false), 20000);
    return () => {
      mounted.current = false;
      clearInterval(timer);
    };
  }, [refresh]);

  useEffect(() => {
    const game = selected || cloudGame;
    if (game) inspectGame(game, true);
  }, [selected, cloudGame, inspectGame]);

  useEffect(() => {
    if (initialized && !performance.getEntriesByName('savesync-library-ready').length) performance.mark('savesync-library-ready');
  }, [initialized]);

  const displayedActiveSync=activeSync||agentActivity?.active?.id||null;
  const filters = useMemo(() => libraryFilters(games), [games]);
  const visible = useMemo(() => selectGames(games, { query, filter, sort }), [games, query, filter, sort]);
  const pending = games.filter(isPending).length;
  const operationBusy = Boolean(agentActivity?.active) || syncingAll || activeSync !== null || detecting || addingId !== null;
  const activeConflicts = games.filter(hasConflict);
  const changeSort = (value) => { setSort(value); writeLibraryPreferences(value); };

  const syncOne = useCallback(async (game, dir, reuseSession=false) => {
    if (operation.current) return;
    operation.current = true;
    setActiveSync(game.id);
    if(reuseSession){cancelQueue.current=false;setSyncSession(s=>s?{...s,running:true,cancelled:false}:s);}else startSession([{id:game.id,name:game.name,kind:'sync',dir}]);
    updateQueueItem(game.id,{state:'active'});
    try {
      const resolve = dir?.startsWith('resolve-');
      const res = await call(dir==='recovery-publish'?{cmd:'recovery-publish',id:game.id,expectedRevision:game.remoteRevision||0}:{ cmd: 'sync', id: game.id, dir: resolve ? dir.slice(8) : dir, resolveConflict: Boolean(resolve), expectedRevision: game.remoteRevision || 0 }, { timeoutMs: 0 });
      updateQueueItem(game.id,{state:res?.ok?'success':res?.result===5?'conflict':'failed',message:res?.ok?(res.result===3?'Save já sincronizado':res.result===2?'Save baixado da nuvem':'Save protegido na nuvem'):res?.error||'Não foi possível sincronizar este jogo.'});
      if (res?.ok) {
        const saved = res.result === 3 ? 'Save já sincronizado' : res.result === 2 ? 'Save baixado da nuvem' : 'Save protegido na nuvem';
        toast(`${saved} · ${game.name}`,'success',res.result===1&&!game.syncedAt?'silent':'toast');
      } else {
        toast(res?.error || `Não foi possível sincronizar ${game.name}`, 'error');
      }
      await Promise.all([refresh(game.id), loadTimeline()]);
    } catch (e) {
      updateQueueItem(game.id,{state:'failed',message:e.message});
      toast(`Falha ao sincronizar: ${e.message}`, 'error');
    } finally {
      setActiveSync(null);
      finishSession();
      operation.current = false;
    }
  }, [toast, refresh, loadTimeline]);

  const restoreRevision = async (game, revision) => {
    if (operation.current) return false;
    operation.current = true;
    setActiveSync(game.id);
    const label=revision?.ticket?(revision.localOnly?'Recuperando neste PC':revision.source==='recovery'||revision.source==='conflict'?'Recuperando cópia local':'Restaurando revisão '+revision.revision):'Restaurando revisão '+revision;
    startSession([{id:game.id,name:game.name,kind:'restore',revision}]);
    updateQueueItem(game.id,{state:'active',message:label});
    try {
      const res = await call(revision?.ticket?{cmd:'restore-apply',id:game.id,ticket:revision.ticket}:{cmd:'restore',id:game.id,rev:revision}, { timeoutMs: 0 });
      if (!res?.ok) throw new Error(res?.error || 'Não foi possível restaurar');
      updateQueueItem(game.id,{state:'success',message:res.localOnly?'Save recuperado neste PC; sincronização aguardando decisão':revision?.source==='recovery'||revision?.source==='conflict'?'Cópia local recuperada e publicada':'Revisão '+(revision?.revision||revision)+' restaurada'});
      toast((res.localOnly?'Save recuperado neste PC; compare as versões antes de retomar a sincronização':revision?.source==='recovery'||revision?.source==='conflict'?'Cópia local recuperada':'Revisão '+(revision?.revision||revision)+' restaurada')+' · '+game.name);
      await Promise.all([refresh(game.id), loadTimeline()]);
      return true;
    } catch (e) {
      updateQueueItem(game.id,{state:'failed',message:e.message});
      toast('Falha ao restaurar: ' + e.message, 'error');
      await Promise.all([refresh(game.id),loadTimeline()]);
      return false;
    } finally {
      setActiveSync(null);
      finishSession();
      operation.current = false;
    }
  };

  const syncAll = async () => {
    if (operation.current) return;
    operation.current=true;setSyncingAll(true);
    const queue=games.map(g=>({id:g.id,name:g.name,kind:'sync'}));
    startSession(queue);
    let failed=0;
    try {
      for(const item of queue) {
        if(cancelQueue.current)break;
        setActiveSync(item.id);updateQueueItem(item.id,{state:'active'});
        try {
          const res=await call({cmd:'sync',id:item.id},{timeoutMs:0});
          if(!res?.ok)failed++;
          updateQueueItem(item.id,{state:res?.ok?'success':res?.result===5?'conflict':'failed',message:res?.ok?(res.result===3?'Save já sincronizado':res.result===2?'Save baixado da nuvem':'Save protegido na nuvem'):res?.error||'Não foi possível sincronizar este jogo.'});
        }catch(error){failed++;updateQueueItem(item.id,{state:'failed',message:error.message});}
      }
      toast(cancelQueue.current?'Fila cancelada após concluir o jogo atual':failed?'Sincronização finalizada com pendências':'Sincronização concluída',failed?'error':'info');
      await Promise.all([refresh(true),loadTimeline()]);
    }finally{setActiveSync(null);setSyncingAll(false);finishSession();operation.current=false;}
  };
  const retryQueueItem=async(item)=>{
    if(operation.current)return;
    const game=games.find(g=>g.id===item.id);
    if(!game){toast('Este jogo não está mais na biblioteca.','error');return;}
    if(item.kind==='restore'){setSelected(game);toast('Confira o histórico e confirme novamente a revisão que deseja restaurar.');return;}
    // Never repeat a destructive direction or an old conflict decision automatically.
    await syncOne(game,undefined,true);
  };

  const detect = async () => {
    if (operation.current) return;
    operation.current = true; setDetecting(true); setToasts([]); setScanError(''); setScanReport(null); setSuggestions([]);
    try {
      const res = await call({ cmd: 'detect', includeExisting: true,includeIncomplete:true },{timeoutMs:0});
      if (!res?.ok) throw new Error(res?.error || 'Não foi possível detectar jogos.');
      setSuggestions(res.found || []);setScanReport(res.scan||null);
    } catch (e) { setScanError(e.message); }
    finally {
      setSelected(null); setManagerMode('quick'); setDetecting(false); operation.current = false;
    }
  };

  const toggleAuto = async (game, value) => {
    try {
      const res = await call({ cmd: 'set-auto', id: game.id, value: String(value) });
      if (!res?.ok) throw new Error(res?.error || 'Não foi possível salvar');
      await refresh();
    } catch (e) {
      toast(`Falha ao salvar preferência: ${e.message}`, 'error');
    }
  };

  const saveGames = async (rows) => {
    if (operation.current) throw new Error('Aguarde a operação em andamento.');
    operation.current = true; setAddingId('batch');
    const results = [];
    try {
      for (const row of rows) {
        try {
          const result = await call({ cmd: row.existingId ? 'update-game' : 'add', id: row.existingId || '',
            name: row.name.trim(), path: row.path.trim(), exe: row.exe.trim(), installPath:row.installPath||'', steamId: row.steamId || 0, autoSync: row.autoSync });
          results.push(result || { ok: false });
        } catch (e) { results.push({ ok: false, error: e.message }); }
      }
      const saved = results.filter((result) => result.ok && !result.already).length;
      const failed = results.some((result) => !result.ok);
      if (saved) { setQuery(''); setFilter('all'); navigate('library'); if (!failed) toast(saved + ' cadastro(s) salvo(s)'); }
      else if (results.every((result) => result.already)) toast('Os jogos já estão cadastrados', 'info');
      await Promise.all([refresh(), loadTimeline()]);
      return results;
    } finally { setAddingId(null); operation.current = false; }
  };

  const removeGame=async game=>{if(operation.current)return;operation.current=true;setAddingId('remove');try{const r=await call({cmd:'remove-game',id:game.id},{timeoutMs:0});if(!r?.ok)throw Error(r?.error||'Não foi possível remover o jogo.');setSelected(null);setCloudGameId(null);await Promise.all([refresh(),loadTimeline()]);toast('Jogo removido do SaveSync. Seus saves e backups foram mantidos.');return true;}catch(e){toast(e.message,'error');return false;}finally{setAddingId(null);operation.current=false;}};
  const configure = async (values) => {
    const res = await call({ cmd: 'configure', ...values });
    if (!res?.ok) throw new Error(res?.error || 'Falha ao salvar configuração');
    await refresh();
    toast('Configuração salva');
  };



  const toggleAutostart = async (value) => {
    try {
      const res = await call({ cmd: 'set-autostart', value: String(value) });
      if (res?.ok) {
        setInfo((prev) => ({ ...prev, autostart: Boolean(res.autostart) }));
        toast(value ? 'Vai iniciar com o Windows' : 'Início automático desativado');
      } else {
        toast(res?.error || 'Falha ao alterar', 'error');
      }
    } catch (e) {
      toast(`Falha ao alterar: ${e.message}`, 'error');
    }
  };

  const conflictGame = activeConflicts[0];
  const meta = VIEW_META[view];

  return (
    <PreferencesContext.Provider value={preferences}>
    <div className={"shell" + (!initialized ? " is-starting" : "") + (sidebarCollapsed ? " sidebar-collapsed" : "")} >
      {!initialized && <div className="startup-screen" role="status" aria-label="Carregando SaveSync"><div className="startup-logo-stage"><img className="startup-logo" src="/brand-mark.png" alt="SaveSync" /></div><span className="startup-spinner" aria-hidden="true"><Icon name="spinner" size={20} /></span></div>}
      <Sidebar
        collapsed={sidebarCollapsed}
        onToggle={toggleSidebar}
        view={view}
        onChange={(v) => { navigate(v); setCloudGameId(null); if (v === 'history') { setLoadingHistory(true); loadTimeline(); } }}
        device={info.device}
        pending={pending}
        online={initialized && !offline}
        connecting={!initialized} destinationPhase={destinationConnection.phase}
      />

      <div className="content">
        <TitleBar title="SaveSync" />
        <TopBar
          title={meta.title}
          query={query}
          onQuery={setQuery}
          filters={filters}
          filter={filter}
          onFilter={setFilter}
          sort={sort}
          onSort={changeSort}
          operationBusy={operationBusy || !initialized || Boolean(offline)}
          onDetect={detect}
          onSyncAll={syncAll}
          detecting={detecting}
          syncingAll={syncingAll}
          searchable={view === 'library'}
          onAdd={() => { setSelected(null); setToasts([]); setManagerMode('manual'); }}
        />

        <main key={view} className={`scroll scroll-${view} view-enter-${viewDirection}`} ref={cloudHeading}>
          <SyncCenter visible={showProgress} onVisibilityChange={setShowProgress} activity={agentActivity} session={syncSession} busy={operationBusy || Boolean(offline)} onCancel={stopQueue} onRetry={retryQueueItem} onConflict={id=>{const game=games.find(g=>g.id===id);if(game)setSelected(game);}} onDismiss={()=>{setSyncSession(null);setShowProgress(false);}} />
          {preferences.paused && <div className="pause-banner" role="status"><Icon name="info" size={20} /><span>Sincronização automática pausada</span><button className="btn ghost" onClick={() => savePreferences({pauseMinutes:0}).catch(() => {})}>Retomar</button></div>}
          {offline && (
            <div className="offline-banner">
              <Icon name="alert" size={16} />
              <span>Não foi possível conectar ao agente. Tente novamente.</span>
              <button className="btn ghost" onClick={refresh}>Reconectar</button>
            </div>
          )}

          {updateInfo && !updateBusy && !updateRestart && (
            <div className="update-banner">
              <Icon name="download" size={18} />
              <div className="ub-text">
                <strong>Nova versão {updateInfo.latest} disponível</strong>
                <span>{updateInfo.date ? `Publicada em ${updateInfo.date}` : 'Atualização segura para o SaveSync.'}</span>
              </div>
              <div className="ub-actions">
                <button className="btn ghost" onClick={() => setUpdateInfo(null)}>Depois</button>
                <button className="btn" onClick={startUpdate}>Atualizar agora</button>
              </div>
            </div>
          )}

          {!updateBusy && (
            <div className="update-manual">
              <button className="btn ghost sm" onClick={() => setUpdateMenu((v) => !v)}>Atualizar</button>
              {updateMenu && (
                <div className="update-menu">
                  <button onClick={recheck}>Verificar atualizações</button>
                  <button onClick={pickAndInstall}>Instalar arquivo .zip…</button>
                </div>
              )}
            </div>
          )}

          {view === 'library' && conflictGame && (
            <div className="conflict-banner">
              <div className="cb-icon">
                <Icon name="alert" size={18} />
              </div>
              <div className="cb-text">
                <strong>{conflictGame.recoveryPending?'Recuperação aguardando decisão em ':'Conflito encontrado em '}{conflictGame.name}</strong>
                <span>
                  Confira os detalhes antes de escolher qual versão usar.
                </span>
              </div>
              <div className="cb-actions">
                <button className="btn ghost" onClick={() => setSelected(conflictGame)}>Ver conflito<Icon name="chevron" size={15} /></button>
              </div>
            </div>
          )}

          {view === 'library' && (!initialized ? null : view === 'library' && games.length === 0 && offline ? <div className="empty-state small"><Icon name="cloudOff" size={30} /><h2>Biblioteca indisponível</h2><p>Reconecte ao agente para ver seus jogos.</p></div> : games.length === 0 ? (
              <EmptyState onDetect={detect} detecting={detecting} />
            ) : visible.length === 0 ? (
              <div className="empty-state small">
                <div className="empty-art" aria-hidden="true">
                  <Icon name="search" size={30} strokeWidth={1.2} />
                </div>
                <h2>Nenhum jogo encontrado</h2>
                <p>
                  Tente alterar os filtros ou buscar outro título.
                </p>
                <button
                  className="btn ghost"
                  onClick={() => {
                    setQuery('');
                    setFilter('all');
                  }}
                >
                  Limpar filtros
                </button>
              </div>
            ) : (
              <GameGrid games={visible} onOpen={setSelected} onAction={syncOne} onRemove={removeGame} onToggleAuto={toggleAuto} activeSync={displayedActiveSync}
                syncingAll={syncingAll} operationBusy={operationBusy || Boolean(offline)} />
            ))}

          {view === 'history' && (
            <HistoryView onOpenGame={game=>{setSelected(null);setCloudGameId(game.id);navigate('cloud');}} games={games} events={events} error={historyError} loading={loadingHistory} onRefresh={() => { setLoadingHistory(true); loadTimeline(); }} />
          )}

          {view === 'cloud' && (cloudGame ? (
            <GameDetails key={cloudGame.id} game={cloudGame} presentation="page" device={info.device}
              onClose={closeCloudGame} onAction={syncOne} onRemove={removeGame} onToggleAuto={toggleAuto} onRestore={restoreRevision} onRefresh={game=>refresh(game.id)} cloudConnection={destinationConnection}
              busy={displayedActiveSync === cloudGame.id} actionsDisabled={operationBusy || Boolean(offline)} onNotify={toast}
              recentConflict={events.find((event) => event.id === cloudGame.id && event.kind === 'conflict')} />
          ) : (
            <CloudView
              games={games}
              remote={info.remote}
              transport={info.transport}
              interval={info.interval}
              connection={destinationConnection}
              onOpenGame={(game) => setCloudGameId(game.id)}
              device={info.device}
              onProbe={probe}
            />
          ))}

          {view === 'settings' && (
            <SettingsView
              key={`${info.transport}|${info.remote}|${info.interval}|${info.rclonePath || ''}`}
              device={info.device}
              remote={info.remote}
              transport={info.transport}
              interval={info.interval}
              autostart={info.autostart}
              onToggleAutostart={toggleAutostart}
              rclonePath={info.rclonePath}
              onConfigure={configure}
              onProbe={probe}
              accent={accent}
              onApplyAccent={setAccent}
              highContrast={highContrast}
              onApplyHighContrast={setHighContrast}
              preferences={preferences}
              preferencesError={preferencesError}
              onSavePreferences={savePreferences}
              scale={scale}
              onApplyScale={setScale}
              showProgress={showProgress} onApplyShowProgress={setShowProgress}
              appearance={appearance} onApplyAppearance={setAppearance} onResetAppearance={resetAppearance}
              motion={motion}
              onApplyMotion={setMotion}
              light={light}
              onApplyLight={applyLight}
              appVersion={appVersion}
              updateInfo={updateInfo}
              onCheckUpdates={recheck}
              onUpdateNow={startUpdate}
            />
          )}
        </main>
      </div>

      {selected && (
        <GameDetails
          key={selected.id}
          game={selected}
          device={info.device}
          onClose={closeDetails}
          onAction={syncOne} onRemove={removeGame}
          onToggleAuto={toggleAuto}
          onRestore={restoreRevision} onRefresh={game=>refresh(game.id)} cloudConnection={destinationConnection}
          busy={displayedActiveSync === selected.id}
          actionsDisabled={operationBusy || Boolean(offline)}
          onNotify={toast}
          recentConflict={events.find((event) => event.id === selected.id && event.kind === 'conflict')}
        />
      )}

      {managerMode && <GameManagerDialog mode={managerMode} games={games} suggestions={suggestions}
        scanError={scanError} scanReport={scanReport} onClose={closeManager} onSave={saveGames} />}

      {updateBusy && (
        <div className="update-modal" role="dialog" aria-modal="true" aria-label="Atualizando SaveSync">
          <div className="um-card">
            <div className="um-icon"><Icon name="download" size={26} /></div>
            {updateRestart ? (
              <>
                <h2>Atualização aplicada</h2>
                <p>O SaveSync vai reiniciar em instantes com a nova versão.</p>
              </>
            ) : updateError ? (
              <>
                <h2 className="um-error">Não foi possível atualizar</h2>
                <p>{updateError}</p>
                <button className="btn" onClick={() => setUpdateError('')}>Entendi</button>
              </>
            ) : (
              <>
                <h2>Baixando e instalando…</h2>
                <p>Salve o progresso e reinicie o app automaticamente.</p>
                <div className="um-bar"><span style={{ width: `${Math.round((updateProgress || 0) * 100)}%` }} /></div>
                <span className="um-pct">{Math.round((updateProgress || 0) * 100)}%</span>
              </>
            )}
          </div>
        </div>
      )}

      <Toasts items={toasts} onDismiss={dismissToast} />
    </div>
    </PreferencesContext.Provider>
  );
}


