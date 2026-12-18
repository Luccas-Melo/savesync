import { useState } from 'react';
import Icon from './Icon';
import DetectionSettings from './DetectionSettings';
import GoogleDriveConnection from './GoogleDriveConnection';
import GoogleDriveLogo from './GoogleDriveLogo';
import GameExecutableIcon from './GameExecutableIcon';
import SyncStatus from './SyncStatus';
import Select from './Select';
import Toggle from './Toggle';
import { EVENT_TEXT, dayLabel, timeLabel } from '../lib';

export function EmptyState({ onDetect, detecting }) {
  return <div className="empty-state">
    <div className="empty-art"><Icon name="library" size={32} strokeWidth={1.3} /></div>
    <h2>Nenhum jogo detectado</h2><p>Detecte seus jogos para começar a proteger seus saves.</p>
    <button className="btn accent" onClick={onDetect} disabled={detecting}><Icon name={detecting ? 'spinner' : 'scan'} size={15} />{detecting ? 'Detectando…' : 'Detectar jogos'}</button>
  </div>;
}

export function HistoryView({ games = [], events, loading, onRefresh, error, onOpenGame }) {
  const groups = [];
  for (const event of events) {
    const day = dayLabel(event.ts);
    let group = groups.find((item) => item.day === day);
    if (!group) { group = { day, items: [] }; groups.push(group); }
    group.items.push(event);
  }
  return <div className="history">
    <div className="history-head"><p className="muted">A atividade dos seus saves neste dispositivo.</p><button className="btn ghost" onClick={onRefresh} disabled={loading}><Icon name={loading ? 'spinner' : 'refresh'} size={14} />Atualizar</button></div>
    {error && <p className="form-message error" role="alert">{error}</p>}
    {loading && !events.length ? <p className="muted pad" role="status">Carregando histórico…</p>
      : error && !events.length ? null : !events.length ? <div className="empty-state small"><div className="empty-art"><Icon name="history" size={30} /></div><h2>Nenhuma atividade por enquanto</h2><p>Seus envios, downloads e restaurações aparecerão aqui.</p></div>
        : groups.map((group) => <section className="day-group" key={group.day}><h3 className="day-label">{group.day}</h3><ul className="timeline">
          {group.items.map((event, index) => {
            const game = games.find(game => game.id === event.id);
            const meta = EVENT_TEXT[event.kind] || { icon: 'info', title: 'Atividade registrada' };
            return <li className={`tl-item ${event.kind}${event.name ? ' has-game' : ''}`} key={`${event.ts}-${index}`}>
              <time className="tl-time" dateTime={event.ts}>{timeLabel(event.ts)}</time><span className={`tl-icon ${event.kind}`}><Icon name={meta.icon} size={14} /></span>
              {event.name && (game ? <button type="button" className="tl-game-image tl-game-link" aria-label={`Abrir detalhes de ${event.name} na Nuvem`} onClick={()=>onOpenGame(game)}><GameExecutableIcon game={game}/></button> : <span className="tl-game-image" aria-hidden="true"><GameExecutableIcon game={{name:event.name}}/></span>)}
              <div className="tl-body">{game&&event.name?<button type="button" className="tl-game-name tl-game-link" onClick={()=>onOpenGame(game)}>{event.name}</button>:<strong>{event.name || meta.title}</strong>}{event.name && <span>{meta.title}</span>}</div>
            </li>;
          })}
        </ul></section>)}
  </div>;
}

export function CloudView({ games, remote, transport, interval, onOpenGame, device, onProbe, connection }) {
  const latest = games.map((game) => game.syncedAt).filter((value) => Number.isFinite(Date.parse(value))).sort((a, b) => Date.parse(b) - Date.parse(a))[0];
  const probe=()=>onProbe().catch(()=>{});
  const connectionLabel = { idle: 'Conexão não verificada', checking: 'Verificando conexão…', connected: 'Conexão verificada', error: 'Não foi possível conectar' }[connection.phase];
  return <div className="cloud-view">
    <section className="cloud-connection">
      <div className="cloud-title">{transport === 'gdrive' ? <GoogleDriveLogo /> : <Icon name="cloud" size={24} strokeWidth={1.4} />}<div><h2>{transport === 'gdrive' ? 'Google Drive' : transport === 'rclone' ? 'Nuvem via rclone' : 'Pasta compartilhada'}</h2><p className={connection.phase === 'error' ? 'connection-error' : ''}><span className={`dot ${connection.phase === 'connected' ? 'ok' : ''}`} />{connectionLabel}</p></div></div>
      <button className="btn ghost" disabled={connection.phase === 'checking' || !remote} onClick={probe}><Icon name={connection.phase === 'checking' ? 'spinner' : 'refresh'} size={14} />Testar conexão</button>
    </section>
    <dl className="cloud-facts">
      {device && <div><dt>Dispositivo</dt><dd>{device}</dd></div>}
      {remote && <div><dt>Destino</dt><dd className="cloud-destination" title={remote}>{remote}</dd></div>}
      {latest && <div><dt>Última sincronização registrada</dt><dd>{dayLabel(latest)} · {timeLabel(latest)}</dd></div>}
      {interval > 0 && <div><dt>Verificar saves a cada</dt><dd>{interval} segundos</dd></div>}
    </dl>
    {connection.message && <p className="connection-message" role="status">{connection.message}</p>}
    <h3 className="section-title">Saves monitorados</h3>
    {games.length ? <ul className="cloud-list">{games.map((game) => <li key={game.id}><button data-cloud-game={game.id} onClick={() => onOpenGame(game)}>
      <span className="cl-name">{game.name}<span>{game.platform}</span></span><SyncStatus game={game} /><Icon name="chevron" size={14} />
    </button></li>)}</ul> : <p className="muted">Adicione jogos à biblioteca para acompanhar seus saves.</p>}
  </div>;
}

export function SettingsView({ device, remote, transport, interval, autostart, onToggleAutostart, rclonePath, onConfigure, onProbe, accent, onApplyAccent, highContrast, onApplyHighContrast, light, onApplyLight, motion, onApplyMotion, preferences, preferencesError, onSavePreferences, scale, onApplyScale, appearance, onApplyAppearance, onResetAppearance, showProgress, onApplyShowProgress, version, updateInfo, onCheckUpdates, onUpdateNow }) {
  const [prefsBusy, setPrefsBusy] = useState(false);
  const [retentionDraft, setRetention] = useState(null);
  const retention = retentionDraft || {historyKeep:preferences.historyKeep,historyDays:preferences.historyDays,historyMiB:preferences.historyMiB};
  const applyPreference = async (patch) => {setPrefsBusy(true);try {await onSavePreferences(patch);return true;}catch {return false;} finally {setPrefsBusy(false);}};
  const paused = Boolean(preferences.paused);
  const preferencesDisabled = prefsBusy || !preferences.ready;
  const [driveReady, setDriveReady] = useState(false);
  const [values, setValues] = useState({ transport, remote, interval, rclonePath: rclonePath || '' });
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState(null);
  const dirty = values.transport !== transport || values.remote !== remote || Number(values.interval) !== interval || values.rclonePath !== (rclonePath || '');
  const field = (name, value) => { setValues((previous) => ({ ...previous, [name]: value })); setMessage(null); };
  const changeTransport = (value) => { setValues(previous => previous.transport === value ? previous : { ...previous, transport: value, remote: value === transport ? remote : '' }); setMessage(null); };
  const save = async (event) => {
    event.preventDefault(); setBusy(true); setMessage(null);
    try { await onConfigure({ ...values, interval: Number(values.interval) }); setMessage({ text: 'Configuração salva.', kind: 'success' }); }
    catch (error) { setMessage({ text: error.message, kind: 'error' }); }
    finally { setBusy(false); }
  };
  const test = async () => {
    setBusy(true); setMessage(null);
    try { setMessage({ text: await onProbe(), kind: 'success' }); }
    catch (error) { setMessage({ text: error.message, kind: 'error' }); }
    finally { setBusy(false); }
  };
  const [accentDraft,setAccentDraft]=useState(null);
  const customAccent=accentDraft?.base===accent?accentDraft.value:accent;
  const setCustomAccent=value=>setAccentDraft({base:accent,value});
  const validAccent=/^#[0-9a-f]{6}$/i.test(customAccent);
  const updateAppearance=(key,value)=>onApplyAppearance(previous=>({...previous,[key]:value}));
  const accents = ['#55BAAF','#5B9EF5','#A97CFF','#F2A93B','#EF6C6C','#7BC67E','#4FC3F7'];

  return <div className="settings">
    {preferencesError && <p className="form-message error" role="alert">{preferencesError}</p>}
    <section className="settings-card"><h3>Aparência</h3>
      <div className="setting-row"><div><strong>Escala da interface</strong><span>Aumenta textos e controles de toda a janela.</span></div><Select ariaLabel="Escala da interface" value={scale} onChange={onApplyScale} options={[{value:'100',label:'100%'},{value:'110',label:'110%'},{value:'125',label:'125%'}]} /></div>
      <div className="setting-row"><div><strong>Animações da interface</strong><span>Controla os movimentos das páginas, menus e modais.</span></div><Select ariaLabel="Animações da interface" value={motion} onChange={onApplyMotion} options={[{value:'full',label:'Completas'},{value:'reduced',label:'Reduzidas'},{value:'system',label:'Seguir Windows'}]} /></div>
      <div className="setting-row"><div><strong>Cor de destaque</strong><span>Muda a cor principal dos botões e destaques.</span></div>
        <div className="accent-swatch" role="radiogroup" aria-label="Cor de destaque">
          {accents.map((color) => (
            <button key={color} className={`swatch${accent === color ? ' active' : ''}`} style={{ background: color }} aria-pressed={accent === color} aria-label={color} onClick={() => onApplyAccent(color)} />
          ))}
        </div>
      </div>
      <div className="setting-row"><div><strong>Alto contraste</strong><span>Aumenta contraste de texto e superfícies.</span></div>
        <Toggle checked={highContrast} onChange={onApplyHighContrast} label="Alto contraste" />
      </div>
      <div className="setting-row"><div><strong>Tema claro</strong><span>Usa fundo claro e texto escuro.</span></div>
        <Toggle checked={light} onChange={onApplyLight} label="Tema claro" />
      </div>
      <div className="setting-row"><div><strong>Cor personalizada</strong><span>Escolha uma cor ou informe o código hexadecimal.</span></div><form className="custom-accent" onSubmit={e=>{e.preventDefault();if(validAccent)onApplyAccent(customAccent.toUpperCase());}}><input type="color" aria-label="Escolher cor personalizada" value={accent} onChange={e=>{setCustomAccent(e.target.value);onApplyAccent(e.target.value);}} /><input aria-label="Código da cor personalizada" value={customAccent} maxLength={7} placeholder="#55BAAF" aria-invalid={!validAccent} onChange={e=>setCustomAccent(e.target.value)} /><button className="btn ghost" disabled={!validAccent} type="submit">Aplicar</button></form></div>
      <div className="setting-row"><div><strong>Mostrar painel de progresso</strong><span>Exibe a fila e a atividade do agente. Ocultar mantém a sincronização em andamento.</span></div><Toggle checked={showProgress} onChange={onApplyShowProgress} label="Mostrar painel de progresso" /></div>
      <div className="setting-row"><div><strong>Espaçamento</strong><span>Compacte os espaços mantendo textos e controles legíveis.</span></div><Select ariaLabel="Espaçamento" value={appearance.density} onChange={v=>updateAppearance('density',v)} options={[{value:'comfortable',label:'Confortável'},{value:'compact',label:'Compacto'}]} /></div>
      <div className="setting-row"><div><strong>Cantos dos elementos</strong><span>Personalize botões, campos e painéis.</span></div><Select ariaLabel="Cantos dos elementos" value={appearance.corners} onChange={v=>updateAppearance('corners',v)} options={[{value:'standard',label:'Padrão'},{value:'angular',label:'Discretos'},{value:'round',label:'Arredondados'}]} /></div>
      <div className="setting-row"><div><strong>Velocidade das animações</strong><span>Respeita a opção de movimentos reduzidos.</span></div><Select ariaLabel="Velocidade das animações" value={appearance.pace} onChange={v=>updateAppearance('pace',v)} options={[{value:'normal',label:'Normal'},{value:'gentle',label:'Suave'},{value:'fast',label:'Rápida'}]} /></div>
      <button className="btn ghost" onClick={()=>{setCustomAccent('#55BAAF');onResetAppearance();}}>Restaurar aparência padrão</button>
    </section>
    <section className="settings-card"><h3>Geral</h3>
      <div className="setting-row"><div><strong>Versão do SaveSync</strong><span>{version || '—'}{updateInfo ? ` · última: ${updateInfo.latest}` : ''}</span></div><div style={{ display: 'flex', gap: 8, alignItems: 'center' }}><button className="btn ghost sm" onClick={onCheckUpdates}>Verificar atualizações</button>{updateInfo ? <button className="btn sm" onClick={onUpdateNow}>Atualizar agora</button> : null}</div></div>
      {device && <div className="setting-row device-setting"><div><strong>Este dispositivo</strong><span>{device}</span></div><Icon name="monitor" size={17} /></div>}
      <div className="setting-row"><div><strong>Iniciar com o Windows</strong><span>Mantém o agente disponível na bandeja.</span></div>
        <Toggle checked={autostart} onChange={onToggleAutostart} label="Iniciar com o Windows" />
      </div>
    </section>
    <section className="settings-card"><h3>Inicialização e janela</h3>
      <div className="setting-row"><div><strong>Iniciar minimizado</strong><span>Abre somente na bandeja; Abrir janela continua disponível.</span></div><Toggle checked={preferences.startMinimized} disabled={preferencesDisabled} onChange={value=>applyPreference({startMinimized:value})} label="Iniciar minimizado" /></div>
      <div className="setting-row"><div><strong>Ao fechar a janela</strong><span>Escolha se o agente continua disponível na bandeja.</span></div><Select ariaLabel="Ao fechar a janela" value={preferences.closeBehavior} disabled={preferencesDisabled} onChange={value=>applyPreference({closeBehavior:value})} options={[{value:'tray',label:'Manter na bandeja'},{value:'exit',label:'Encerrar aplicativo'}]} /></div>
    </section>
    <section className="settings-card"><h3>Sons</h3><div className="setting-row"><div><strong>Sons do SaveSync</strong><span>Abertura, novo save sincronizado, avisos e erros.</span></div><Toggle checked={preferences.soundsEnabled!==false} disabled={preferencesDisabled} label="Sons do SaveSync" onChange={value=>applyPreference({soundsEnabled:value})}/></div><div className="setting-row"><div><strong>Volume dos sons</strong><span>Não altera o volume de outros aplicativos.</span></div><Select ariaLabel="Volume dos sons" value={String(preferences.soundVolume??60)} disabled={preferencesDisabled||preferences.soundsEnabled===false} onChange={value=>applyPreference({soundVolume:Number(value)})} options={[0,20,40,60,80,100].map(value=>({value:String(value),label:value+'%'}))}/></div></section>
    <section className="settings-card"><h3>Notificações</h3>
      <div className="setting-row"><div><strong>Erros e conflitos</strong><span>Avisa quando uma sincronização precisa da sua atenção.</span></div><Toggle checked={preferences.notifyErrors} disabled={preferencesDisabled} onChange={value=>applyPreference({notifyErrors:value})} label="Notificar erros e conflitos" /></div>
      <div className="setting-row"><div><strong>Sincronizações concluídas</strong><span>Exibe notificações na bandeja quando seus saves são atualizados.</span></div><Toggle checked={preferences.notifySuccess} disabled={preferencesDisabled} onChange={value=>applyPreference({notifySuccess:value})} label="Notificar sincronizações concluídas" /></div>
    </section>
    <section className="settings-card"><h3>Sincronização automática</h3><p className="muted" role="status">{paused ? preferences.pauseUntil < 0 ? 'Pausada até você retomar.' : 'Pausada até '+new Date(preferences.pauseUntil*1000).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'})+'.' : 'Ativa para os jogos habilitados.'} As ações manuais continuam disponíveis. Operações já em andamento terminam com segurança.</p><div className="pause-actions">{paused ? <button className="btn accent" disabled={preferencesDisabled} onClick={()=>applyPreference({pauseMinutes:0})}>Retomar sincronização automática</button> : <><button className="btn ghost" disabled={preferencesDisabled} onClick={()=>applyPreference({pauseMinutes:15})}>Pausar por 15 minutos</button><button className="btn ghost" disabled={preferencesDisabled} onClick={()=>applyPreference({pauseMinutes:60})}>Pausar por 1 hora</button><button className="btn ghost" disabled={preferencesDisabled} onClick={()=>applyPreference({pauseMinutes:-1})}>Até eu retomar</button></>}</div></section>
    <section className="settings-card"><h3>Histórico de backups</h3><form className="preferences-form" onSubmit={e=>{e.preventDefault();applyPreference(Object.fromEntries(Object.entries(retention).map(([key,value])=>[key,Number(value)]))).then(ok=>{if(ok)setRetention(null);});}}>
      <label>Revisões anteriores por jogo<input type="number" min="1" max="32" required disabled={preferencesDisabled} value={retention.historyKeep} onChange={e=>setRetention({...retention,historyKeep:e.target.value})} /></label>
      <label>Idade máxima (dias; 0 para sem limite)<input type="number" min="0" max="3650" required disabled={preferencesDisabled} value={retention.historyDays} onChange={e=>setRetention({...retention,historyDays:e.target.value})} /></label>
      <label>Limite de dados por jogo (MiB; 0 para sem limite)<input type="number" min="0" max="1048576" required disabled={preferencesDisabled} value={retention.historyMiB} onChange={e=>setRetention({...retention,historyMiB:e.target.value})} /></label>
      <p className="field-hint">O limite usa o tamanho dos saves antes da compressão. A limpeza ocorre ao publicar novos backups e mantém ao menos uma revisão anterior. O save atual e as cópias locais de recuperação não são apagados.</p><button className="btn accent" disabled={preferencesDisabled}>Salvar retenção</button>
    </form></section>
    <DetectionSettings />

    <section className="settings-card"><h3>Informações dos jogos</h3><div className="setting-row"><div><strong>Buscar capas e descrições online</strong><span>Consulta Steam e Wikipédia. Desativar mantém imagens locais e impede novas consultas de informações dos jogos. A sincronização dos saves continua disponível.</span></div><Toggle checked={preferences.metadataOnline} disabled={preferencesDisabled} onChange={value=>applyPreference({metadataOnline:value})} label="Buscar capas e descrições online" /></div><p className="field-hint">Na página de cada jogo, use Atualizar informações para consultar novamente a fonte.</p></section>
    <section className="settings-card"><h3>Nuvem e sincronização</h3><form className="sync-settings" onSubmit={save}>
      <p className="field-hint">O SaveSync organiza o destino em SaveSync_Data/Saves, com uma pasta por jogo e o histórico na pasta backup.</p>
      <label>Destino de sincronização<Select ariaLabel="Destino de sincronização" value={values.transport} onChange={changeTransport} disabled={busy} options={[{value:'folder',label:'Pasta local ou de rede'},{value:'gdrive',label:'Google Drive',icon:<GoogleDriveLogo size={20} />},{value:'rclone',label:'Nuvem via rclone'}]} /></label>
      {values.transport === 'gdrive' ? <GoogleDriveConnection onReady={setDriveReady} /> : <label>{values.transport === 'rclone' ? 'Destino configurado no rclone' : 'Pasta de destino'}<input required value={values.remote} onChange={(e) => field('remote', e.target.value)} disabled={busy} /></label>}
      {values.transport === 'rclone' && <><p className="field-hint">Use um destino já configurado no rclone, como drive:SaveSync.</p><label>Caminho do rclone.exe (opcional)<input value={values.rclonePath} onChange={(e) => field('rclonePath', e.target.value)} disabled={busy} /></label></>}
      <label className="interval-field">Intervalo de verificação (segundos)<input required type="number" min="10" max="86400" value={values.interval} onChange={(e) => field('interval', e.target.value)} disabled={busy} /></label>
      <div className="settings-actions"><button className="btn accent" disabled={busy || !dirty || (values.transport === 'gdrive' && !driveReady)} type="submit">{busy ? 'Aguarde…' : 'Salvar alterações'}</button><button className="btn ghost" disabled={busy || dirty || !remote} type="button" onClick={test}>Testar destino salvo</button></div>
      {dirty && <p className="field-hint">Salve as alterações antes de testar o novo destino.</p>}
      {message && <p role="status" className={`form-message ${message.kind}`}><Icon name={message.kind === 'error' ? 'alert' : 'check'} size={14} />{message.text}</p>}
    </form></section>

  </div>;
}
