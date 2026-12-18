export default function Toggle({ checked, onChange, label, disabled = false }) {
  return <button type="button" className={'switch' + (checked ? ' on' : '')} role="switch" aria-checked={Boolean(checked)}
    aria-label={label} title={label} disabled={disabled} onClick={() => onChange(!checked)}>
    <span className="switch-track" aria-hidden="true"><span className="switch-thumb" /></span>
  </button>;
}
