<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import { storeToRefs } from 'pinia'
import { Minus, Plus } from 'lucide-vue-next'
import { useSchedulesStore } from '@/stores/schedules'
import { useZonesStore } from '@/stores/zones'
import PageHeader from '@/components/PageHeader.vue'
import AppToggle from '@/components/AppToggle.vue'
import type { Schedule } from '@/api/types'
import { formatTime } from '@/utils/dates'
import { formatMm, seasonal } from '@/utils/durations'

type Form = Omit<Schedule, 'id' | 'lastRun' | 'lastSkip'>

const route = useRoute()
const router = useRouter()
const programs = useSchedulesStore()
const { zones, seasonPercent } = storeToRefs(useZonesStore())

const id = route.params.id ? Number(route.params.id) : null
const ZONE_IDS = [1, 2, 3, 4]
const DAYS = [
  { day: 1, letter: 'L', name: 'Lundi' }, { day: 2, letter: 'M', name: 'Mardi' },
  { day: 3, letter: 'M', name: 'Mercredi' }, { day: 4, letter: 'J', name: 'Jeudi' },
  { day: 5, letter: 'V', name: 'Vendredi' }, { day: 6, letter: 'S', name: 'Samedi' },
  { day: 0, letter: 'D', name: 'Dimanche' },
]

const form = ref<Form | null>(null)
const problem = ref('')
const busy = ref(false)
const confirmDelete = ref(false)

onMounted(async () => {
  if (id === null) {
    form.value = {
      name: '', enabled: true, days: [1, 3, 5], time: '06:00',
      zones: ZONE_IDS.map(z => ({ id: z, duration: 0 })), rainSkip: true, rainThreshold: 5,
    }
    return
  }
  try {
    await programs.fetchSchedules()
  } catch (e) {
    console.error('fetchSchedules error:', e)
    problem.value = 'Programme indisponible. Le contrôleur ne répond pas.'
    return
  }
  const s = programs.schedules.find(x => x.id === id)
  if (!s) {
    problem.value = "Ce programme n'existe plus."
    return
  }
  form.value = {
    name: s.name, enabled: s.enabled, days: [...s.days], time: s.time,
    zones: ZONE_IDS.map(z => ({ id: z, duration: s.zones.find(x => x.id === z)?.duration ?? 0 })),
    rainSkip: s.rainSkip, rainThreshold: s.rainThreshold,
  }
})

function zoneName(zone: number) {
  return zones.value.find(z => z.id === zone)?.name ?? `Zone ${zone}`
}

function toggleDay(day: number) {
  const f = form.value!
  f.days = f.days.includes(day) ? f.days.filter(d => d !== day) : [...f.days, day]
}

function stepThreshold(delta: number) {
  const f = form.value!
  f.rainThreshold = Math.max(1, Math.min(50, f.rainThreshold + delta))
}

// Ce qui empêcherait le programme d'arroser, ou '' si tout est rempli
const missing = computed(() => {
  const f = form.value
  if (!f) return ''
  if (!f.name.trim()) return 'Donnez un nom au programme.'
  if (!f.time) return 'Choisissez une heure de début.'
  if (!f.days.length) return 'Choisissez au moins un jour.'
  if (!f.zones.some(z => z.duration > 0)) return 'Donnez une durée à au moins une zone.'
  return ''
})

const summary = computed(() => {
  const f = form.value
  if (!f || missing.value) return missing.value
  const pct = seasonPercent.value
  const total = Math.round(f.zones.reduce((sum, z) => sum + seasonal(z.duration, pct), 0) / 60)
  const [h = 0, m = 0] = f.time.split(':').map(Number)
  const end = h * 60 + m + total
  const p = (n: number) => String(n).padStart(2, '0')
  const season = pct === 100 ? '' : ` avec la saison à ${pct} %`
  return `${total} min d'arrosage${season}, fin à ${formatTime(`${p(Math.floor(end / 60) % 24)}:${p(end % 60)}`)}.`
})

async function submit(action: () => Promise<void>, failure: string) {
  busy.value = true
  try {
    await action()
    router.push('/programmes')
  } catch (e) {
    console.error('schedule error:', e)
    alert(`${failure} Vérifiez la connexion, puis réessayez.`)
  } finally {
    busy.value = false
  }
}

function save() {
  const f = form.value
  if (!f || missing.value) return
  const body = { ...f, name: f.name.trim() }
  submit(() => id === null ? programs.create(body) : programs.update(id, body), "Le programme n'a pas été enregistré.")
}

function remove() {
  submit(() => programs.remove(id!), "Le programme n'a pas été supprimé.")
}
</script>

<template>
  <div>
    <PageHeader :title="id === null ? 'Nouveau programme' : 'Modifier le programme'" back="/programmes" />

    <p v-if="problem" class="py-16 text-center">{{ problem }}</p>
    <p v-else-if="!form" class="py-20 text-center text-sub">Chargement…</p>

    <form v-else @submit.prevent="save" class="flex flex-col gap-5 lg:grid lg:grid-cols-2 lg:gap-x-[72px] lg:gap-y-8 lg:items-start lg:grid-rows-[auto_1fr]">
      <div class="flex flex-col gap-5 lg:gap-8">
        <div class="flex gap-3">
          <label class="flex-1 min-w-0 text-[15px] font-semibold">Nom
            <input v-model="form.name" type="text" placeholder="Matin gazon" class="field mt-1.5" />
          </label>
          <label class="w-32 shrink-0 text-[15px] font-semibold">Début
            <input v-model="form.time" type="time" class="field mt-1.5 px-2.5" />
          </label>
        </div>

        <div role="group" aria-label="Jours" class="flex gap-1.5">
          <button
            v-for="d in DAYS" :key="d.day" type="button" :aria-label="d.name" :aria-pressed="form.days.includes(d.day)" @click="toggleDay(d.day)"
            class="chip flex-1 min-w-0 h-11"
          >{{ d.letter }}</button>
        </div>
      </div>

      <div class="flex flex-col gap-3 lg:col-start-2 lg:row-start-1 lg:row-span-2">
        <div v-for="z in form.zones" :key="z.id">
          <div class="flex justify-between gap-3 text-lg">
            <label :for="`zone-${z.id}`" class="font-semibold truncate">{{ zoneName(z.id) }}</label>
            <span class="shrink-0">{{ z.duration ? `${Math.round(z.duration / 60)} min` : 'Non' }}</span>
          </div>
          <input
            :id="`zone-${z.id}`" type="range" min="0" max="40" step="1" :value="Math.round(z.duration / 60)"
            :aria-valuetext="z.duration ? `${Math.round(z.duration / 60)} minutes` : `Pas d'arrosage`"
            @input="z.duration = Number(($event.target as HTMLInputElement).value) * 60"
          />
        </div>
      </div>

      <div class="lg:col-start-1 lg:row-start-2">
        <div class="flex items-center justify-between gap-3">
          <div>
            <p class="font-semibold">Ne pas arroser s'il va pleuvoir</p>
            <p class="text-[15px] text-sub">{{ form.rainSkip ? `Dès ${formatMm(form.rainThreshold)} prévus sous 24 h` : 'La pluie prévue est ignorée' }}</p>
          </div>
          <AppToggle v-model="form.rainSkip" aria-label="Ne pas arroser s'il va pleuvoir" />
        </div>
        <div v-if="form.rainSkip" class="flex items-center gap-2 mt-2">
          <span class="mr-auto">Seuil de pluie</span>
          <button type="button" @click="stepThreshold(-0.5)" aria-label="Baisser le seuil" class="chip w-11 h-11 flex items-center justify-center"><Minus class="w-5 h-5" aria-hidden="true" /></button>
          <span class="w-16 text-center font-semibold">{{ formatMm(form.rainThreshold) }}</span>
          <button type="button" @click="stepThreshold(0.5)" aria-label="Monter le seuil" class="chip w-11 h-11 flex items-center justify-center"><Plus class="w-5 h-5" aria-hidden="true" /></button>
        </div>
      </div>

      <div class="sticky bottom-0 -mx-5 px-5 pt-3 pb-5 bg-surface flex flex-col gap-3 lg:col-span-2 lg:mx-0 lg:px-0 lg:pt-5 lg:border-t lg:border-line lg:flex-row lg:items-center lg:justify-between">
        <p aria-live="polite" class="text-center font-semibold lg:text-left lg:text-lg">{{ summary }}</p>
        <button type="submit" :disabled="!!missing || busy" class="btn-main h-14 lg:px-10">Enregistrer</button>
      </div>

      <div v-if="id !== null" class="text-center lg:text-left lg:max-w-md">
        <button v-if="!confirmDelete" type="button" @click="confirmDelete = true" class="btn text-alert hover:bg-soft">Supprimer le programme</button>
        <div v-else class="flex gap-3">
          <button type="button" @click="confirmDelete = false" class="btn-quiet flex-1">Garder</button>
          <button type="button" @click="remove" :disabled="busy" class="btn bg-alert text-on flex-1 not-disabled:hover:bg-alert/85">Supprimer définitivement</button>
        </div>
      </div>
    </form>
  </div>
</template>
