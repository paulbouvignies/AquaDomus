import { defineStore } from 'pinia'
import { ref } from 'vue'
import { api } from '@/api/client'
import type { Schedule } from '@/api/types'

export const useSchedulesStore = defineStore('schedules', () => {
  const schedules = ref<Schedule[]>([])
  const loading = ref(false)

  async function fetchSchedules() {
    loading.value = true
    try {
      schedules.value = await api.getSchedules()
    } finally {
      loading.value = false
    }
  }

  async function create(s: Omit<Schedule, 'id' | 'lastRun' | 'lastSkip'>) {
    await api.createSchedule(s)
    await fetchSchedules()
  }

  async function update(id: number, s: Omit<Schedule, 'id' | 'lastRun' | 'lastSkip'>) {
    await api.updateSchedule(id, s)
    await fetchSchedules()
  }

  async function remove(id: number) {
    await api.deleteSchedule(id)
    await fetchSchedules()
  }

  async function toggleEnabled(id: number) {
    const s = schedules.value.find(x => x.id === id)
    if (!s) return
    await api.updateSchedule(id, { ...s, enabled: !s.enabled })
    await fetchSchedules()
  }

  return { schedules, loading, fetchSchedules, create, update, remove, toggleEnabled }
})
