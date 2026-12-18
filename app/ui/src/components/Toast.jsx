import { useEffect } from 'react';
import Icon from './Icon';
const ICONS = { success: 'check', warning: 'alert', error: 'alert', info: 'info' };
function Toast({ item, onDismiss }) {
  useEffect(() => {
    const timer = setTimeout(() => onDismiss(item.id), item.kind === 'error' ? 8000 : 4500);
    return () => clearTimeout(timer);
  }, [item.id, item.kind, onDismiss]);
  return <div className={`toast ${item.kind || 'info'}`} role={item.kind === 'error' ? 'alert' : undefined}>
    <Icon name={ICONS[item.kind] || ICONS.info} size={16} /><span>{item.text}</span>
    <button className="icon-btn" onClick={() => onDismiss(item.id)} aria-label="Fechar aviso"><Icon name="close" size={14} /></button>
  </div>;
}
export default function Toasts({ items, onDismiss }) {
  return <div className="toasts" role="status" aria-live="polite" aria-atomic="false">{items.map((item) => <Toast key={item.id} item={item} onDismiss={onDismiss} />)}</div>;
}
