export interface Zone {
  id: number
  name: string
  active: boolean
  remaining: number // secondes
  total: number     // durée prévue en secondes, 0 si inactive
}

export interface ZoneScheduleEntry {
  id: number
  duration: number // secondes
}

export interface Schedule {
  id: number
  name: string
  enabled: boolean
  days: number[] // 0=Dim, 1=Lun ... 6=Sam
  time: string   // "HH:MM"
  zones: ZoneScheduleEntry[]
  rainSkip: boolean
  rainThreshold: number // mm
  lastRun: string | null
  lastSkip: string | null
}

export interface WeatherCurrent {
  temp: number
  feelsLike: number
  humidity: number
  description: string
  icon: string
  windSpeed: number
}

export interface ForecastEntry {
  dt: string
  rain: number
  temp: number
}

export interface WeatherData {
  current: WeatherCurrent
  forecast: ForecastEntry[]
  rainNext24h: number
  updatedAt: string
}

export interface SkipEntry {
  scheduleId: number
  scheduleName: string
  skippedAt: string
  rainMeasured: number
  threshold: number
}

export interface StatusResponse {
  zones: Zone[]
  queue: number[] // zones en attente, dans l'ordre
  weather: {
    temp: number
    description: string
    icon: string
    rainNext24h: number
    updatedAt: string
  } | null
  nextSchedule: {
    id: number
    name: string
    at: string
    skipped: boolean
  } | null
  seasonPercent: number
  resumeOn: string | null // "YYYY-MM-DD" : programmes en pause jusqu'à ce jour
}

export interface Season {
  monthly: boolean
  percent: number
  months: number[] // 12 valeurs en %, janvier en premier
}

export interface Config {
  zones: { id: number; name: string }[]
  weather: {
    apiKey: string
    city: string
    lat: number
    lon: number
  }
  timezone: string
  season?: Season
  ntpServer: string
}

export interface HistoryEntry {
  zone: number
  zoneName: string
  startedAt: string
  endedAt: string
  duration: number
  trigger: 'manual' | 'schedule'
  scheduleId: number | null
}
