import { useId, useRef, useState } from 'react';
import { createPortal } from 'react-dom';
export default function Tooltip({ text, children, focusable = true }) {
  const id = useId(), anchor = useRef(null);
  const [position, setPosition] = useState(null);
  const show = () => {
    const rect = anchor.current?.getBoundingClientRect();
    if (rect) setPosition({ left: Math.max(12, Math.min(rect.right - 260, window.innerWidth - 272)), top: rect.top - 8 });
  };
  return <span ref={anchor} className="tooltip-trigger" tabIndex={focusable ? 0 : undefined}
    aria-label={text} aria-describedby={position ? id : undefined}
    onMouseEnter={show} onMouseLeave={() => setPosition(null)} onFocus={show} onBlur={() => setPosition(null)}
    onKeyDown={(e) => { if (e.key === 'Escape') setPosition(null); }}>
    {children}
    {position && createPortal(<span id={id} role="tooltip" className="tooltip" style={position}>{text}</span>, document.body)}
  </span>;
}
