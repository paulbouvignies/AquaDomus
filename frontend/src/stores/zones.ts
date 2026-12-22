import { defineStore } from 'pinia'
import { ref } from 'vue'
import { api } from '@/api/client'
import type { Zone, StatusResponse } from '@/api/types'

const STOP_FAILED = "L'arrêt n'a pas été confirmé. Réessayez, ou coupez l'eau à la main si l'arrosage continue."

export const useZonesStore = defineStore('zones', () => {
  const zones = ref<Zone[]>([])
  const nextSchedule = ref<StatusResponse['nextSchedule']>(null)
  const weatherSummary = ref<StatusResponse['weather']>(null)
  const queue = ref<number[]>([])
  const ready = ref(false) // un premier état a été reçu
  const connected = ref(true)
  const seasonPercent = ref(100)
  const resumeOn = ref<string | null>(null)

  let pollTimer: ReturnType<typeof setInterval> | null = null
  let tickTimer: ReturnType<typeof setInterval> | null = null

  async function fetchStatus() {
    try {
      const status = await api.getStatus()
      zones.value = status.zones.map(z => ({ ...z }))
      queue.value = status.queue ?? []
      nextSchedule.value = status.nextSchedule
      weatherSummary.value = status.weather
      seasonPercent.value = status.seasonPercent ?? 100
      resumeOn.value = status.resumeOn ?? null
      connected.value = true
      ready.value = true
    } catch {
      connected.value = false
    }
  }

  // Décompte fluide entre deux lectures de l'état
  function tick() {
    if (!connected.value) return
    for (const z of zones.value) if (z.active && z.remaining > 1) z.remaining--
  }

  function startPolling(ms = 2000) {
    fetchStatus()
    pollTimer = setInterval(fetchStatus, ms)
    tickTimer = setInterval(tick, 1000)
  }

  function stopPolling() {
    if (pollTimer) clearInterval(pollTimer)
    if (tickTimer) clearInterval(tickTimer)
    pollTimer = tickTimer = null
  }

  async function turnOn(id: number, duration: number) {
    try {
      await api.turnOn(id, duration)
      await fetchStatus()
    } catch (e) {
      console.error('turnOn error:', e)
      alert("L'arrosage n'a pas démarré. Vérifiez qu'aucune autre zone n'est en cours, puis réessayez.")
    }
  }

  async function turnOff(id: number) {
    try {
      await api.turnOff(id)
      await fetchStatus()
    } catch (e) {
      console.error('turnOff error:', e)
      alert(STOP_FAILED)
    }
  }

  async function stopAll() {
    try {
      await api.stopAll()
      await fetchStatus()
    } catch (e) {
      console.error('stopAll error:', e)
      alert(STOP_FAILED)
    }
  }

  async function runAll(duration: number) {
    try {
      await api.runAll(duration)
      await fetchStatus()
    } catch (e) {
      console.error('runAll error:', e)
      alert("L'arrosage de toutes les zones n'a pas démarré. Réessayez.")
    }
  }

  async function pause(date: string) {
    await api.pause(date)
    await fetchStatus()
  }

  async function resume() {
    await api.resume()
    await fetchStatus()
  }

  return {
    zones,
    queue,
    ready,
    seasonPercent,
    resumeOn,
    pause,
    resume,
    nextSchedule,
    weatherSummary,
    connected,
    fetchStatus,
    startPolling,
    stopPolling,
    turnOn,
    turnOff,
    stopAll,
    runAll,
  }
})
