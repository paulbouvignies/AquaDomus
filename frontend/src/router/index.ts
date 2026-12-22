import { createRouter, createWebHashHistory, createWebHistory } from 'vue-router'

// meta.sub : écran secondaire, sans menu du bas sur mobile
const router = createRouter({
  // Démo : GitHub Pages ne redirige pas les routes vers index.html, d'où le #
  history: import.meta.env.MODE === 'demo' ? createWebHashHistory() : createWebHistory(import.meta.env.BASE_URL),
  scrollBehavior: (_to, _from, saved) => saved ?? { top: 0 },
  routes: [
    { path: '/',                   name: 'dashboard',     component: () => import('@/pages/Dashboard.vue') },
    { path: '/programmes',         name: 'schedules',     component: () => import('@/pages/Schedules.vue') },
    { path: '/programmes/nouveau', name: 'schedule-new',  component: () => import('@/pages/ScheduleEdit.vue'), meta: { sub: true } },
    { path: '/programmes/:id(\\d+)', name: 'schedule-edit', component: () => import('@/pages/ScheduleEdit.vue'), meta: { sub: true } },
    { path: '/historique',         name: 'history',       component: () => import('@/pages/History.vue') },
    { path: '/meteo',              name: 'weather',       component: () => import('@/pages/Weather.vue'), meta: { sub: true } },
    { path: '/parametres',         name: 'settings',      component: () => import('@/pages/Settings.vue'), meta: { sub: true } },
    { path: '/:autre(.*)*',        redirect: '/' },
  ],
})

export default router
