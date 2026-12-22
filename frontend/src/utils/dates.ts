// Dates locales "YYYY-MM-DD", sans passer par UTC
export function toLocalDate(d: Date): string {
  const p = (n: number) => String(n).padStart(2, '0')
  return `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())}`
}

export function inDays(days: number): string {
  const d = new Date()
  d.setDate(d.getDate() + days)
  return toLocalDate(d)
}

// "2026-08-20" → "jeudi 20 août"
export function formatDay(date: string): string {
  return new Date(`${date}T00:00:00`).toLocaleDateString('fr-FR', { weekday: 'long', day: 'numeric', month: 'long' })
}

// "06:00" → "6 h", "19:30" → "19 h 30"
export function formatTime(time: string): string {
  const [h, m] = time.split(':')
  return m === '00' ? `${Number(h)} h` : `${Number(h)} h ${m}`
}

// Jour relatif : "aujourd'hui", "demain", "mercredi" dans la semaine, sinon "le 20 août"
export function relativeDay(date: string): string {
  if (date === inDays(0)) return "aujourd'hui"
  if (date === inDays(1)) return 'demain'
  const d = new Date(`${date}T00:00:00`)
  return date < inDays(7)
    ? d.toLocaleDateString('fr-FR', { weekday: 'long' })
    : `le ${d.toLocaleDateString('fr-FR', { day: 'numeric', month: 'long' })}`
}

export function daysSince(date: string): number {
  return Math.round((Date.parse(`${inDays(0)}T00:00:00Z`) - Date.parse(`${date}T00:00:00Z`)) / 86_400_000)
}
