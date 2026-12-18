import { useState, useRef, useEffect, useId } from 'react';
import Icon from './Icon';
import './Select.css';
export default function Select({ value, onChange, options, disabled = false, placeholder, ariaLabel, id }) {
  const [open, setOpen] = useState(false), [active, setActive] = useState(-1);
  const ref = useRef(null), generated = useId(), listId = generated + '-options';
  const expanded = open && !disabled;
  const index = options.findIndex((option) => option.value === value), selected = options[index];
  useEffect(() => {
    const close = (e) => { if (!ref.current?.contains(e.target)) setOpen(false); };
    document.addEventListener('pointerdown', close);
    return () => document.removeEventListener('pointerdown', close);
  }, []);
  const choose = (option) => { onChange(option.value); setOpen(false); ref.current?.querySelector('[role=combobox]')?.focus(); };
  const move = (next) => { setActive(next); requestAnimationFrame(() => document.getElementById(listId + '-' + next)?.scrollIntoView({ block: 'nearest' })); };
  return <div className={'custom-select' + (disabled ? ' disabled' : '')} ref={ref}>
    <button id={id} type="button" className="custom-select-trigger" disabled={disabled} role="combobox" aria-label={ariaLabel}
      aria-haspopup="listbox" aria-expanded={expanded} aria-controls={listId} aria-activedescendant={expanded && active >= 0 ? listId + '-' + active : undefined}
      onClick={() => { setOpen(!expanded); setActive(Math.max(0, index)); }}
      onBlur={(e) => { if (!ref.current?.contains(e.relatedTarget)) setOpen(false); }}
      onKeyDown={(e) => {
        if (e.key === 'Escape' && expanded) { e.preventDefault(); e.stopPropagation(); setOpen(false); }
        if (e.key === 'Tab') setOpen(false);
        if (e.key === 'ArrowDown' || e.key === 'ArrowUp') { e.preventDefault(); if (!expanded) { setOpen(true); move(Math.max(0, index)); } else move((active + (e.key === 'ArrowDown' ? 1 : -1) + options.length) % options.length); }
        if (expanded && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); if (options[active]) choose(options[active]); }
        if (expanded && e.key === 'Home') { e.preventDefault(); move(0); }
        if (expanded && e.key === 'End') { e.preventDefault(); move(options.length - 1); }
      }}>
      <span className="custom-select-label">{selected?.icon}{selected?.label || placeholder || 'Selecione'}</span><span className="custom-select-arrow" aria-hidden="true"><Icon name="chevron" size={18} /></span>
    </button>
    {expanded && <div className="custom-select-menu" id={listId} role="listbox" aria-label={ariaLabel || 'Opções'}>
      {options.map((option, optionIndex) => <button key={option.value} id={listId + '-' + optionIndex} type="button" role="option" aria-selected={option.value === value}
        tabIndex={-1} className={'custom-select-option' + (option.value === value ? ' selected' : '') + (optionIndex === active ? ' highlighted' : '')}
        onMouseDown={(e) => e.preventDefault()} onMouseEnter={() => setActive(optionIndex)} onClick={() => choose(option)}><span className="custom-select-label">{option.icon}{option.label}</span></button>)}
    </div>}
  </div>;
}
