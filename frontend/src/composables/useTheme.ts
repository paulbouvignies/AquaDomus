import { ref, computed } from 'vue'

export type ThemeMode = 'light' | 'dark' | 'auto'

function getStored(): ThemeMode {
  try {
    const v = localStorage.getItem('aquadomus-theme')
    if (v === 'light' || v === 'dark' || v === 'auto') return v
  } catch {}
  return 'auto'
}

function systemIsDark(): boolean {
  return window.matchMedia?.('(prefers-color-scheme: dark)').matches ?? false
}

function resolveIsDark(m: ThemeMode): boolean {
  return m === 'auto' ? systemIsDark() : m === 'dark'
}

const mode = ref<ThemeMode>(getStored())

function apply(m: ThemeMode) {
  document.documentElement.classList.toggle('dark', resolveIsDark(m))
  document.querySelector('meta[name=theme-color]')?.setAttribute('content', resolveIsDark(m) ? '#14211f' : '#ffffff')
  try { localStorage.setItem('aquadomus-theme', m) } catch {}
}

apply(mode.value)

try {
  window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', () => {
    if (mode.value === 'auto') apply('auto')
  })
} catch {}

export function useTheme() {
  const isDark = computed(() => resolveIsDark(mode.value))

  function setMode(m: ThemeMode) {
    mode.value = m
    apply(m)
  }

  function toggle() {
    setMode(isDark.value ? 'light' : 'dark')
  }

  return { mode, isDark, setMode, toggle }
}
