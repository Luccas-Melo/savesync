import { useEffect, useId, useRef, useState } from 'react';
import { call } from '../lib';
import './GameSuggestionAutocomplete.css';

export default function GameSuggestionAutocomplete({ value, onChange, onSelect, busy, id }) {
  const listId = useId();
  const [suggestions, setSuggestions] = useState([]);
  const [open, setOpen] = useState(false);
  const [loading, setLoading] = useState(false);
  const [selectedIndex, setSelectedIndex] = useState(-1);
  const ref = useRef(null);
  const chosenName = useRef(null);
  useEffect(() => {
    const close = (e) => { if (!ref.current?.contains(e.target)) setOpen(false); };
    document.addEventListener('pointerdown', close);
    return () => document.removeEventListener('pointerdown', close);
  }, []);
  useEffect(() => {
    let cancelled = false;
    if (value.trim().length < 2 || value === chosenName.current) return;
    const timer = setTimeout(async () => {
      setLoading(true);
      try {
        const res = await call({ cmd: 'suggest', query: value.trim() });
        if (!cancelled) { setSuggestions(res?.ok ? res.found || [] : []); setOpen(Boolean(res?.ok && res.found?.length && ref.current?.querySelector('input') === document.activeElement)); }
      } catch { /* Free text registration works without a catalog. */ }
      finally { if (!cancelled) setLoading(false); }
    }, 250);
    return () => { cancelled = true; clearTimeout(timer); };
  }, [value]);
  const choose = (item) => { chosenName.current = item.name; onSelect(item); setOpen(false); };
  return <div className="autocomplete" ref={ref}>
    <div className="autocomplete-input-wrap">
      <input id={id} value={value} onChange={(e) => { chosenName.current = null; setSuggestions([]); setSelectedIndex(-1); setOpen(false); setLoading(false); onChange(e.target.value); }} disabled={busy}
        role="combobox" aria-autocomplete="list" aria-expanded={open} aria-controls={listId}
        aria-activedescendant={open && selectedIndex >= 0 ? listId + '-' + selectedIndex : undefined}
        onFocus={() => suggestions.length && setOpen(true)} placeholder="Digite o nome ou escolha uma sugestão" autoComplete="off"
        onKeyDown={(e) => {
          if (!open) return;
          if (e.key === 'ArrowDown') { e.preventDefault(); setSelectedIndex((i) => (i + 1) % suggestions.length); }
          if (e.key === 'ArrowUp') { e.preventDefault(); setSelectedIndex((i) => (i - 1 + suggestions.length) % suggestions.length); }
          if (e.key === 'Enter' && selectedIndex >= 0) { e.preventDefault(); choose(suggestions[selectedIndex]); }
          if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); setOpen(false); }
        }} />
      {loading && <span className="autocomplete-spinner" aria-hidden="true" />}
    </div>
    {open && <div className="autocomplete-menu" id={listId} role="listbox" aria-label="Sugestões do catálogo">
      {suggestions.map((item, index) => <button key={item.name + index} id={listId + '-' + index}
        type="button" role="option" aria-selected={index === selectedIndex} tabIndex={-1}
        className={'autocomplete-option' + (index === selectedIndex ? ' selected' : '')}
        onMouseDown={(e) => e.preventDefault()} onClick={() => choose(item)} onMouseEnter={() => setSelectedIndex(index)}>
        <span className="autocomplete-name">{item.name}</span>
        <span className="autocomplete-meta"><span className="autocomplete-path">{item.path || 'Escolha a pasta de saves neste PC'}</span></span>
      </button>)}
    </div>}
  </div>;
}
