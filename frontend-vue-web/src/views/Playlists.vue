<script setup>
import { ref, onMounted } from 'vue'
import { useRouter } from 'vue-router'
import { usePlayerStore } from '@/store/player'
import { getPlaylists, deletePlaylist } from '@/api/modules/playlist'
import { triggerSync, getSyncLatest } from '@/api/modules/netease'
import { NButton, NModal, NInput, NSpace, NSpin } from 'naive-ui'

// 极简复制：navigator.clipboard + 无依赖
async function copyPlaylistLink(id) {
  try {
    await navigator.clipboard.writeText(`${window.location.origin}/playlist/${id}`)
  } catch {
    // fallback for older browsers / non-HTTPS
    const ta = document.createElement('textarea')
    ta.value = `${window.location.origin}/playlist/${id}`
    ta.style.position = 'fixed'; ta.style.opacity = '0'
    document.body.appendChild(ta)
    ta.select()
    document.execCommand('copy')
    document.body.removeChild(ta)
  }
}

const router = useRouter()
const player = usePlayerStore()
const list = ref([])
const loading = ref(true)
const syncing = ref(false)
const syncMsg = ref('')
const syncOk = ref(false)
const showCreate = ref(false)
const newName = ref('')

onMounted(() => load())
async function load() {
  loading.value = true
  try { list.value = await getPlaylists() || [] } catch (e) { console.error(e) }
  finally { loading.value = false }
}

async function doCreate() {
  const name = newName.value.trim()
  if (!name) return
  try {
    const { createPlaylist } = await import('@/api/modules/playlist')
    await createPlaylist({ name })
    showCreate.value = false
    newName.value = ''
    load()
  } catch (e) { console.error(e) }
}

async function doDelete(id) {
  if (!confirm('确定删除这个歌单吗？')) return
  try {
    await deletePlaylist(id)
    load()
  } catch (e) { console.error(e) }
}

// 触发网易云歌单同步
async function doSync() {
  syncing.value = true
  syncOk.value = false
  syncMsg.value = '正在触发同步...'
  try {
    const res = await triggerSync()
    syncMsg.value = '同步已启动，正在拉取曲目...（请稍候）'
    // 轮询同步进度（最多 120 次 × 2s = 4 分钟）
    for (let i = 0; i < 120; i++) {
      await new Promise(r => setTimeout(r, 2000))
      try {
        const status = await getSyncLatest()
        if (status?.status === 'success') {
          syncMsg.value = `同步完成！成功 ${status.successCount || 0} 首曲目`
          syncOk.value = true
          break
        } else if (status?.status === 'failed') {
          syncMsg.value = `同步失败：${status.errorMsg || '未知错误'}`
          break
        } else {
          syncMsg.value = `同步中... 已完成 ${status.successCount || 0} 首`
        }
      } catch { /* poll error, keep waiting */ }
    }
    if (!syncOk.value && syncing.value) syncMsg.value += '（可能仍在后台继续，请稍后刷新）'
    load() // 刷新歌单列表
  } catch (e) {
    syncMsg.value = `同步触发失败：${e.message || '请确认已绑定网易云账号'}`
  } finally {
    syncing.value = false
    setTimeout(() => { syncMsg.value = ''; syncOk.value = false }, 8000)
  }
}
</script>

<template>
  <div class="p-list">
    <div class="top-bar">
      <h2 class="page-title gradient-text">我的歌单</h2>
      <div class="top-actions">
        <n-button type="primary" size="small" round @click="doSync" :loading="syncing">同步网易云歌单</n-button>
        <n-button size="small" round @click="showCreate = true">新建歌单</n-button>
      </div>
    </div>

    <div v-if="syncMsg" class="sync-bar" :class="{ ok: syncOk }">{{ syncMsg }}</div>

    <n-spin v-if="loading" style="display:flex;justify-content:center;padding:40px" />

    <div v-else-if="!list.length" class="empty">
      <p class="empty-text">还没有歌单</p>
      <n-button size="small" @click="doSync" :loading="syncing">同步网易云歌单</n-button>
    </div>

    <div v-else class="grid">
      <div v-for="pl in list" :key="pl.id" class="card frosted-card" @click="router.push(`/playlist/${pl.id}`)">
        <div class="card-cover">
          <img v-if="pl.cover" :src="pl.cover" alt="" />
          <div v-else class="card-ph gradient-text">{{ pl.name?.charAt(0) }}</div>
          <span v-if="pl.source === 'netease'" class="source-tag netease">网易云同步</span>
          <span v-else class="source-tag local">本地自建</span>
        </div>
        <div class="card-info">
          <div class="card-name">{{ pl.name }}</div>
          <div class="card-sub">{{ pl.trackCount || 0 }} 首</div>
        </div>
        <button v-if="pl.source !== 'netease'" class="card-del" @click.stop="doDelete(pl.id)">
          <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><polyline points="3 6 5 6 21 6"/><path d="M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6m3 0V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2"/></svg>
        </button>
        <button class="card-copy" @click.stop="copyPlaylistLink(pl.id)" title="复制链接">
          <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><rect x="9" y="9" width="13" height="13" rx="2" ry="2"/><path d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1"/></svg>
        </button>
      </div>
    </div>

    <n-modal v-model:show="showCreate" preset="card" title="新建歌单" style="max-width:360px">
      <n-space vertical :size="12">
        <n-input v-model:value="newName" placeholder="歌单名称" @keyup.enter="doCreate" />
        <n-button type="primary" block round @click="doCreate">创建</n-button>
      </n-space>
    </n-modal>
  </div>
</template>

<style lang="scss" scoped>
.p-list {
  width: 100%;
  max-width: clamp(700px, 75vw, 1200px);
  margin: 0 auto;
  padding: clamp(20px, 2.5vw, 32px) clamp(20px, 3vw, 40px) clamp(32px, 4vw, 56px);
  background: rgba(40, 40, 48, 0.45);
  backdrop-filter: blur(20px) saturate(180%);
  -webkit-backdrop-filter: blur(20px) saturate(180%);
  border-radius: clamp(16px, 2vw, 24px);
  border: 1px solid rgba(255, 255, 255, 0.08);
  box-shadow: 0 6px 24px rgba(0, 0, 0, 0.22);
  margin-top: clamp(12px, 1.5vw, 20px);
}
.top-bar { display: flex; align-items: center; justify-content: space-between; margin-bottom: clamp(20px, 2.5vw, 32px); }
.top-actions { display: flex; gap: clamp(6px, 0.8vw, 10px); }
.page-title {
  font-family: var(--font-brand);
  font-size: clamp(22px, 2.8vw, 30px);
  font-weight: 700;
  padding-bottom: clamp(12px, 1.5vw, 16px);
  border-bottom: 1px solid rgba(255, 255, 255, 0.06);
}
.sync-bar { text-align: center; padding: clamp(6px, 0.8vw, 10px) clamp(12px, 1.5vw, 20px); margin-bottom: clamp(10px, 1.2vw, 14px); border-radius: var(--radius-sm); background: rgba(230,127,88,0.12); color: var(--color-text-secondary); font-size: clamp(12px, 1.4vw, 14px);
  &.ok { background: rgba(76,175,80,0.12); color: #4caf50; }
}
.empty { padding: clamp(60px, 10vw, 100px); text-align: center; display: flex; flex-direction: column; align-items: center; gap: clamp(10px, 1.2vw, 14px); }
.empty-text { color: var(--color-text-muted); }
.grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(clamp(160px, 20vw, 220px), 1fr));
  gap: clamp(20px, 2.5vw, 32px) clamp(16px, 2vw, 28px);
  padding: clamp(6px, 0.8vw, 10px) clamp(3px, 0.4vw, 6px) clamp(24px, 3vw, 40px);
}
.card {
  padding: clamp(10px, 1.2vw, 14px);
  cursor: pointer;
  position: relative;
  border-radius: clamp(14px, 1.8vw, 20px);
  background: rgba(40, 40, 48, 0.45);
  backdrop-filter: blur(20px) saturate(180%);
  -webkit-backdrop-filter: blur(20px) saturate(180%);
  border: 1px solid rgba(255, 255, 255, 0.08);
  box-shadow: 0 4px 18px rgba(0, 0, 0, 0.22);
  transition: transform 0.22s cubic-bezier(0.22, 0.61, 0.36, 1),
              box-shadow 0.22s cubic-bezier(0.22, 0.61, 0.36, 1),
              background 0.22s ease,
              border-color 0.22s ease;
}
.card:hover {
  transform: translateY(-4px) scale(1.015);
  background: rgba(56, 56, 66, 0.6);
  border-color: rgba(255, 140, 66, 0.35);
  box-shadow: 0 8px 26px rgba(230, 127, 88, 0.18), 0 4px 18px rgba(0, 0, 0, 0.3);
}
.card-cover {
  position: relative;
  width: 100%;
  aspect-ratio: 1;
  border-radius: clamp(10px, 1.4vw, 16px);
  overflow: hidden;
  margin-bottom: clamp(10px, 1.2vw, 14px);
  box-shadow: 0 4px 14px rgba(0, 0, 0, 0.25);
  img { width: 100%; height: 100%; object-fit: cover; }
  &::after {
    content: '';
    position: absolute;
    inset: 0;
    background: linear-gradient(180deg, rgba(0,0,0,0.18) 0%, transparent 28%, transparent 72%, rgba(0,0,0,0.18) 100%);
    pointer-events: none;
  }
}
.card-ph {
  width: 100%;
  height: 100%;
  display: flex;
  align-items: center;
  justify-content: center;
  background: var(--surface-strong);  /* cover fallback, not accent */
  font-size: clamp(28px, 3.5vw, 42px);
  font-weight: 700;
  color: #fff;
  text-shadow: 0 2px 8px rgba(0,0,0,0.3);
}
.card-name {
  font-size: clamp(13px, 1.5vw, 15px);
  font-weight: 600;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  color: var(--color-text-primary);
  margin-top: 2px;
}
.card-sub {
  font-size: clamp(11px, 1.3vw, 13px);
  color: var(--color-text-muted);
  margin-top: clamp(3px, 0.4vw, 5px);
  display: flex;
  align-items: center;
  gap: 4px;
  &::before {
    content: '';
    width: 4px; height: 4px;
    border-radius: 50%;
    background: var(--color-text-muted);
    opacity: 0.6;
  }
}
.card-del {
  position: absolute;
  top: clamp(12px, 1.4vw, 18px); right: clamp(12px, 1.4vw, 18px);
  width: clamp(26px, 3vw, 34px); height: clamp(26px, 3vw, 34px);
  display: flex; align-items: center; justify-content: center;
  border-radius: 50%;
  background: rgba(0, 0, 0, 0.45);
  backdrop-filter: blur(8px);
  -webkit-backdrop-filter: blur(8px);
  border: 1px solid rgba(255,255,255,0.12);
  opacity: 0;
  transition: opacity 0.18s ease, background 0.18s ease;
  cursor: pointer;
  color: rgba(255, 255, 255, 0.8);
  z-index: 2;
  &:hover { background: rgba(244, 63, 94, 0.6); color: #fff; }
  .card:hover & { opacity: 1; }
}
.card-copy {
  position: absolute;
  top: clamp(12px, 1.4vw, 18px); right: clamp(52px, 5.2vw, 64px);
  width: clamp(26px, 3vw, 34px); height: clamp(26px, 3vw, 34px);
  display: flex; align-items: center; justify-content: center;
  border-radius: 50%;
  background: rgba(0, 0, 0, 0.45);
  backdrop-filter: blur(8px);
  -webkit-backdrop-filter: blur(8px);
  border: 1px solid rgba(255,255,255,0.12);
  opacity: 0;
  transition: opacity 0.18s ease, background 0.18s ease;
  cursor: pointer;
  color: rgba(255, 255, 255, 0.8);
  z-index: 2;
  &:hover { background: rgba(162, 117, 216, 0.6); color: #fff; }
  .card:hover & { opacity: 1; }
}
.source-tag {
  position: absolute;
  top: clamp(12px, 1.4vw, 18px); left: clamp(12px, 1.4vw, 18px);
  font-size: clamp(9px, 1vw, 11px);
  padding: clamp(2px, 0.3vw, 4px) clamp(6px, 0.8vw, 10px);
  border-radius: clamp(8px, 1vw, 12px);
  font-weight: 600;
  color: #fff;
  backdrop-filter: blur(8px) saturate(180%);
  -webkit-backdrop-filter: blur(8px) saturate(180%);
  z-index: 2;
  letter-spacing: 0.3px;
  &.netease { background: rgba(226, 65, 65, 0.55); border: 1px solid rgba(255,255,255,0.18); }
  &.local   { background: rgba(162, 117, 216, 0.55); border: 1px solid rgba(255,255,255,0.18); }
}
</style>
