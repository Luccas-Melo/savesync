import { useEffect, useRef, useState } from 'react';
import Icon from './Icon';
export default function TitleBar({ title }) {
  const [maximized, setMaximized] = useState(false);
  const drag = useRef(null);
  const command = (cmd) => window.chrome?.webview?.postMessage({ cmd });
  useEffect(() => {
    const bridge = window.chrome?.webview;
    const update = (event) => { if (event.data?.kind === 'window-state') setMaximized(Boolean(event.data.maximized)); };
    bridge?.addEventListener('message', update);
    bridge?.postMessage({ cmd: 'window-state' });
    return () => bridge?.removeEventListener('message', update);
  }, []);
  return <header className="title-bar">
    <div className="title-bar-drag" onDoubleClick={() => command('window-maximize')}
      onPointerDown={(event) => {
        if (event.button !== 0) return;
        drag.current = { x: event.clientX, y: event.clientY, pointer: event.pointerId };
        event.currentTarget.setPointerCapture(event.pointerId);
      }}
      onPointerMove={(event) => {
        if (!drag.current || !event.buttons) return;
        if (Math.hypot(event.clientX - drag.current.x, event.clientY - drag.current.y) < 4) return;
        const pointer = drag.current.pointer; drag.current = null;
        if (event.currentTarget.hasPointerCapture(pointer)) event.currentTarget.releasePointerCapture(pointer);
        command('window-start-drag');
      }}
      onPointerUp={() => { drag.current = null; }} onPointerCancel={() => { drag.current = null; }}>
      <span className="title-bar-title">{title}</span>
    </div>
    <div className="title-bar-actions">
      <button type="button" className="title-btn" onClick={() => command('window-minimize')} aria-label="Minimizar"><Icon name="window-minimize" size={18} /></button>
      <button type="button" className="title-btn" onClick={() => command('window-maximize')} aria-label={maximized ? 'Restaurar janela' : 'Maximizar'}><Icon name={maximized ? 'window-restore' : 'window-maximize'} size={18} /></button>
      <button type="button" className="title-btn close" onClick={() => command('window-close')} aria-label="Fechar"><Icon name="close" size={20} /></button>
    </div>
  </header>;
}
