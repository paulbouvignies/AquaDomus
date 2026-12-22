<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'
import { onBeforeRouteLeave } from 'vue-router'
import { storeToRefs } from 'pinia'
import { api } from '@/api/client'
import type { Config } from '@/api/types'
import { useZonesStore } from '@/stores/zones'
import { useTheme } from '@/composables/useTheme'
import type { ThemeMode } from '@/composables/useTheme'
import PageHeader from '@/components/PageHeader.vue'
import SettingsRow from '@/components/SettingsRow.vue'

const { mode: themeMode, setMode } = useTheme()
const { connected } = storeToRefs(useZonesStore())

const THEMES: { value: ThemeMode; label: string }[] = [
  { value: 'light', label: 'Clair' },
  { value: 'dark', label: 'Sombre' },
  { value: 'auto', label: "Comme l'appareil" },
]
const TIMEZONES = ['Europe/Paris', 'Europe/London', 'Europe/Berlin', 'America/New_York', 'America/Los_Angeles']
const MONTHS = ['Janvier', 'Février', 'Mars', 'Avril', 'Mai', 'Juin', 'Juillet', 'Août', 'Septembre', 'Octobre', 'Novembre', 'Décembre']
// Valeurs mensuelles conseillées : besoins en eau en Provence
const ADVISED_MONTHS = [30, 30, 50, 50, 70, 100, 100, 100, 70, 50, 20, 20]

const isMock = import.meta.env.VITE_MOCK_API === 'true'
const config = ref<Config | null>(null)
const months = ref<number[]>([])
const month = ref(new Date().getMonth())
const failed = ref(false)
const saving = ref(false)
const saved = ref(false)
const importing = ref(false)
const importDone = ref(false)

// ── Saison ──
const current = computed(() => months.value[month.value] ?? 100)
const tallest = computed(() => Math.max(100, ...months.value))
const example = computed(() => `10 min deviennent ${Math.max(1, Math.round(current.value / 10))} min`)

// ── Chargement et enregistrement ──
const state = () => JSON.stringify([config.value, months.value])
const initial = ref('')
const dirty = computed(() => !!config.value && state() !== initial.value)

async function loadConfig() {
  try {
    // Copie : modifier le formulaire ne doit pas toucher les données d'origine
    const c: Config = JSON.parse(JSON.stringify(await api.getConfig()))
    const s = c.season
    months.value = MONTHS.map((_, i) => (s?.monthly ? s.months?.[i] : s?.percent) ?? 100)
    config.value = c
    initial.value = state()
    failed.value = false
  } catch (e) {
    console.error('loadConfig error:', e)
    failed.value = true
  }
}
onMounted(loadConfig)
onBeforeRouteLeave(() => !dirty.value || confirm('Quitter sans enregistrer les réglages modifiés ?'))

async function save() {
  if (!config.value) return
  saving.value = true
  try {
    const first = months.value[0] ?? 100
    const monthly = months.value.some(m => m !== first)
    const sent = state()
    await api.saveConfig({
      ...config.value,
      season: { monthly, percent: monthly ? config.value.season?.percent ?? 100 : first, months: months.value },
    })
    initial.value = sent
    saved.value = true
    setTimeout(() => { saved.value = false }, 2500)
  } catch (e) {
    console.error('saveConfig error:', e)
    alert("Les réglages n'ont pas été enregistrés. Vérifiez la connexion, puis réessayez.")
  } finally {
    saving.value = false
  }
}

async function exportBackup() {
  const [cfg, schedules] = await Promise.all([api.getConfig(), api.getSchedules()])
  const payload = JSON.stringify({ exportedAt: new Date().toISOString(), version: '1', config: cfg, schedules }, null, 2)
  const a = Object.assign(document.createElement('a'), {
    href: URL.createObjectURL(new Blob([payload], { type: 'application/json' })),
    download: `aquadomus-${new Date().toISOString().slice(0, 10)}.json`,
  })
  a.click()
  URL.revokeObjectURL(a.href)
}

async function importBackup(e: Event) {
  const file = (e.target as HTMLInputElement).files?.[0]
  if (!file) return
  importing.value = true
  try {
    const backup = JSON.parse(await file.text())
    if (!backup.config) throw new Error('Format invalide')

    // 1. Config
    await api.saveConfig(backup.config)
    await loadConfig()

    // 2. Programmes — supprime tout puis recrée depuis la sauvegarde
    if (Array.isArray(backup.schedules)) {
      const existing = await api.getSchedules()
      await Promise.all(existing.map(s => api.deleteSchedule(s.id)))
      for (const s of backup.schedules) {
        const { id: _id, lastRun: _lr, lastSkip: _ls, ...body } = s
        await api.createSchedule(body)
      }
    }

    importDone.value = true
    setTimeout(() => { importDone.value = false }, 2500)
  } catch (err) {
    console.error('importBackup error:', err)
    alert("L'import a échoué. Vérifiez le fichier, puis contrôlez vos programmes avant de réessayer.")
  } finally {
    importing.value = false
    ;(e.target as HTMLInputElement).value = ''
  }
}
</script>

<template>
  <div class="max-w-2xl mx-auto">
    <PageHeader title="Réglages" back="/" />

    <div v-if="failed" class="py-16 text-center">
      <p>Réglages indisponibles. Le contrôleur ne répond pas.</p>
      <button type="button" @click="loadConfig" class="btn-main mt-4">Réessayer</button>
    </div>
    <p v-else-if="!config" class="py-20 text-center text-sub">Chargement…</p>

    <form v-else @submit.prevent="save" class="flex flex-col gap-6">
      <section class="flex flex-col gap-3">
        <div>
          <h2 class="section-title">Durées selon la saison</h2>
          <p class="text-sub">S'applique à tous les programmes, pas à l'arrosage à la main.</p>
        </div>
        <div role="group" aria-label="Mois" class="flex gap-1">
          <button
            v-for="(v, i) in months" :key="i" type="button" :aria-label="`${MONTHS[i]}, ${v} %`" :aria-pressed="i === month" @click="month = i"
            class="group flex-1 min-w-0 h-[116px] flex flex-col justify-end gap-1"
          >
            <span class="block rounded-md transition-colors" :class="i === month ? 'bg-water' : 'bg-fill group-hover:bg-water/60'" :style="{ height: `${v / tallest * 88}px` }" />
            <span class="text-sm" :class="{ 'font-bold': i === month }">{{ MONTHS[i]!.charAt(0) }}</span>
          </button>
        </div>
        <div>
          <div class="flex justify-between gap-3">
            <label for="season" class="font-semibold">{{ MONTHS[month] }} : {{ current }} %</label>
            <span class="text-sub text-right">{{ example }}</span>
          </div>
          <input id="season" type="range" min="10" max="200" step="5" :value="current" @input="months[month] = Number(($event.target as HTMLInputElement).value)" />
        </div>
        <div class="flex flex-wrap gap-2">
          <button type="button" class="btn-quiet flex-1 basis-40" @click="months = months.map(() => current)">{{ current }} % toute l'année</button>
          <button type="button" class="btn-quiet flex-1 basis-40" @click="months = [...ADVISED_MONTHS]">Valeurs conseillées</button>
        </div>
        <p class="text-sm text-sub">Valeurs conseillées pour la Provence. Une zone n'arrose jamais plus de 40 min.</p>
      </section>

      <div class="border-t border-line">
        <SettingsRow title="Noms des zones" :value="config.zones.map(z => z.name).join(', ')">
          <label v-for="z in config.zones" :key="z.id" class="flex items-center gap-3">
            <span class="w-16 shrink-0 text-sub">Zone {{ z.id }}</span>
            <input v-model="z.name" type="text" class="field" />
          </label>
        </SettingsRow>

        <SettingsRow title="Lieu de la météo" :value="config.weather.city || 'À renseigner'">
          <label class="font-semibold">Ville <input v-model="config.weather.city" type="text" class="field mt-1.5" /></label>
          <div class="flex gap-3">
            <label class="flex-1 min-w-0 font-semibold">Latitude <input v-model.number="config.weather.lat" type="number" step="any" class="field mt-1.5" /></label>
            <label class="flex-1 min-w-0 font-semibold">Longitude <input v-model.number="config.weather.lon" type="number" step="any" class="field mt-1.5" /></label>
          </div>
          <p class="text-sm text-sub">La météo utilise la latitude et la longitude. Le nom de la ville sert de repère.</p>
        </SettingsRow>

        <SettingsRow title="Clé météo" :value="config.weather.apiKey ? 'Enregistrée' : 'À renseigner'">
          <label class="font-semibold">Clé OpenWeatherMap <input v-model.trim="config.weather.apiKey" type="text" autocomplete="off" spellcheck="false" class="field mt-1.5" /></label>
          <p class="text-sm text-sub">Clé gratuite à créer sur openweathermap.org, rubrique « API keys ».</p>
        </SettingsRow>

        <SettingsRow title="Heure" :value="config.timezone">
          <label class="font-semibold">Fuseau horaire
            <select v-model="config.timezone" class="field mt-1.5">
              <option v-for="t in TIMEZONES" :key="t" :value="t">{{ t }}</option>
            </select>
          </label>
          <label class="font-semibold">Serveur de temps (NTP) <input v-model.trim="config.ntpServer" type="text" class="field mt-1.5" /></label>
        </SettingsRow>

        <SettingsRow title="Apparence" :value="THEMES.find(t => t.value === themeMode)?.label ?? ''">
          <div role="group" aria-label="Apparence" class="flex gap-1.5">
            <button
              v-for="t in THEMES" :key="t.value" type="button" :aria-pressed="themeMode === t.value" @click="setMode(t.value)"
              class="chip flex-auto min-h-11 px-2"
            >{{ t.label }}</button>
          </div>
        </SettingsRow>

        <SettingsRow title="Sauvegarde" value="Exporter ou importer">
          <div class="flex flex-wrap gap-3">
            <button type="button" @click="exportBackup" class="btn-quiet flex-1 basis-40">Exporter</button>
            <label class="btn-quiet flex-1 basis-40 cursor-pointer focus-within:outline-3 focus-within:outline-water focus-within:outline-offset-2">
              {{ importDone ? 'Sauvegarde restaurée' : importing ? 'Import en cours…' : 'Importer' }}
              <input type="file" accept=".json" class="sr-only" @change="importBackup" :disabled="importing" />
            </label>
          </div>
          <p class="text-sm text-sub">Importer remplace tous les réglages et programmes actuels. Le fichier contient la clé météo.</p>
        </SettingsRow>
      </div>

      <p class="text-[15px] text-sub">
        {{ isMock ? 'Simulation, sans contrôleur' : connected ? 'Contrôleur connecté' : 'Contrôleur hors ligne' }}. Version 1.0.0.
        Réalisé par <a href="https://bvgns.fr" target="_blank" rel="noopener" class="underline hover:text-ink">bvgns</a>.
      </p>

      <div v-if="dirty || saving || saved" class="sticky bottom-0 -mx-5 px-5 pt-3 pb-5 bg-surface border-t border-line">
        <button type="submit" :disabled="saving || !dirty" class="btn-main w-full h-14" :class="{ 'disabled:opacity-100': saved }">
          {{ dirty ? (saving ? 'Enregistrement…' : 'Enregistrer les réglages') : 'Réglages enregistrés' }}
        </button>
      </div>
    </form>
  </div>
</template>
