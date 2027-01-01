interface HardwareToggleProps
{
  label: string;
  active: boolean;
  onToggle: () => void;
  className?: string;
}

/** Tactile chassis rocker switch with an illuminated amber status LED. */
export function HardwareToggle ({ label, active, onToggle, className }: HardwareToggleProps)
{
  const classes = `hw-toggle${active ? ' active' : ''}${className ? ` ${className}` : ''}`;

  return (
    <button
      type="button"
      role="switch"
      aria-checked={active}
      className={classes}
      onClick={onToggle}
    >
      <span className="hw-toggle-led" aria-hidden="true" />
      <span className="hw-toggle-copy">
        <span className="hw-toggle-label">{label}</span>
        <span className="hw-toggle-state">{active ? 'ON' : 'OFF'}</span>
      </span>
    </button>
  );
}
