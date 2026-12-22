<script setup lang="ts">
import { onMounted, onUnmounted } from 'vue'
import { RouterView, useRoute } from 'vue-router'
import { storeToRefs } from 'pinia'
import { CalendarDays, ChartColumn, Droplet, TriangleAlert } from 'lucide-vue-next'
import { useZonesStore } from '@/stores/zones'
import { useTheme } from '@/composables/useTheme'

useTheme() // initialise le thème dès le montage de l'app

const store = useZonesStore()
const { connected } = storeToRefs(store)
const route = useRoute()
const isMock = import.meta.env.VITE_MOCK_API === 'true'

onMounted(() => store.startPolling(2000))
onUnmounted(() => store.stopPolling())

const tabs = [
  { to: '/',           icon: Droplet,      label: 'Accueil' },
  { to: '/programmes', icon: CalendarDays, label: 'Programmes' },
  { to: '/historique', icon: ChartColumn,  label: 'Historique' },
]
const links = [...tabs, { to: '/parametres', label: 'Réglages' }]

function isCurrent(to: string) {
  return to === '/' ? route.path === '/' : route.path.startsWith(to)
}
</script>

<template>
  <div class="min-h-dvh flex flex-col">
    <!-- Menu ordinateur -->
    <header class="hidden lg:flex items-center gap-8 px-10 py-4 border-b border-line">
      <span class="text-lg font-bold">AquaDomus</span>
      <span class="mr-auto text-sm text-sub">{{ isMock ? 'Simulation' : '' }}</span>
      <nav aria-label="Navigation" class="flex gap-7">
        <RouterLink
          v-for="l in links" :key="l.to" :to="l.to"
          class="min-h-11 flex items-center transition-colors"
          :class="isCurrent(l.to) ? 'font-bold text-water' : 'font-medium hover:text-water'"
        >{{ l.label }}</RouterLink>
      </nav>
    </header>

    <div
      v-if="!connected" role="alert"
      class="flex items-center gap-3 px-5 py-3 bg-alert text-on font-semibold"
    >
      <TriangleAlert class="w-5 h-5 shrink-0" aria-hidden="true" />
      <p>Contrôleur d'arrosage injoignable. Vérifiez son alimentation et le WiFi.</p>
    </div>

    <main class="flex-1 w-full max-w-[1160px] mx-auto px-5 pb-8 lg:px-6 lg:py-12" :class="{ 'max-lg:pb-28': !route.meta.sub }">
      <RouterView />
    </main>

    <!-- Menu mobile -->
    <nav v-if="!route.meta.sub" aria-label="Navigation" class="lg:hidden fixed bottom-0 inset-x-0 z-20 flex bg-surface border-t border-line">
      <RouterLink
        v-for="t in tabs" :key="t.to" :to="t.to"
        class="flex-1 min-w-0 flex flex-col items-center gap-1 pt-2.5 pb-3.5 text-[13px] transition-colors"
        :class="isCurrent(t.to) ? 'font-bold text-water' : 'font-medium text-sub hover:text-ink'"
      >
        <component :is="t.icon" class="w-[22px] h-[22px]" aria-hidden="true" />
        {{ t.label }}
      </RouterLink>
    </nav>
  </div>
</template>
