import type { StatusResponse, Schedule, WeatherData, SkipEntry, Config, HistoryEntry, Zone } from './types'

// ── état mock mutable ────────────────────────────────────────────────────────

let zones: Zone[] = [
  { id: 1, name: 'Gazon', active: true,  remaining: 272, total: 600 },
  { id: 2, name: 'Potager', active: false, remaining: 0, total: 0 },
  { id: 3, name: 'Haies',  active: false, remaining: 0, total: 0 },
  { id: 4, name: 'Arbres', active: false, remaining: 0, total: 0 },
]
let queue = [{ id: 2, duration: 900 }]

let schedules: Schedule[] = [
  {
    id: 1,
    name: 'Matin gazon',
    enabled: true,
    days: [1, 3, 5],
    time: '06:00',
    zones: [{ id: 1, duration: 600 }, { id: 2, duration: 900 }],
    rainSkip: true,
    rainThreshold: 5,
    lastRun: '2026-05-16T06:00:00',
    lastSkip: null,
  },
  {
    id: 2,
    name: 'Soir potager',
    enabled: false,
    days: [2, 4, 6],
    time: '19:30',
    zones: [{ id: 2, duration: 1200 }, { id: 3, duration: 600 }],
    rainSkip: true,
    rainThreshold: 3,
    lastRun: '2026-05-14T19:30:00',
    lastSkip: '2026-05-16T19:30:00',
  },
]

let config: Config = {
  zones: [
    { id: 1, name: 'Gazon' },
    { id: 2, name: 'Potager' },
    { id: 3, name: 'Haies' },
    { id: 4, name: 'Arbres' },
  ],
  weather: { apiKey: 'demo_key', city: 'Paris', lat: 48.8566, lon: 2.3522 },
  timezone: 'Europe/Paris',
  ntpServer: 'pool.ntp.org',
}

let resumeOn: string | null = null

// Date ISO locale, il y a `days` jours à l'heure donnée
function ago(days: number, time: string) {
  const d = new Date()
  d.setDate(d.getDate() - days)
  const p = (n: number) => String(n).padStart(2, '0')
  return `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())}T${time}`
}

// Comme le firmware : ferme la zone en cours, puis ouvre la suivante de la file
function close() {
  zones = zones.map(z => ({ ...z, active: false, remaining: 0, total: 0 }))
}
function open(id: number, duration: number) {
  close()
  zones = zones.map(z => z.id === id ? { ...z, active: true, remaining: duration, total: duration } : z)
}
function next() {
  const [first, ...rest] = queue
  queue = rest
  if (first) open(first.id, first.duration)
  else close()
}

setInterval(() => {
  const active = zones.find(z => z.active)
  if (!active) return
  if (active.remaining > 1) zones = zones.map(z => z.active ? { ...z, remaining: z.remaining - 1 } : z)
  else next()
}, 1000)

const delay = (ms = 250) => new Promise(r => setTimeout(r, ms))

// ── implémentations mock ─────────────────────────────────────────────────────

export const mock = {
  async getStatus(): Promise<StatusResponse> {
    await delay()
    return {
      zones,
      queue: queue.map(q => q.id),
      weather: {
        temp: 22.5,
        description: 'Partiellement nuageux',
        icon: '02d',
        rainNext24h: 1.2,
        updatedAt: new Date().toISOString(),
      },
      nextSchedule: {
        id: 1,
        name: 'Matin gazon',
        at: resumeOn ? `${resumeOn}T06:00:00` : ago(-1, '06:00:00'),
        skipped: false,
      },
      seasonPercent: config.season?.monthly
        ? config.season.months[new Date().getMonth()] ?? 100
        : config.season?.percent ?? 100,
      resumeOn,
    }
  },

  async turnOn(id: number, duration: number) {
    await delay()
    open(id, duration)
    return { ok: true, zone: id, duration }
  },

  async turnOff(id: number) {
    await delay()
    if (zones.some(z => z.id === id && z.active)) next()
    return { ok: true, zone: id }
  },

  async stopAll() {
    await delay()
    queue = []
    close()
    return { ok: true }
  },

  async runAll(duration: number) {
    await delay()
    queue = zones.map(z => ({ id: z.id, duration }))
    next()
    return { ok: true }
  },

  async pause(date: string) {
    await delay()
    resumeOn = date
    return { ok: true }
  },

  async resume() {
    await delay()
    resumeOn = null
    return { ok: true }
  },

  async getSchedules(): Promise<Schedule[]> {
    await delay()
    return schedules
  },

  async createSchedule(s: Omit<Schedule, 'id' | 'lastRun' | 'lastSkip'>) {
    await delay()
    const newId = Math.max(0, ...schedules.map(x => x.id)) + 1
    schedules = [...schedules, { ...s, id: newId, lastRun: null, lastSkip: null }]
    return { ok: true, id: newId }
  },

  async updateSchedule(id: number, s: Partial<Schedule>) {
    await delay()
    schedules = schedules.map(x => x.id === id ? { ...x, ...s } : x)
    return { ok: true }
  },

  async deleteSchedule(id: number) {
    await delay()
    schedules = schedules.filter(x => x.id !== id)
    return { ok: true }
  },

  async getWeather(): Promise<WeatherData> {
    await delay()
    return {
      current: {
        temp: 22.5,
        feelsLike: 21.0,
        humidity: 58,
        description: 'Partiellement nuageux',
        icon: '02d',
        windSpeed: 3.2,
      },
      forecast: [
        { dt: '2026-05-17T12:00:00', rain: 0.0, temp: 24 },
        { dt: '2026-05-17T15:00:00', rain: 0.1, temp: 23.5 },
        { dt: '2026-05-17T18:00:00', rain: 0.3, temp: 20 },
        { dt: '2026-05-17T21:00:00', rain: 0.5, temp: 17 },
        { dt: '2026-05-18T00:00:00', rain: 0.2, temp: 15 },
        { dt: '2026-05-18T03:00:00', rain: 0.1, temp: 14 },
        { dt: '2026-05-18T06:00:00', rain: 0.0, temp: 14.5 },
        { dt: '2026-05-18T09:00:00', rain: 0.0, temp: 18 },
      ],
      rainNext24h: 1.2,
      updatedAt: new Date().toISOString(),
    }
  },

  async getSkips(): Promise<SkipEntry[]> {
    await delay()
    return [
      { scheduleId: 1, scheduleName: 'Matin gazon',  skippedAt: ago(6, '06:00:00'), rainMeasured: 12.4, threshold: 5 },
      { scheduleId: 2, scheduleName: 'Soir potager', skippedAt: ago(1, '19:30:00'), rainMeasured: 7.2, threshold: 3 },
    ]
  },

  async getConfig(): Promise<Config> {
    await delay()
    return config
  },

  async saveConfig(c: Partial<Config>) {
    await delay()
    config = { ...config, ...c }
    if (c.zones) {
      zones = zones.map(z => {
        const upd = c.zones!.find(x => x.id === z.id)
        return upd ? { ...z, name: upd.name } : z
      })
    }
    return { ok: true }
  },

  async getHistory(): Promise<HistoryEntry[]> {
    await delay()
    return [
      { zone: 4, zoneName: 'Arbres',  startedAt: ago(12, '08:00:00'), endedAt: ago(12, '08:30:00'), duration: 1800, trigger: 'manual', scheduleId: null },
      { zone: 3, zoneName: 'Haies',   startedAt: ago(3, '19:50:00'), endedAt: ago(3, '20:00:00'), duration: 600, trigger: 'schedule', scheduleId: 2 },
      { zone: 2, zoneName: 'Potager', startedAt: ago(3, '19:30:00'), endedAt: ago(3, '19:50:00'), duration: 1200, trigger: 'schedule', scheduleId: 2 },
      { zone: 1, zoneName: 'Gazon',   startedAt: ago(1, '09:12:00'), endedAt: ago(1, '09:12:45'), duration: 45,   trigger: 'manual',   scheduleId: null },
      { zone: 1, zoneName: 'Gazon',   startedAt: ago(0, '00:05:00'), endedAt: ago(0, '00:15:00'), duration: 600,  trigger: 'schedule', scheduleId: 1 },
      { zone: 2, zoneName: 'Potager', startedAt: ago(0, '00:15:00'), endedAt: ago(0, '00:30:00'), duration: 900,  trigger: 'schedule', scheduleId: 1 },
    ]
  },
}
