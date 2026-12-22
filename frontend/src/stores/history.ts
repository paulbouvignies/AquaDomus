import { defineStore } from 'pinia'
import { ref } from 'vue'
import { api } from '@/api/client'
import type { HistoryEntry, SkipEntry } from '@/api/types'

export const useHistoryStore = defineStore('history', () => {
  const runs = ref<HistoryEntry[]>([])
  const skips = ref<SkipEntry[]>([])
  const loading = ref(false)
  const failed = ref(false)

  async function fetchHistory() {
    loading.value = true
    try {
      ;[runs.value, skips.value] = await Promise.all([api.getHistory(), api.getSkips()])
      failed.value = false
    } catch (e) {
      console.error('history error:', e)
      failed.value = true
    } finally {
      loading.value = false
    }
  }

  return { runs, skips, loading, failed, fetchHistory }
})
