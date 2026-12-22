<script setup lang="ts">
import { computed, onMounted } from 'vue'
import { storeToRefs } from 'pinia'
import { useWeatherStore } from '@/stores/weather'
import { useSchedulesStore } from '@/stores/schedules'
import { useZonesStore } from '@/stores/zones'
import PageHeader from '@/components/PageHeader.vue'
import type { Schedule } from '@/api/types'
import { formatMm } from '@/utils/durations'

const store = useWeatherStore()
const { weather, loading } = storeToRefs(store)
const programs = useSchedulesStore()
const zonesStore = useZonesStore()

onMounted(() => Promise.all([
  store.fetchWeather(),
  programs.fetchSchedules().catch(e => console.error('fetchSchedules error:', e)),
]))

// La prévision ne couvre que 24 h : ignorer les programmes plus lointains
function startsWithin24h(s: Schedule) {
  if (zonesStore.resumeOn) return false
  const now = new Date()
  const time = now.toTimeString().slice(0, 5)
  const day = s.time > time ? now.getDay() : (now.getDay() + 1) % 7
  return s.days.includes(day)
}

// Programmes actifs que la pluie prévue annulerait (même règle que le firmware)
const cancelled = computed(() => {
  const rain = weather.value?.rainNext24h ?? 0
  return programs.schedules.filter(s =>
    s.enabled && s.rainSkip && rain >= s.rainThreshold && startsWithin24h(s))
})

// Échelle d'au moins 1 mm : une bruine ne remplit pas le graphe
const maxRain = computed(() => Math.max(1, ...(weather.value?.forecast ?? []).map(f => f.rain ?? 0)))
</script>

<template>
  <div class="max-w-2xl mx-auto">
    <PageHeader title="Météo" back="/" />

    <p v-if="loading && !weather" class="py-20 text-center text-sub">Chargement…</p>

    <p v-else-if="!weather" class="py-8">
      Météo indisponible. Vérifiez la connexion Internet et la clé météo dans
      <RouterLink to="/parametres" class="text-water underline">Réglages</RouterLink>.
      En attendant, les programmes arrosent normalement.
    </p>

    <div v-else class="flex flex-col gap-7">
      <div>
        <p class="text-6xl font-semibold tracking-tight">{{ Math.round(weather.current?.temp ?? 0) }}°</p>
        <p class="mt-2 text-lg font-semibold first-letter:uppercase">{{ weather.current?.description }}</p>
        <p class="text-sub">
          Ressenti {{ Math.round(weather.current?.feelsLike ?? 0) }}°, humidité {{ weather.current?.humidity ?? 0 }} %,
          vent {{ Math.round((weather.current?.windSpeed ?? 0) * 3.6) }} km/h
        </p>
      </div>

      <section>
        <h2 class="section-title">Pluie prévue sous 24 h : {{ formatMm(weather.rainNext24h ?? 0) }}</h2>
        <p class="mb-3 text-sub">{{ cancelled.length ? `Arrosage annulé : ${cancelled.map(s => s.name).join(', ')}.` : "Aucun programme annulé par la pluie." }}</p>
        <ol class="flex gap-1 text-[13px]">
          <li v-for="f in weather.forecast" :key="f.dt" class="flex-1 min-w-0 text-center">
            <p class="h-5 font-semibold">{{ (f.rain ?? 0) > 0 ? f.rain.toLocaleString('fr-FR', { maximumFractionDigits: 1 }) : '' }}</p>
            <div class="h-32 rounded-lg bg-soft flex items-end overflow-hidden">
              <div class="w-full bg-fill" :style="{ height: `${(f.rain ?? 0) > 0 ? Math.max(6, f.rain / maxRain * 100) : 0}%` }" />
            </div>
            <p class="mt-1 text-sub">{{ Number(f.dt.slice(11, 13)) }} h</p>
          </li>
        </ol>
      </section>
    </div>
  </div>
</template>
