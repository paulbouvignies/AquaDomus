import type { StatusResponse, Schedule, WeatherData, SkipEntry, Config, HistoryEntry } from './types'
import { mock } from './mock'

const USE_MOCK = import.meta.env.VITE_MOCK_API === 'true'

async function req<T>(method: string, path: string, body?: unknown): Promise<T> {
  const res = await fetch(`/api${path}`, {
    method,
    headers: body ? { 'Content-Type': 'application/json' } : {},
    body: body ? JSON.stringify(body) : undefined,
  })
  if (!res.ok) {
    const text = await res.text().catch(() => '')
    throw new Error(`${method} /api${path} → ${res.status}${text ? ': ' + text : ''}`)
  }
  return res.json() as Promise<T>
}

export const api = {
  getStatus:      () => USE_MOCK ? mock.getStatus()      : req<StatusResponse>('GET', '/status'),
  turnOn:         (id: number, duration: number) => USE_MOCK ? mock.turnOn(id, duration)   : req('POST', `/zones/on?id=${id}&duration=${duration}`),
  turnOff:        (id: number) => USE_MOCK ? mock.turnOff(id)    : req('POST', `/zones/off?id=${id}`),
  stopAll:        ()           => USE_MOCK ? mock.stopAll()       : req('POST', '/zones/stop-all'),
  runAll:         (duration: number) => USE_MOCK ? mock.runAll(duration) : req('POST', `/zones/run-all?duration=${duration}`),

  pause:          (resumeOn: string) => USE_MOCK ? mock.pause(resumeOn) : req('POST', `/pause?resumeOn=${resumeOn}`),
  resume:         ()           => USE_MOCK ? mock.resume()        : req('DELETE', '/pause'),

  getSchedules:   ()           => USE_MOCK ? mock.getSchedules()  : req<Schedule[]>('GET', '/schedules'),
  createSchedule: (s: Omit<Schedule, 'id' | 'lastRun' | 'lastSkip'>) =>
                               USE_MOCK ? mock.createSchedule(s) : req('POST', '/schedules', s),
  updateSchedule: (id: number, s: Partial<Schedule>) =>
                               USE_MOCK ? mock.updateSchedule(id, s) : req('PUT', `/schedules?id=${id}`, s),
  deleteSchedule: (id: number) => USE_MOCK ? mock.deleteSchedule(id)  : req('DELETE', `/schedules?id=${id}`),

  getWeather:     ()           => USE_MOCK ? mock.getWeather()    : req<WeatherData>('GET', '/weather'),
  getSkips:       ()           => USE_MOCK ? mock.getSkips()      : req<SkipEntry[]>('GET', '/weather/skips'),

  getConfig:      ()           => USE_MOCK ? mock.getConfig()     : req<Config>('GET', '/config'),
  saveConfig:     (c: Partial<Config>) => USE_MOCK ? mock.saveConfig(c)  : req('POST', '/config', c),

  getHistory:     ()           => USE_MOCK ? mock.getHistory()    : req<HistoryEntry[]>('GET', '/history'),
}
