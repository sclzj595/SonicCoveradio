import { createApp } from 'vue'
import { createPinia } from 'pinia'
import router from './router'
import App from './App.vue'
import './assets/style/main.scss'

const app = createApp(App)
app.use(createPinia())
app.use(router)

// ★ 全局 Vue 错误处理
app.config.errorHandler = (err, _instance, info) => {
  console.error('[Vue Error]', info, err)
  if (window.$toast) {
    const msg = err?.message || String(err)
    window.$toast(msg.length > 80 ? '页面发生异常，请刷新重试' : msg, 'error', 4000)
  }
}
// 警告日志
app.config.warnHandler = (msg, _instance, trace) => {
  console.warn('[Vue Warn]', msg, trace)
}

app.mount('#app')