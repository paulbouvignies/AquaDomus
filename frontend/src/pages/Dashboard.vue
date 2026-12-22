<script setup lang="ts">
import { computed, onMounted, ref, watch } from 'vue'
import { storeToRefs } from 'pinia'
import { CloudRain, SlidersHorizontal } from 'lucide-vue-next'
import { useZonesStore } from '@/stores/zones'
import { useSchedulesStore } from '@/stores/schedules'
import { useHistoryStore } from '@/stores/history'
import { useHistoryDays } from '@/composables/useHistoryDays'
import ZoneRow from '@/components/ZoneRow.vue'
import WeekChart from '@/components/WeekChart.vue'
import HistoryRows from '@/components/HistoryRows.vue'
import { daysSince, formatDay, formatTime, inDays, relativeDay } from '@/utils/dates'
import { formatDuration, formatMm, seasonal } from '@/utils/durations'

const store = useZonesStore()
const programs = useSchedulesStore()
const history = useHistoryStore()
const { zones, queue, ready, connected, nextSchedule, weatherSummary, resumeOn, seasonPercent } = storeToRefs(store)
const days = useHistoryDays()
const isMock = import.meta.env.VITE_MOCK_API === 'true'

const DURATIONS = [5, 10, 15, 20, 30, 40]
const minutes = ref(10)

const active = computed(() => zones.value.find(z => z.active))
const waiting = computed(() => queue.value.map(id => zoneName(id)))

onMounted(() => programs.fetchSchedules().catch(e => console.error('fetchSchedules error:', e)))
// L'historique change quand une zone se ferme
watch(() => active.value?.id, () => history.fetchHistory(), { immediate: true })

function zoneName(id: number) {
  return zones.value.find(z => z.id === id)?.name ?? `Zone ${id}`
}

const nextAt = computed(() => {
  const at = nextSchedule.value?.at
  return at ? `${relativeDay(at.slice(0, 10))} à ${formatTime(at.slice(11, 16))}` : ''
})

const headline = computed(() => {
  if (active.value) return `${active.value.name} en cours d'arrosage`
  if (resumeOn.value) return 'Programmes en pause'
  if (nextSchedule.value) return `Prochain arrosage ${nextAt.value}`
  return 'Aucun arrosage prévu'
})

const detail = computed(() => {
  if (active.value) {
    return waiting.value.length ? `Ensuite : ${waiting.value.join(', ')}.` : 'La vanne se ferme seule à la fin.'
  }
  const next = nextSchedule.value
  if (resumeOn.value) {
    return `Reprise ${formatDay(resumeOn.value)}.` + (next ? ` Premier arrosage ${nextAt.value}.` : '')
  }
  if (!next) return 'Aucun programme actif.'
  const steps = programs.schedules.find(s => s.id === next.id)?.zones
    .filter(z => z.duration > 0)
    .map(z => `${zoneName(z.id)} ${formatDuration(seasonal(z.duration, seasonPercent.value))}`)
  return steps?.length ? `${next.name} : ${steps.join(', puis ')}.` : next.name
})

const weatherLine = computed(() => {
  const w = weatherSummary.value
  if (!w) return 'Météo indisponible. Les programmes arrosent normalement.'
  const rain = w.rainNext24h >= 0.1 ? `${formatMm(w.rainNext24h)} de pluie prévus.` : 'pas de pluie prévue.'
  const next = nextSchedule.value
  const effect = !next || active.value || resumeOn.value || w.rainNext24h < 0.1 ? '' : next.skipped ? ' Arrosage annulé.' : ' Arrosage maintenu.'
  return `${Math.round(w.temp)}°, ${rain}${effect}`
})

// Dernier arrosage de chaque zone
const lastRuns = computed(() => {
  const out: Record<number, string> = {}
  for (const z of zones.value) {
    const last = history.runs.filter(r => r.zone === z.id).sort((a, b) => b.startedAt.localeCompare(a.startedAt))[0]
    if (!last) { out[z.id] = 'Aucun arrosage récent'; continue }
    const n = daysSince(last.startedAt.slice(0, 10))
    const when = n <= 0 ? `Aujourd'hui à ${formatTime(last.startedAt.slice(11, 16))}` : n === 1 ? 'Hier' : `Il y a ${n} jours`
    out[z.id] = `${when}, ${formatDuration(last.duration)}`
  }
  return out
})

const today = computed(() => days.value.find(d => d.date === inDays(0))?.items ?? [])
</script>

<template>
  <header class="lg:hidden flex items-center pt-3 mb-3">
    <span class="text-[17px] font-bold">AquaDomus</span>
    <span v-if="isMock" class="ml-3 text-sm text-sub">Simulation</span>
    <RouterLink to="/parametres" aria-label="Réglages" class="icon-link ml-auto -mr-2">
      <SlidersHorizontal class="w-[22px] h-[22px]" aria-hidden="true" />
    </RouterLink>
  </header>

  <p v-if="!ready" class="py-20 text-center text-sub">{{ connected ? 'Chargement…' : 'En attente du contrôleur…' }}</p>

  <div v-else class="lg:grid lg:grid-cols-[minmax(0,1fr)_380px] lg:gap-[72px] lg:items-start">
    <div class="flex flex-col gap-5 lg:gap-6">
      <div aria-live="polite">
        <h1 class="text-[28px] lg:text-[40px] leading-tight font-bold tracking-tight text-balance">{{ headline }}</h1>
        <p class="mt-2 text-sub">{{ detail }}</p>
      </div>

      <RouterLink to="/meteo" class="flex items-center gap-3 -my-2 py-2 text-[15px] text-sub transition-colors hover:text-ink">
        <CloudRain class="w-[22px] h-[22px] shrink-0 text-water" aria-hidden="true" />
        <span>{{ weatherLine }}</span>
      </RouterLink>

      <ul aria-label="Zones" class="flex flex-col gap-1.5 lg:gap-2">
        <ZoneRow
          v-for="z in zones" :key="z.id"
          :zone="z" :busy="!!active" :waiting="queue.includes(z.id)" :series="queue.length > 0" :last="lastRuns[z.id] ?? ''"
          @start="store.turnOn(z.id, minutes * 60)" @stop="store.turnOff(z.id)"
        />
      </ul>

      <button v-if="active" type="button" @click="store.stopAll()" class="w-full h-[60px] rounded-2xl bg-alert text-on text-lg font-bold transition-colors hover:bg-alert/85">
        Tout arrêter
      </button>
      <div v-else class="flex flex-col gap-2">
        <p id="duration" class="text-[15px] font-semibold">Durée, en minutes</p>
        <div role="group" aria-labelledby="duration" class="flex gap-1.5">
          <button
            v-for="m in DURATIONS" :key="m" type="button" :aria-pressed="m === minutes" @click="minutes = m"
            class="chip flex-1 min-w-0 h-11"
          >{{ m }}</button>
        </div>
        <button type="button" @click="store.runAll(minutes * 60)" class="btn-quiet mt-2">Tout arroser, {{ minutes }} min par zone</button>
      </div>
    </div>

    <aside class="hidden lg:flex flex-col gap-8">
      <section>
        <h2 class="section-title mb-3">Minutes d'arrosage, 7 derniers jours</h2>
        <WeekChart :runs="history.runs" :zones="zones" />
      </section>
      <section>
        <h2 class="section-title">Aujourd'hui</h2>
        <HistoryRows v-if="today.length" :rows="today" />
        <p v-else class="mt-1 text-sub">Aucun arrosage pour l'instant.</p>
      </section>
    </aside>
  </div>
</template>
