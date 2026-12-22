<script setup lang="ts">
import { computed } from 'vue'
import type { HistoryEntry, Zone } from '@/api/types'
import { inDays } from '@/utils/dates'

const props = defineProps<{ runs: HistoryEntry[]; zones: Zone[] }>()

const HISTORY_LIMIT = 50 // MAX_HISTORY du firmware : au-delà, les plus anciens sont effacés

const days = computed(() => Array.from({ length: 7 }, (_, i) => {
  const date = inDays(i - 6)
  const d = new Date(`${date}T00:00:00`)
  return {
    date,
    short: i === 6 ? 'Auj.' : d.toLocaleDateString('fr-FR', { weekday: 'short' }),
    long: i === 6 ? "aujourd'hui" : d.toLocaleDateString('fr-FR', { weekday: 'long' }),
  }
}))

// Historique plein : les jours avant la plus ancienne entrée sont inconnus, pas à zéro
const knownFrom = computed(() =>
  props.runs.length < HISTORY_LIMIT ? '' : props.runs.map(r => r.startedAt.slice(0, 10)).sort()[0] ?? '')

const rows = computed(() => {
  const sums = props.zones.map(z => days.value.map(d => props.runs
    .filter(r => r.zone === z.id && r.startedAt.startsWith(d.date))
    .reduce((total, r) => total + r.duration, 0)))
  const max = Math.max(1, ...sums.flat())
  return props.zones.map((z, i) => ({
    id: z.id,
    name: z.name,
    cells: sums[i]!.map((s, d) => ({
      label: days.value[d]!.date < knownFrom.value ? '?' : !s ? '' : s < 60 ? '<1' : String(Math.round(s / 60)),
      height: s ? Math.max(50, (s / max) * 100) : 0,
      day: days.value[d]!.long,
    })),
  }))
})
</script>

<template>
  <table class="w-[calc(100%+8px)] table-fixed border-separate border-spacing-x-1 border-spacing-y-1.5 -mx-1 text-[13px]">
    <caption class="sr-only">Minutes d'arrosage par zone et par jour, sur 7 jours</caption>
    <colgroup><col class="w-[68px]" /><col v-for="d in days" :key="d.date" /></colgroup>
    <tbody>
      <tr v-for="row in rows" :key="row.id">
        <th scope="row" class="text-left text-[15px] font-semibold truncate">{{ row.name }}</th>
        <td v-for="(c, i) in row.cells" :key="i" class="p-0">
          <div class="h-9 lg:h-12 rounded-lg bg-soft flex items-end overflow-hidden">
            <div v-if="c.label" class="w-full flex items-center justify-center font-semibold" :class="c.height ? 'bg-fill' : 'h-full text-sub'" :style="c.height ? { height: `${c.height}%` } : {}">
              {{ c.label }}<span class="sr-only"> {{ c.label === '?' ? 'inconnu' : 'min' }}, {{ c.day }}</span>
            </div>
          </div>
        </td>
      </tr>
    </tbody>
    <tfoot aria-hidden="true">
      <tr>
        <td />
        <td v-for="(d, i) in days" :key="d.date" class="p-0 text-center" :class="i === 6 ? 'font-bold' : 'text-sub'">{{ d.short }}</td>
      </tr>
    </tfoot>
  </table>
</template>
