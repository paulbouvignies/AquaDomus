<script setup lang="ts">
import { onMounted, ref } from 'vue'
import { storeToRefs } from 'pinia'
import { useSchedulesStore } from '@/stores/schedules'
import { useZonesStore } from '@/stores/zones'
import PageHeader from '@/components/PageHeader.vue'
import AppToggle from '@/components/AppToggle.vue'
import type { Schedule } from '@/api/types'
import { formatDay, inDays } from '@/utils/dates'
import { formatDuration, formatMm } from '@/utils/durations'

const programs = useSchedulesStore()
const zonesStore = useZonesStore()
const { schedules, loading } = storeToRefs(programs)
const { zones, resumeOn, seasonPercent } = storeToRefs(zonesStore)

const failed = ref(false)
async function load() {
  try {
    await programs.fetchSchedules()
    failed.value = false
  } catch (e) {
    console.error('fetchSchedules error:', e)
    failed.value = true
  }
}
onMounted(load)

// Lundi en premier ; 0 = dimanche dans l'API
const WEEK = [
  { day: 1, letter: 'L', name: 'lundi' }, { day: 2, letter: 'M', name: 'mardi' },
  { day: 3, letter: 'M', name: 'mercredi' }, { day: 4, letter: 'J', name: 'jeudi' },
  { day: 5, letter: 'V', name: 'vendredi' }, { day: 6, letter: 'S', name: 'samedi' },
  { day: 0, letter: 'D', name: 'dimanche' },
]

function zoneSummary(s: Schedule) {
  return s.zones.filter(z => z.duration > 0)
    .map(z => `${zones.value.find(x => x.id === z.id)?.name ?? `Zone ${z.id}`} ${formatDuration(z.duration)}`)
    .join(', ')
}

// Le dernier passage prévu a-t-il été annulé ? (dates ISO : comparables en texte)
function lastWasCancelled(s: Schedule) {
  return !!s.lastSkip && (!s.lastRun || s.lastSkip > s.lastRun)
}

async function toggle(s: Schedule) {
  try {
    await programs.toggleEnabled(s.id)
  } catch (e) {
    console.error('toggle error:', e)
    alert("Le programme n'a pas été modifié. Vérifiez la connexion, puis réessayez.")
  }
}

// ── Pause ──
const pauseOpen = ref(false)
const pauseBusy = ref(false)
const tomorrow = inDays(1)
const pauseDate = ref(inDays(7))

async function setPause(date: string | null) {
  pauseBusy.value = true
  try {
    if (date) await zonesStore.pause(date)
    else await zonesStore.resume()
    pauseOpen.value = false
  } catch (e) {
    console.error('pause error:', e)
    alert("La pause n'a pas été modifiée. Vérifiez la date et la connexion, puis réessayez.")
  } finally {
    pauseBusy.value = false
  }
}

const month = new Date().toLocaleDateString('fr-FR', { month: 'long' })
</script>

<template>
  <div>
    <PageHeader title="Programmes" />

    <div v-if="failed" class="py-16 text-center">
      <p>Programmes indisponibles. Le contrôleur ne répond pas.</p>
      <button type="button" @click="load" class="btn-main mt-4">Réessayer</button>
    </div>
    <p v-else-if="loading && !schedules.length" class="py-20 text-center text-sub">Chargement…</p>

    <div v-else class="flex flex-col gap-4 lg:grid lg:grid-cols-[minmax(0,1fr)_300px] lg:gap-14 lg:items-start">
      <p v-if="!schedules.length" class="py-8 text-sub lg:py-0 lg:text-lg">Aucun programme. Créez-en un pour arroser automatiquement, aux jours et à l'heure de votre choix.</p>

      <ul v-else class="lg:-mt-4">
        <li v-for="s in schedules" :key="s.id" class="relative flex items-start gap-3 border-b border-line lg:items-center">
          <RouterLink
            :to="`/programmes/${s.id}`"
            class="flex-1 min-w-0 py-4 transition-colors hover:text-water lg:grid lg:grid-cols-[96px_minmax(0,1fr)] xl:grid-cols-[96px_minmax(0,1fr)_auto] lg:gap-x-5 xl:items-center lg:py-6"
            :class="{ 'text-sub': !s.enabled || resumeOn }"
          >
            <p class="text-4xl font-semibold tracking-tight">{{ s.time.replace(/^0/, '') }}</p>
            <div class="min-w-0">
              <p class="mt-1 text-lg font-semibold truncate max-lg:pr-16 lg:mt-0">{{ s.name }}</p>
              <p class="text-sub">{{ zoneSummary(s) }}</p>
              <p class="text-sub">{{ s.rainSkip ? `Annulé dès ${formatMm(s.rainThreshold)} de pluie prévue` : "Arrose même s'il pleut" }}</p>
              <p v-if="lastWasCancelled(s)" class="text-ink font-semibold">Dernier arrosage annulé par la pluie</p>
            </div>
            <p class="sr-only">Jours : {{ WEEK.filter(d => s.days.includes(d.day)).map(d => d.name).join(', ') }}</p>
            <div aria-hidden="true" class="flex gap-1 mt-3 lg:col-start-2 xl:col-start-3 xl:mt-0">
              <span
                v-for="d in WEEK" :key="d.day"
                class="w-8 h-8 rounded-full flex items-center justify-center text-sm"
                :class="s.days.includes(d.day) ? 'bg-fill text-ink font-bold' : 'text-sub'"
              >{{ d.letter }}</span>
            </div>
          </RouterLink>
          <AppToggle
            :model-value="s.enabled" @update:model-value="toggle(s)" :aria-label="`Activer ${s.name}`"
            class="max-lg:absolute max-lg:right-0 max-lg:top-4"
          />
        </li>
      </ul>

      <div class="flex flex-col gap-4 lg:gap-6">
        <template v-if="schedules.length">
          <div v-if="resumeOn" class="flex items-center justify-between gap-3 lg:flex-col lg:items-stretch">
            <p>En pause, reprise {{ formatDay(resumeOn) }}</p>
            <button type="button" @click="setPause(null)" :disabled="pauseBusy" class="btn-main shrink-0">Reprendre</button>
          </div>
          <form v-else-if="pauseOpen" @submit.prevent="setPause(pauseDate)" class="flex flex-col gap-3 p-4 rounded-2xl bg-soft">
            <label class="font-semibold">Reprendre les programmes le
              <input v-model="pauseDate" type="date" :min="tomorrow" required class="field mt-1.5" />
            </label>
            <p class="text-sm text-sub">D'ici là, aucun programme ne démarre. L'arrosage à la main reste possible.</p>
            <div class="flex flex-wrap gap-3">
              <button type="button" @click="pauseOpen = false" class="btn-quiet flex-auto">Annuler</button>
              <button type="submit" :disabled="pauseBusy || !pauseDate || pauseDate < tomorrow" class="btn-main flex-auto">Mettre en pause</button>
            </div>
          </form>
          <div v-else class="flex items-center justify-between gap-3 lg:flex-col lg:items-stretch">
            <RouterLink to="/parametres" class="py-2 transition-colors hover:text-water">Durées à {{ seasonPercent }} % en {{ month }}</RouterLink>
            <button type="button" @click="pauseOpen = true" class="btn-quiet shrink-0">Mettre en pause</button>
          </div>
        </template>

        <RouterLink to="/programmes/nouveau" class="btn-main lg:order-first">Nouveau programme</RouterLink>
      </div>
    </div>
  </div>
</template>
