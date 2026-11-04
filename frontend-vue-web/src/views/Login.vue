<script setup>
import { ref, reactive, watch, onMounted, onUnmounted, computed } from 'vue'
import { useRouter, useRoute } from 'vue-router'
import { useAuthStore } from '@/store/auth'
import { useThemeStore } from '@/store/theme'
import { getQrCreate, getQrCheck, triggerSync, getSyncLatest } from '@/api/modules/netease'
import { NInput, NButton, NTabs, NTabPane, NSpace, NSpin, NModal, NProgress } from 'naive-ui'
import { Sun, Moon } from 'lucide-vue-next'

const router = useRouter()
const route = useRoute()
const auth = useAuthStore()
const theme = useThemeStore()

// ============================================================
// 场景 A/B/C 路由与 Tab 自动切换逻辑
// ============================================================
// 场景 A：用户访问 /login?tab=netease → 自动切到网易云 Tab
// 场景 B：用户点击 AppHeader "绑定网易云" → 跳转 /login?tab=netease → 自动切到网易云 Tab
// 场景 C：用户在登录 Tab 登录成功 → 自动切到网易云 Tab（引导绑定）
const activeTab = ref('login')

function resolveInitialTab() {
  // 场景 A/B：URL 带 tab=netease 参数 → 切到网易云 Tab（未登录时 watch 会跳过 QR 加载）
  if (route.query.tab === 'netease') {
    return 'netease'
  }
  // 默认：已登录 → netease（引导绑定），未登录 → login
  return auth.isLoggedIn ? 'netease' : 'login'
}

// ============================================================
// 成功弹窗 + 自动跳转
// ============================================================
const successVisible = ref(false)
const successTitle = ref('')
const successMsg = ref('')
const successSub = ref('')

function showSuccess(title, msg, sub) {
  successTitle.value = title
  successMsg.value = msg
  successSub.value = sub
  successVisible.value = true
}

function scheduleRedirect(delay) {
  if (loginRedirectTimer) clearTimeout(loginRedirectTimer)
  loginRedirectTimer = setTimeout(() => {
    // ★ 支持 redirect 查询参数：尊重路由守卫的原始跳转意图
    const target = route.query.redirect || '/'
    router.push(target)
  }, delay)
}

// 监听登录状态变化（场景 C：登录后自动切 Tab）
watch(() => auth.isLoggedIn, (loggedIn) => {
  if (loggedIn && activeTab.value !== 'netease') {
    // 登录后引导绑定网易云
    activeTab.value = 'netease'
  }
})

// 监听 URL query 变化（场景 A/B：路由带参数时切换）
watch(() => route.query.tab, (tab) => {
  if (tab === 'netease') {
    activeTab.value = 'netease'
  }
}, { immediate: false })

onMounted(() => {
  activeTab.value = resolveInitialTab()
})

// 登录表单
const loginForm = reactive({ username: '', password: '' })
const loginErr = ref('')
const loginLoading = ref(false)
let loginRedirectTimer = null

async function doLogin() {
  loginErr.value = ''
  if (!loginForm.username || !loginForm.password) { loginErr.value = '请填写用户名和密码'; return }
  loginLoading.value = true
  try {
    await auth.login(loginForm)
    showSuccess('登录成功', `欢迎回来，${auth.user?.nickname || loginForm.username}`, '正在为您跳转...')
    scheduleRedirect(2500)
  } catch (e) { loginErr.value = e.message || '登录失败' }
  finally { loginLoading.value = false }
}

// 注册表单
const regForm = reactive({ username: '', password: '', password2: '', nickname: '' })
const regErr = ref('')
const regLoading = ref(false)

async function doRegister() {
  regErr.value = ''
  if (!regForm.username || regForm.username.length < 3) { regErr.value = '用户名至少 3 个字符'; return }
  if (!regForm.password || regForm.password.length < 6) { regErr.value = '密码至少 6 个字符'; return }
  if (regForm.password !== regForm.password2) { regErr.value = '两次密码不一致'; return }
  regLoading.value = true
  try {
    await auth.register({ username: regForm.username, password: regForm.password, nickname: regForm.nickname || undefined })
    showSuccess('注册成功', `欢迎加入，${regForm.nickname || regForm.username}`, '正在为您跳转...')
    scheduleRedirect(2500)
  } catch (e) { regErr.value = e.message || '注册失败' }
  finally { regLoading.value = false }
}

// ============================================================
// 网易云扫码：unikey 状态跟踪 + 4004 重创建 + 渲染
// ============================================================
const qrImg = ref('')
const qrUnikey = ref('')
const qrStatus = ref('')
const qrLoading = ref(false)
let qrTimer = null
// 轮询节流：递增间隔（退避），避免未扫码时高频请求
let qrPollInterval = 2000       // 当前轮询间隔，动态调整
let qrPollElapsed = 0           // 已轮询累计时长
const QR_POLL_MAX = 120000      // 最大轮询时长 120s，超时停止
const QR_POLL_WAITING = 2000    // 等待扫码（801 之前）间隔
const QR_POLL_SCANNED = 1500    // 已扫码待确认（801/802）间隔

async function loadQr() {
  qrLoading.value = true
  qrImg.value = ''
  qrUnikey.value = ''
  qrStatus.value = ''
  qrPollElapsed = 0
  qrPollInterval = QR_POLL_WAITING
  try {
    const data = await getQrCreate()
    if (data && data.qrImg) {
      // 后端已返回 Base64 Data URI（ZXing 本地生成）
      qrImg.value = data.qrImg
      qrUnikey.value = data.unikey || ''
      qrStatus.value = '请使用网易云音乐 App 扫码'
    } else {
      qrStatus.value = '获取二维码失败，请重试'
    }
  } catch (e) {
    qrStatus.value = '获取二维码失败，请重试'
    console.error('[loadQr] error:', e)
  } finally { qrLoading.value = false }
}

function startPoll() {
  stopPoll()
  if (!qrUnikey.value) return // 没有 unikey 不开始轮询
  qrPollElapsed = 0
  qrPollInterval = QR_POLL_WAITING
  schedulePoll()
}

// 用 setTimeout 递归调度代替固定 setInterval，支持动态调整间隔
function schedulePoll() {
  qrTimer = setTimeout(async () => {
    qrPollElapsed += qrPollInterval
    // 超时销毁：超过最大轮询时长，停止并提示过期
    if (qrPollElapsed >= QR_POLL_MAX) {
      qrStatus.value = '二维码已超时，请刷新重试'
      stopPoll()
      return
    }
    try {
      const data = await getQrCheck(qrUnikey.value)
      if (!data) { schedulePoll(); return }

      // 4004 会话失效 → 前端停止轮询并重新创建二维码
      if (data.code === 4004) {
        qrStatus.value = '二维码会话已失效，请重新获取'
        stopPoll()
        // 自动重新创建
        setTimeout(() => loadQr().then(startPoll), 1000)
        return
      }

      const code = data.code
      if (code === 803) {
        qrStatus.value = `扫码成功！欢迎 ${data.nickname || ''}`
        stopPoll()
        // 保存 token 和 userId（如果后端返回）
        if (data.accessToken) {
          localStorage.setItem('accessToken', data.accessToken)
          localStorage.setItem('refreshToken', data.refreshToken || '')
          if (data.userId) localStorage.setItem('userId', String(data.userId))
        }
        showSuccess('扫码绑定成功', `欢迎，${data.nickname || '网易云用户'}`, '正在同步歌单并跳转...')
        startSync() // 后台触发同步，前台显示弹窗
      } else if (code === 802) {
        qrStatus.value = '请在手机上确认登录'
        qrPollInterval = QR_POLL_SCANNED   // 已确认，加快轮询
        schedulePoll()
      } else if (code === 801) {
        qrStatus.value = '已扫码，请在手机上确认'
        qrPollInterval = QR_POLL_SCANNED   // 已扫码，加快轮询
        schedulePoll()
      } else if (code === 800) {
        qrStatus.value = '二维码已过期，请刷新'
        stopPoll()
      } else {
        // 仍等待扫码，保持退避间隔
        schedulePoll()
      }
    } catch (e) {
      // 4004 通过 Result.fail 返回，request.js 会 reject
      if (e.code === 4004) {
        qrStatus.value = '二维码会话已失效，请重新获取'
        stopPoll()
        setTimeout(() => loadQr().then(startPoll), 1000)
        return
      }
      // 其他错误继续轮询
      schedulePoll()
    }
  }, qrPollInterval)
}

// 监听 Tab 切换到 netease → 自动加载 QR + 开始轮询（仅已登录时）
watch(activeTab, (v) => {
  if (v === 'netease') {
    if (auth.isLoggedIn) { loadQr(); startPoll() }
    else { stopPoll() }
  } else { stopPoll() }
})

function stopPoll() { if (qrTimer) { clearTimeout(qrTimer); qrTimer = null } }

// ============================================================
// 网易云歌单同步弹窗
// ============================================================
const syncModalVisible = ref(false)
const syncProgress = ref(0)
const syncStatusText = ref('')
let syncTimer = null

async function startSync() {
  const token = localStorage.getItem('accessToken')
  if (!token) {
    qrStatus.value = '扫码成功！请先登录账号（切到"登录"Tab），然后点击"网易云"Tab 重新扫码'
    // ★ Fallback：无 token 时 2.5s 后仍跳转首页
    scheduleRedirect(2500)
    return
  }
  // 如果成功弹窗已显示，直接在弹窗内更新进度
  if (successVisible.value) {
    successSub.value = '正在同步歌单...'
  } else {
    syncModalVisible.value = true
  }
  syncProgress.value = 0
  syncStatusText.value = '正在触发同步...'
  try {
    const res = await triggerSync()
    if (!res?.recordId) {
      if (successVisible.value) successSub.value = '同步触发失败'
      else syncStatusText.value = '同步触发失败，请稍后重试'
      // ★ Fallback：触发同步 API 失败时 2.5s 后仍跳转首页
      scheduleRedirect(2500)
      return
    }
    pollSyncProgress()
  } catch (e) {
    if (successVisible.value) successSub.value = '同步触发失败'
    else syncStatusText.value = '同步触发失败: ' + (e.message || '网络错误')
    // ★ Fallback：触发同步异常时 2.5s 后仍跳转首页
    scheduleRedirect(2500)
  }
}

let syncPollCount = 0
const SYNC_POLL_MAX = 80  // 最多轮询 80 次 = 120 秒

function pollSyncProgress() {
  syncPollCount = 0
  syncTimer = setInterval(async () => {
    // ★ 超时保护：同 Qt 端，120s 后强制跳转首页
    if (++syncPollCount > SYNC_POLL_MAX) {
      clearInterval(syncTimer)
      syncTimer = null
      if (successVisible.value) {
        successSub.value = '同步超时，稍后可在歌单页重试'
        scheduleRedirect(2000)
      } else {
        syncStatusText.value = '同步超时，稍后可在歌单页重试'
        setTimeout(() => { syncModalVisible.value = false; scheduleRedirect(800) }, 2000)
      }
      return
    }
    try {
      const data = await getSyncLatest()
      if (!data || !data.status) return
      const { status, total, successCount, failedCount } = data
      if (total > 0) {
        syncProgress.value = Math.round((successCount + failedCount) / total * 100)
      }
      if (status === 'success') {
        clearInterval(syncTimer)
        syncTimer = null
        syncProgress.value = 100
        if (successVisible.value) {
          successSub.value = `同步完成！共 ${total} 首`
          scheduleRedirect(1500)
        } else {
          syncStatusText.value = `同步完成！共 ${total} 首，成功 ${successCount} 首`
          setTimeout(() => { syncModalVisible.value = false; scheduleRedirect(800) }, 1500)
        }
      } else if (status === 'failed') {
        clearInterval(syncTimer)
        syncTimer = null
        if (successVisible.value) {
          successSub.value = '同步失败，稍后可在歌单页重试'
          scheduleRedirect(2000)
        } else {
          syncStatusText.value = `同步失败: ${data.errorMsg || '未知错误'}`
          setTimeout(() => { syncModalVisible.value = false; scheduleRedirect(800) }, 2500)
        }
      } else {
        const progressText = `同步中... (${successCount || 0}/${total || '?'})`
        if (successVisible.value) successSub.value = progressText
        else syncStatusText.value = progressText
      }
    } catch { /* ignore */ }
  }, 1500)
}

function stopSync() { if (syncTimer) { clearInterval(syncTimer); syncTimer = null } }
onUnmounted(() => { stopPoll(); stopSync(); if (loginRedirectTimer) clearTimeout(loginRedirectTimer) })
</script>

<template>
  <div class="login-page">
    <div class="bg-gradient" />
    <div class="login-card frosted-card">
      <h1 class="brand gradient-text">SonicCoveradio</h1>
      <p class="slogan">聆听每一刻的心跳</p>

      <div class="theme-toggle-top">
        <button @click="theme.toggle" class="icon-btn-sm">
          <Sun v-if="theme.theme === 'dark'" :size="16" />
          <Moon v-else :size="16" />
          <span style="margin-left:4px;font-size:12px">{{ theme.theme === 'dark' ? '亮色' : '暗色' }}</span>
        </button>
      </div>

      <n-tabs v-model:value="activeTab" type="segment" animated class="auth-tabs">
        <!-- 未登录：显示登录/注册 Tab -->
        <template v-if="!auth.isLoggedIn">
          <n-tab-pane name="login" tab="登录">
            <n-space vertical :size="12" style="margin-top:8px">
              <n-input v-model:value="loginForm.username" placeholder="用户名" size="large" round clearable @keyup.enter="doLogin" />
              <n-input v-model:value="loginForm.password" type="password" placeholder="密码" size="large" round show-password-on="click" @keyup.enter="doLogin" />
              <p v-if="loginErr" class="err">{{ loginErr }}</p>
              <n-button type="primary" block size="large" round :loading="loginLoading" @click="doLogin" class="cta-btn">登录</n-button>
            </n-space>
          </n-tab-pane>

          <n-tab-pane name="register" tab="注册">
            <n-space vertical :size="12" style="margin-top:8px">
              <n-input v-model:value="regForm.username" placeholder="用户名（至少 3 个字符）" size="large" round clearable :maxlength="64" />
              <n-input v-model:value="regForm.nickname" placeholder="昵称（选填）" size="large" round clearable :maxlength="64" />
              <n-input v-model:value="regForm.password" type="password" placeholder="密码（至少 6 个字符）" size="large" round show-password-on="click" />
              <n-input v-model:value="regForm.password2" type="password" placeholder="确认密码" size="large" round show-password-on="click" @keyup.enter="doRegister" />
              <p v-if="regErr" class="err">{{ regErr }}</p>
              <n-button type="primary" block size="large" round :loading="regLoading" @click="doRegister" class="cta-btn">注册</n-button>
            </n-space>
          </n-tab-pane>
        </template>

        <!-- 网易云 Tab：已登录显示二维码，未登录提示先登录 -->
        <n-tab-pane name="netease" tab="网易云">
          <div v-if="auth.isLoggedIn" class="qr-wrap" style="margin-top:12px;text-align:center">
            <n-spin v-if="qrLoading" />
            <template v-else>
              <img v-if="qrImg" :src="qrImg" class="qr-img" alt="扫码" />
              <p class="qr-status">{{ qrStatus }}</p>
              <n-button v-if="qrStatus.includes('过期') || qrStatus.includes('失效') || qrStatus.includes('失败')" size="small" @click="loadQr" style="margin-top:8px">重新获取二维码</n-button>
            </template>
          </div>
          <div v-else style="text-align:center;padding:24px 0;color:var(--color-text-muted);font-size:13px">
            <p>请先在「登录」Tab 登录账号</p>
            <p style="margin-top:4px">登录后再扫码绑定网易云</p>
            <n-button size="small" style="margin-top:12px" @click="activeTab='login'">去登录</n-button>
          </div>
        </n-tab-pane>
      </n-tabs>

      <!-- 登录/扫码 成功弹窗 -->
      <n-modal v-model:show="successVisible" :mask-closable="false" preset="card" :closable="false" style="width: 380px; max-width: 90vw; text-align:center" class="success-modal-card">
        <div class="success-check">
          <svg viewBox="0 0 80 80" class="check-circle">
            <circle cx="40" cy="40" r="36" fill="none" stroke="url(#checkGrad)" stroke-width="3" stroke-dasharray="226" stroke-dashoffset="226" class="check-stroke" />
            <polyline points="24,42 36,54 58,28" fill="none" stroke="url(#checkGrad)" stroke-width="4" stroke-linecap="round" stroke-linejoin="round" stroke-dasharray="70" stroke-dashoffset="70" class="check-mark" />
          </svg>
          <svg width="0" height="0"><defs><linearGradient id="checkGrad" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#FF6B35"/><stop offset="100%" stop-color="#A855F7"/></linearGradient></defs></svg>
        </div>
        <h2 class="success-title">{{ successTitle }}</h2>
        <p class="success-msg">{{ successMsg }}</p>
        <p class="success-sub">{{ successSub }}</p>
        <div class="success-dots">
          <span class="dot" /><span class="dot" /><span class="dot" />
        </div>
      </n-modal>

      <!-- 网易云歌单同步弹窗 -->
      <n-modal v-model:show="syncModalVisible" :mask-closable="false" preset="card" :closable="false" style="width: 400px; max-width: 90vw; text-align:center" class="sync-modal-card">
        <div class="sync-icon">
          <svg width="48" height="48" viewBox="0 0 24 24" fill="none" stroke="url(#syncGrad)" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" class="sync-spin">
            <polyline points="23 4 23 10 17 10"/><path d="M20.49 15a9 9 0 1 1-2.12-9.36L23 10"/>
          </svg>
          <svg width="0" height="0"><defs><linearGradient id="syncGrad" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#FF6B35"/><stop offset="100%" stop-color="#A855F7"/></linearGradient></defs></svg>
        </div>
        <h3 class="sync-title">同步网易云歌单</h3>
        <p class="sync-status">{{ syncStatusText }}</p>
        <div class="sync-bar-wrap">
          <div class="sync-bar"><div class="sync-bar-fill" :style="{ width: syncProgress + '%' }" /></div>
          <span class="sync-pct">{{ syncProgress }}%</span>
        </div>
        <p class="sync-hint">请勿关闭页面，同步完成后自动跳转</p>
      </n-modal>

    </div>
  </div>
</template>

<style lang="scss" scoped>
.login-page { display: flex; align-items: center; justify-content: center; min-height: 100vh; position: relative; overflow: hidden; }
.bg-gradient { position: fixed; inset: 0; background: radial-gradient(ellipse at 20% 50%, rgba(168,85,247,0.12) 0%, transparent 60%), radial-gradient(ellipse at 80% 20%, rgba(255,107,53,0.12) 0%, transparent 60%); pointer-events: none; }
.login-card { width: 100%; max-width: 400px; padding: 40px 36px; position: relative; z-index: 1; }
.brand { font-family: var(--font-brand); font-size: 32px; font-weight: 700; text-align: center; letter-spacing: -1px; }
.slogan { text-align: center; font-size: 13px; color: var(--color-text-muted); margin-top: 4px; margin-bottom: 24px; }
.theme-toggle-top { display: flex; justify-content: flex-end; margin-bottom: 8px; }
.icon-btn-sm { display: flex; align-items: center; color: var(--color-text-muted); &:hover { color: var(--color-text-primary); } }
.auth-tabs { :deep(.n-tabs-nav) { justify-content: center; } }
.err { font-size: 12px; color: #f43f5e; text-align: center; }
.cta-btn { background: var(--gradient-brand) !important; font-weight: 600; }
.qr-img { width: 180px; height: 180px; border-radius: var(--radius-md); }
.qr-status { font-size: 13px; color: var(--color-text-secondary); margin-top: 8px; text-align: center; }

// ---------- 成功弹窗 ----------
:deep(.success-modal-card) {
  border-radius: 20px !important;
  background: var(--surface-strong) !important;
  border: 1px solid var(--surface-border) !important;
  backdrop-filter: blur(20px);
  padding: 12px 8px !important;
}
.success-check { margin: 4px auto 8px; width: 80px; height: 80px; }
.check-circle { width: 80px; height: 80px; }
.check-stroke { animation: circleDraw 0.6s ease-out 0.1s forwards; }
.check-mark { animation: checkDraw 0.4s ease-out 0.5s forwards; }
@keyframes circleDraw { to { stroke-dashoffset: 0; } }
@keyframes checkDraw { to { stroke-dashoffset: 0; } }
.success-title { font-family: var(--font-brand); font-size: 22px; font-weight: 700; margin: 0; background: linear-gradient(135deg, #FF6B35, #A855F7); -webkit-background-clip: text; -webkit-text-fill-color: transparent; background-clip: text; }
.success-msg { font-size: 14px; color: var(--color-text-primary); margin: 6px 0 2px; }
.success-sub { font-size: 12px; color: var(--color-text-muted); margin: 0; }
.success-dots { display: flex; gap: 6px; justify-content: center; margin-top: 16px; }
.success-dots .dot { width: 6px; height: 6px; border-radius: 50%; background: var(--color-text-muted); animation: dotBounce 1.2s infinite ease-in-out; }
.success-dots .dot:nth-child(2) { animation-delay: 0.2s; }
.success-dots .dot:nth-child(3) { animation-delay: 0.4s; }
@keyframes dotBounce { 0%, 80%, 100% { opacity: 0.3; transform: scale(0.8); } 40% { opacity: 1; transform: scale(1); } }

// ---------- 同步弹窗 ----------
:deep(.sync-modal-card) {
  border-radius: 20px !important;
  background: var(--surface-strong) !important;
  border: 1px solid var(--surface-border) !important;
  backdrop-filter: blur(20px);
  padding: 12px 8px !important;
}
.sync-icon { margin: 0 auto 10px; width: 48px; height: 48px; }
.sync-spin { animation: iconSpin 1.5s linear infinite; }
@keyframes iconSpin { to { transform: rotate(360deg); } }
.sync-title { font-family: var(--font-brand); font-size: 18px; font-weight: 700; margin: 0 0 6px; background: linear-gradient(135deg, #FF6B35, #A855F7); -webkit-background-clip: text; -webkit-text-fill-color: transparent; background-clip: text; }
.sync-status { font-size: 13px; color: var(--color-text-secondary); margin: 0 0 14px; min-height: 18px; }
.sync-bar-wrap { display: flex; align-items: center; gap: 8px; padding: 0 12px; }
.sync-bar { flex: 1; height: 8px; border-radius: 4px; background: rgba(240,138,96,0.12); overflow: hidden; }
.sync-bar-fill { height: 100%; border-radius: 4px; background: linear-gradient(90deg, #FF6B35, #A855F7); transition: width 0.4s ease; }
.sync-pct { font-size: 12px; font-weight: 600; color: var(--color-text-muted); min-width: 32px; text-align: right; }
.sync-hint { font-size: 11px; color: var(--color-text-muted); margin: 10px 0 0; }

// ---------- 响应式 ----------
@media (max-width: 480px) {
  .login-card { max-width: 100%; margin: 0 16px; padding: 28px 20px; }
  .brand { font-size: 26px; }
  .success-title { font-size: 18px; }
  .sync-title { font-size: 16px; }
}
</style>
