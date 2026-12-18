import { useEffect } from 'react';
export default function useDialog(ref, onClose, enabled = true) {
  useEffect(() => {
    if (!enabled) return;
    const previous = document.activeElement, dialog = ref.current;
    const background = [...document.querySelectorAll('.shell > .sidebar, .shell > .content > .topbar, .shell > .content > .scroll')];
    const prior = background.map((node) => node.inert);
    background.forEach((node) => { node.inert = true; });
    const selector = 'button:not(:disabled), a[href], input:not(:disabled), select:not(:disabled), summary, [tabindex="0"]';
    const focusable = () => [...dialog.querySelectorAll(selector)].filter((node) => node.getClientRects().length && !node.closest('details:not([open]) > :not(summary)'));
    (dialog.querySelector('[data-dialog-close]') || focusable()[0] || dialog).focus();
    const onKey = (event) => {
      if (event.key === 'Escape') { event.preventDefault(); onClose(); }
      if (event.key !== 'Tab') return;
      const items = focusable(), first = items[0], last = items.at(-1);
      if (!first) { event.preventDefault(); dialog.focus(); }
      else if (event.shiftKey && (document.activeElement === first || document.activeElement === dialog)) { event.preventDefault(); last.focus(); }
      else if (!event.shiftKey && document.activeElement === last) { event.preventDefault(); first.focus(); }
    };
    document.addEventListener('keydown', onKey);
    return () => {
      document.removeEventListener('keydown', onKey);
      background.forEach((node, index) => { node.inert = prior[index]; });
      if (previous?.isConnected) previous.focus();
    };
  }, [ref, onClose, enabled]);
}
