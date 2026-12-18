export default function FilterTabs({ options, value, onChange }) {
  return <div className="chips" role="group" aria-label="Filtrar biblioteca">
    {options.map((option) => <button key={option.id} className={`chip-filter${value === option.id ? ' active' : ''}`}
      aria-pressed={value === option.id} onClick={() => onChange(option.id)}>
      {option.label}<span className="filter-count">{option.count}</span>
    </button>)}
  </div>;
}
