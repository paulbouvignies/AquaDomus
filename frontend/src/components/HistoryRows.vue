<script lang="ts">
export interface HistoryRow { at: string; title: string; detail: string; value: string }
</script>

<script setup lang="ts">
defineProps<{ rows: HistoryRow[] }>()
</script>

<template>
  <ul>
    <li v-for="(r, i) in rows" :key="i" class="flex items-center gap-3 py-2 border-b border-line">
      <span class="w-12 shrink-0 text-sub">{{ r.at.slice(11, 16).replace(/^0/, '') }}</span>
      <div class="flex-1 min-w-0">
        <p class="font-semibold truncate">{{ r.title }}</p>
        <p class="text-sm text-sub">{{ r.detail }}</p>
      </div>
      <span class="shrink-0 font-semibold">{{ r.value }}</span>
    </li>
  </ul>
</template>
