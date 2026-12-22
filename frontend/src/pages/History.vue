<script setup lang="ts">
import { onMounted } from 'vue'
import { storeToRefs } from 'pinia'
import { useHistoryStore } from '@/stores/history'
import { useSchedulesStore } from '@/stores/schedules'
import { useZonesStore } from '@/stores/zones'
import { useHistoryDays } from '@/composables/useHistoryDays'
import PageHeader from '@/components/PageHeader.vue'
import WeekChart from '@/components/WeekChart.vue'
import HistoryRows from '@/components/HistoryRows.vue'

const history = useHistoryStore()
const programs = useSchedulesStore()
const { runs, loading, failed } = storeToRefs(history)
const { zones } = storeToRefs(useZonesStore())
const days = useHistoryDays()

function load() {
  history.fetchHistory()
  programs.fetchSchedules().catch(e => console.error('fetchSchedules error:', e))
}
onMounted(load)
</script>

<template>
  <PageHeader title="Historique" />

  <div v-if="failed" class="py-16 text-center">
    <p>Historique indisponible. Le contrôleur ne répond pas.</p>
    <button type="button" @click="load" class="btn-main mt-4">Réessayer</button>
  </div>
  <p v-else-if="loading && !days.length" class="py-20 text-center text-sub">Chargement…</p>
  <p v-else-if="!days.length" class="py-16 text-center text-sub">Aucun arrosage enregistré. Les prochains apparaîtront ici.</p>

  <div v-else class="lg:grid lg:grid-cols-2 lg:gap-[72px] lg:items-start">
    <section class="mb-5">
      <h2 class="mb-2 text-sub">Minutes d'arrosage, 7 derniers jours</h2>
      <WeekChart :runs="runs" :zones="zones" />
    </section>
    <div class="flex flex-col gap-5">
      <section v-for="d in days" :key="d.date">
        <h2 class="section-title">{{ d.label }}</h2>
        <HistoryRows :rows="d.items" />
      </section>
      <p class="text-sm text-sub">Le contrôleur garde les 50 derniers arrosages et les 20 dernières annulations.</p>
    </div>
  </div>
</template>
