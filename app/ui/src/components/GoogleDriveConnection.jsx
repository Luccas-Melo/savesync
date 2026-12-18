import { useCallback, useEffect, useState } from 'react';
import { call } from '../lib';
import Icon from './Icon';
import GoogleDriveLogo from './GoogleDriveLogo';

export default function GoogleDriveConnection({ onReady }) {
  const [status, setStatus] = useState(null);
  const [busy, setBusy] = useState(false);
  const [issue, setIssue] = useState('');
  const [notice, setNotice] = useState('');
  const refresh = useCallback(async () => {
    const reply = await call({ cmd: 'drive-status' });
    if (!reply?.ok) throw new Error(reply?.error || 'Não foi possível consultar a conexão.');
    setStatus(reply); onReady(Boolean(reply.connected)); return reply;
  }, [onReady]);
  useEffect(() => { let active = true; call({ cmd: 'drive-status' }).then(reply => {
    if (!active) return;
    if (!reply?.ok) throw new Error(reply?.error || 'Não foi possível consultar a conexão.');
    setStatus(reply); onReady(Boolean(reply.connected));
  }).catch(error => { if (active) setIssue(error.message); }); return () => { active = false; }; }, [onReady]);
  useEffect(() => { if (status?.phase !== 'pending') return;
    let active = true, timer;
    const poll = async () => {
      try { const reply = await call({ cmd: 'drive-status' }); if (!active) return;
        if (!reply?.ok) throw new Error(reply?.error || 'Falha ao consultar a autorização.');
        setStatus(reply); onReady(Boolean(reply.connected));
        if (reply.phase === 'pending') timer = setTimeout(poll, 1000);
      } catch (error) { if (active) setIssue(error.message); }
    };
    timer = setTimeout(poll, 1000); return () => { active = false; clearTimeout(timer); };
  }, [status?.phase, onReady]);
  const action = async (cmd) => {
    setBusy(true); setIssue(''); setNotice('');
    try { const reply = await call({ cmd }); if (!reply?.ok) throw new Error(reply?.error || 'Não foi possível concluir.');
      if (cmd === 'drive-disconnect' && reply.revoked === false) setNotice('Desconectado neste computador. Para revogar o acesso no Google, remova o SaveSync nas permissões da sua conta.');
      await refresh();
    } catch (error) { setIssue(error.message); } finally { setBusy(false); }
  };
  const importCredential = async () => {
    setBusy(true); setIssue(''); setNotice('');
    try { const picked = await call({ cmd: 'pick-file', json: true }, { timeoutMs: 0 });
      if (!picked?.ok) throw new Error(picked?.error || 'Não foi possível selecionar o arquivo.');
      if (picked.cancelled || !picked.path) return;
      const reply = await call({ cmd: 'drive-import', path: picked.path });
      if (!reply?.ok) throw new Error(reply?.error || 'Credencial inválida.');
      await refresh();
    } catch (error) { setIssue(error.message); } finally { setBusy(false); }
  };
  const pending = status?.phase === 'pending';
  return <div className="google-drive-connection">
    <div className="setting-row"><div><strong>Google Drive</strong><span>{!status ? 'Verificando conexão…' : pending ? 'Conclua a autorização no navegador.' : status.connected ? status.account || 'Conta Google conectada neste computador' : 'Conecte sua conta para guardar seus saves no Drive.'}</span></div>{pending ? <Icon name="spinner" size={24} /> : <GoogleDriveLogo />}</div>
    <p className="field-hint">O SaveSync acessa somente os arquivos autorizados para ele. A autorização fica protegida pelo Windows.</p>
    <div className="settings-actions">
      {status && !status.connected && !pending && <button className="btn ghost" type="button" disabled={busy} onClick={importCredential}>{status.credentialsReady ? 'Trocar credencial Google' : 'Selecionar credencial Google'}</button>}
      {pending ? <button className="btn ghost" type="button" disabled={busy} onClick={() => action('drive-cancel')}>Cancelar autorização</button> : <button className="btn accent" type="button" disabled={busy || !status?.credentialsReady} onClick={() => action('drive-connect')}><GoogleDriveLogo size={20} />{status?.connected ? 'Reconectar Google Drive' : 'Conectar Google Drive'}</button>}
      {status?.connected && !pending && <button className="btn ghost" type="button" disabled={busy} onClick={() => action('drive-disconnect')}>Desconectar conta</button>}
    </div>
    {status?.connected && !pending && <p className="field-hint">Salve as alterações abaixo para usar o Google Drive como destino. Desconectar mantém seus arquivos na nuvem.</p>}
    {(issue || status?.error) && <p className="form-message error" role="alert">{issue || status.error}</p>}
    {notice && <p className="form-message" role="status">{notice}</p>}
  </div>;
}
