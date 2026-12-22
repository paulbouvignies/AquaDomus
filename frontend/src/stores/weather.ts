import { defineStore } from 'pinia'
import { ref } from 'vue'
import { api } from '@/api/client'
import type { WeatherData } from '@/api/types'

export const useWeatherStore = defineStore('weather', () => {
  const weather = ref<WeatherData | null>(null)
  const loading = ref(false)

  async function fetchWeather() {
    loading.value = true
    try {
      weather.value = await api.getWeather()
    } catch (e) {
      console.error('fetchWeather error:', e)
      weather.value = null
    } finally {
      loading.value = false
    }
  }

  return { weather, loading, fetchWeather }
})
