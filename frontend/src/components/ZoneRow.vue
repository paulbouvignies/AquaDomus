<script setup lang="ts">
import { computed } from 'vue'
import type { Zone } from '@/api/types'

const props = defineProps<{
  zone: Zone
  busy: boolean     // une zone arrose, celle-ci ou une autre
  waiting: boolean  // la zone attend son tour
  series: boolean   // d'autres zones suivent
  last: string
}>()
defineEmits<{ start: []; stop: [] }>()

const clock = computed(() => {
  const s = props.zone.remaining
  return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`
})

// La ligne se remplit d'eau au fil de l'arrosage
const filled = computed(() => {
  const { active, remaining, total } = props.zone
  if (!active) return 0
  return total ? Math.max(4, 100 - (remaining / total) * 100) : 4
})
</script>

<template>
  <li class="relative overflow-hidden min-h-[62px] lg:min-h-[72px] rounded-2xl bg-soft flex items-center justify-between gap-3 pl-4 pr-2 py-2">
    <div
      aria-hidden="true" class="absolute inset-y-0 left-0 bg-fill"
      :class="{ 'transition-[width] duration-1000 ease-linear': zone.active }"
      :style="{ width: `${filled}%` }"
    />
    <div class="relative min-w-0">
      <p class="text-lg font-semibold leading-tight truncate">{{ zone.name }}</p>
      <p class="text-sm">{{ zone.active ? `Encore ${clock}` : waiting ? 'En attente' : last }}</p>
    </div>
    <button
      v-if="zone.active" type="button" @click="$emit('stop')"
      class="relative shrink-0 h-11 px-4 rounded-xl bg-surface font-bold transition-colors hover:bg-ink hover:text-surface"
    >{{ series ? 'Zone suivante' : 'Arrêter' }}</button>
    <button
      v-else-if="!busy" type="button" @click="$emit('start')" :aria-label="`Arroser ${zone.name}`"
      class="relative shrink-0 h-11 px-4 rounded-xl bg-surface text-water font-bold transition-colors hover:bg-water hover:text-on"
    >Arroser</button>
  </li>
</template>
