import Icon from './Icon';
import FilterTabs from './FilterTabs';
import SortMenu from './SortMenu';
import './TopBar.css';
export default function TopBar({ title, query, onQuery, filters, filter, onFilter, sort, onSort,
  onDetect, onSyncAll, detecting, syncingAll, operationBusy, searchable = true, onAdd }) {
  return <header className="topbar">
    <div className="topbar-row">
      <h1>{title}</h1><div className="library-actions">
      <button className="btn ghost" onClick={onAdd} disabled={operationBusy}>
        <Icon name="plus" size={20} /><span>Adicionar</span>
      </button>
      <button className="btn ghost detect-action" onClick={onDetect} disabled={detecting || operationBusy}>
        <Icon name={detecting ? 'spinner' : 'scan'} size={20} /><span>{detecting ? 'Detectando…' : 'Adição rápida'}</span>
      </button>
      <button className="btn accent" onClick={onSyncAll} disabled={operationBusy || detecting} aria-busy={syncingAll}>
        <Icon name={syncingAll ? 'spinner' : 'refresh'} size={20} />{syncingAll ? 'Sincronizando…' : 'Sincronizar'}
      </button>
    </div></div>
    {searchable && <div className="topbar-tools">
      <label className="search"><Icon name="search" size={20} />
        <input type="search" placeholder="Buscar jogos…" value={query} onChange={(e) => onQuery(e.target.value)} aria-label="Buscar jogos" />
      </label>
      <FilterTabs options={filters} value={filter} onChange={onFilter} />
      <SortMenu value={sort} onChange={onSort} />
    </div>}
  </header>;
}
