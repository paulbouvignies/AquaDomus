const MAX_ZONE = 2400 // 40 min, comme MAX_ZONE_DURATION dans le firmware

// Durée réellement arrosée après l'ajustement saisonnier (même calcul que le firmware)
export function seasonal(seconds: number, percent: number): number {
  return seconds > 0 ? Math.min(MAX_ZONE, Math.max(1, Math.floor(seconds * percent / 100))) : 0
}

export function formatDuration(seconds: number): string {
  return seconds < 60 ? `${seconds} s` : `${Math.round(seconds / 60)} min`
}

export function formatMm(mm: number): string {
  return `${mm.toLocaleString('fr-FR', { maximumFractionDigits: 1 })} mm`
}
