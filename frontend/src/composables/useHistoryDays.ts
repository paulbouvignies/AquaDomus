import { computed } from 'vue'
import { useHistoryStore } from '@/stores/history'
import { useSchedulesStore } from '@/stores/schedules'
import type { HistoryEntry } from '@/api/types'
import type { HistoryRow } from '@/components/HistoryRows.vue'
import { formatDay, inDays } from '@/utils/dates'
import { formatDuration, formatMm } from '@/utils/durations'

// Arrosages et annulations mélangés, du plus récent au plus ancien, par jour
export function useHistoryDays() {
  const history = useHistoryStore()
  const programs = useSchedulesStore()

  function origin(e: HistoryEntry) {
    if (e.trigger === 'manual') return 'Lancé à la main'
    const name = programs.schedules.find(s => s.id === e.scheduleId)?.name
    return name ? `Programme ${name}` : 'Programme supprimé'
  }

  function label(date: string) {
    if (date === inDays(0)) return "Aujourd'hui"
    if (date === inDays(-1)) return 'Hier'
    const day = formatDay(date)
    return day.charAt(0).toUpperCase() + day.slice(1)
  }

  return computed(() => {
    const rows: HistoryRow[] = [
      ...history.runs.map(e => ({
        at: e.startedAt, title: e.zoneName, detail: origin(e), value: formatDuration(e.duration),
      })),
      ...history.skips.map(s => ({
        at: s.skippedAt, title: s.scheduleName, value: 'Annulé',
        detail: `${formatMm(s.rainMeasured ?? 0)} de pluie prévus, seuil ${formatMm(s.threshold)}`,
      })),
    ].sort((a, b) => b.at.localeCompare(a.at))

    const groups = new Map<string, HistoryRow[]>()
    for (const r of rows) {
      const day = r.at.slice(0, 10)
      groups.set(day, [...(groups.get(day) ?? []), r])
    }
    return [...groups].map(([date, items]) => ({ date, label: label(date), items }))
  })
}
