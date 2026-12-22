// Reprend les règles du firmware : zones à la suite, durée ajustée à la saison
// (40 min max par zone), annulation dès que la pluie prévue atteint le seuil.
const ZONES = [['Gazon', 20], ['Potager', 15], ['Haies', 10]]
const THRESHOLD = 5
const START = 6 * 60
const SPAN = 90

const rain = document.getElementById('rain')
const season = document.getElementById('season')
const result = document.getElementById('result')
const list = document.getElementById('zones')
const mm = n => `${n.toLocaleString('fr-FR')} mm`

function clock(minutes) {
  const total = Math.round(START + minutes)
  const m = total % 60
  return `${Math.floor(total / 60)} h${m ? ` ${String(m).padStart(2, '0')}` : ''}`
}

function render() {
  const cancelled = +rain.value >= THRESHOLD
  document.getElementById('rain-out').textContent = mm(+rain.value)
  document.getElementById('season-out').textContent = `${season.value} %`
  list.classList.toggle('off', cancelled)

  let at = 0
  ZONES.forEach(([, base], i) => {
    const minutes = Math.min(40, base * season.value / 100)
    const row = list.children[i]
    const water = row.querySelector('.water')
    water.style.left = `${at / SPAN * 100}%`
    water.style.width = `${minutes / SPAN * 100}%`
    row.querySelector('.when').textContent = cancelled ? 'Vanne fermée' : `${clock(at)}, ${Math.round(minutes)} min`
    at += minutes
  })
  result.textContent = cancelled
    ? `Arrosage annulé : ${mm(+rain.value)} de pluie prévus, le seuil est à ${mm(THRESHOLD)}.`
    : `Arrosage de 6 h à ${clock(at)}, une zone après l'autre.`
}

rain.addEventListener('input', render)
season.addEventListener('input', render)
render()
