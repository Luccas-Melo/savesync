import Icon from './Icon';
import './Sidebar.css';

const NAV = [
  { id: 'library', label: 'Biblioteca', icon: 'library' },
  { id: 'history', label: 'Histórico', icon: 'history' },
  { id: 'cloud', label: 'Nuvem', icon: 'cloud' },
  { id: 'settings', label: 'Configurações', icon: 'settings' },
];

export default function Sidebar({ view, onChange, device, pending, online, connecting, collapsed, onToggle, destinationPhase='connected' }) {
  return (
    <aside className={"sidebar" + (collapsed ? " collapsed" : "")}>
      <div className="sidebar-header">
      <div className="brand">
        <span className="brand-mark"><img className="brand-logo" src="/brand-mark.png" alt="" draggable="false" /></span>
        <strong>SaveSync</strong>
      </div>
        <button type="button" className="icon-btn sidebar-toggle" onClick={onToggle}
          aria-label={collapsed ? 'Expandir barra lateral' : 'Recolher barra lateral'}
          title={collapsed ? 'Expandir barra lateral' : 'Recolher barra lateral'}
          aria-expanded={!collapsed} aria-controls="primary-navigation">
          <Icon name={collapsed ? 'sidebar-expand' : 'sidebar-collapse'} size={20} />
        </button>
      </div>
      <nav id="primary-navigation" className="nav" aria-label="Navegação principal" style={{'--nav-index': Math.max(0, NAV.findIndex(item => item.id === view))}}>
        <span className="nav-selection" aria-hidden="true" />
        {NAV.map((item) => (
          <button
            key={item.id}
            className={`nav-item${view === item.id ? ' active' : ''}`}
            onClick={() => onChange(item.id)}
            aria-current={view === item.id ? 'page' : undefined}
            title={item.label}
            aria-label={item.label}
          >
            <span className="nav-bar" aria-hidden="true" />
            <Icon name={item.icon} size={15} />
            <span className="nav-label">{item.label}</span>
          </button>
        ))}
      </nav>

      <div className="sidebar-foot">
        <div className="device" title={device || 'Este computador'}>
          <Icon name="monitor" size={14} />
          <span>{device || 'este PC'}</span>
        </div>
        <div className="conn" title={online ? destinationPhase==='error'?'Agente conectado; destino indisponível':'Agente conectado' : 'Agente sem conexão'}>
          <span className={`dot ${online&&destinationPhase==='connected' ? 'ok' : 'warn'}`} aria-hidden="true" />
          <span>{connecting ? 'Conectando…' : !online?'Sem conexão':({checking:'Verificando destino…',error:'Destino indisponível',idle:'Defina um destino',connected:'Conectado'})[destinationPhase]||'Conectado'}</span>

        </div>
        {pending > 0 && <span className="sidebar-pending">{pending} {pending === 1 ? 'pendente' : 'pendentes'}</span>}
      </div>
    </aside>
  );
}
