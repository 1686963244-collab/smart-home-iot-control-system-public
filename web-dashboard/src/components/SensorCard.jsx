export default function SensorCard({
  icon: Icon,
  label,
  value,
  unit,
  tone = 'normal',
  footer,
  comingSoon = false
}) {
  return (
    <article className={`sensor-card sensor-card--${tone}`}>
      <div className="sensor-card__header">
        <div className="sensor-card__icon" aria-hidden="true">
          {Icon ? <Icon size={22} strokeWidth={1.9} /> : null}
        </div>
        <span>{label}</span>
      </div>

      <div className="sensor-card__value">
        {comingSoon ? (
          <span className="sensor-card__placeholder">Coming soon</span>
        ) : (
          <>
            <span>{value}</span>
            {unit ? <small>{unit}</small> : null}
          </>
        )}
      </div>

      {footer ? <p className="sensor-card__footer">{footer}</p> : null}
    </article>
  );
}

