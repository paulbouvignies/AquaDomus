<script setup lang="ts">
import { ChevronLeft, SlidersHorizontal } from 'lucide-vue-next'

// back : écran parent ; sans lui, l'icône des réglages s'affiche sur mobile
defineProps<{ title: string; back?: string }>()
</script>

<template>
  <header class="flex items-center gap-1 pt-3 mb-4 lg:pt-0 lg:mb-8">
    <RouterLink v-if="back" :to="back" aria-label="Retour" class="icon-link -ml-3">
      <ChevronLeft class="w-6 h-6" aria-hidden="true" />
    </RouterLink>
    <h1 class="flex-1 min-w-0 font-bold tracking-tight" :class="back ? 'text-[22px] lg:text-3xl' : 'text-[28px] lg:text-4xl'">{{ title }}</h1>
    <RouterLink v-if="!back" to="/parametres" aria-label="Réglages" class="icon-link lg:hidden -mr-2">
      <SlidersHorizontal class="w-[22px] h-[22px]" aria-hidden="true" />
    </RouterLink>
  </header>
</template>
