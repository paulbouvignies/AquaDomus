<script setup lang="ts">
import { ChevronDown } from 'lucide-vue-next'
defineProps<{ title: string; value: string }>()
</script>

<template>
  <details class="group border-b border-line">
    <summary class="min-h-[52px] py-2 transition-colors hover:text-water flex items-center gap-3 list-none [&::-webkit-details-marker]:hidden">
      <span class="shrink-0 font-semibold">{{ title }}</span>
      <span class="flex-1 min-w-0 text-right text-sub truncate group-open:invisible">{{ value }}</span>
      <ChevronDown class="w-5 h-5 shrink-0 text-sub transition-transform group-open:rotate-180" aria-hidden="true" />
    </summary>
    <div class="pb-5 pt-1 flex flex-col gap-3"><slot /></div>
  </details>
</template>
