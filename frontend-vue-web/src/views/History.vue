<script setup>
import { ref, onMounted, watch } from 'vue'
import { useRoute } from 'vue-router'
import { getHistory } from '@/api/modules/history'
import { usePlayerStore } from '@/store/player'
import SongRow from '@/components/SongRow.vue'
import { NSpin, NPagination } from 'naive-ui'

const player = usePlayerStore()
const route = useRoute()
const loading = ref(false)
const list = ref([])
const total = ref(0)
const page = ref(1)
const pageSize = 20

async function load() {
  loading.value = true
  try {
    const data = await getHistory({ page: page.value, size: pageSize })
    list.value = (data.list || []).map(s => ({
      ...s,
      musicId: String(s.musicId),
      album: s.album, cover: s.cover, duration: s.duration,
      name: s.name, artist: s.artist, source: s.source,
      sourceId: s.sourceId, fee: s.fee
    }))
    total.value = data.total || 0
  } catch (e) { console.error('Failed to load history:', e) }
  finally { loading.value = false }
}

watch(page, load)
watch(() => route.path, (path) => {
  if (path === '/history') load()
})
onMounted(load)
</script>

<template>
  <div class="p-history">
    <h2 class="page-title gradient-text">播放历史</h2>
    <n-spin v-if="loading" style="display:flex;justify-content:center;padding:40px" />
    <div v-else-if="!list.length" class="empty"><p class="empty-text">暂无播放历史</p></div>
    <template v-else>
      <SongRow v-for="(s,i) in list" :key="s.musicId+'-h'" :song="s" :index="i" @play="player.play(s)" />
      <div v-if="total > pageSize" class="pg"><n-pagination v-model:page="page" :page-size="pageSize" :item-count="total" /></div>
    </template>
  </div>
</template>

<style lang="scss" scoped>
.p-history {
  width: 100%;
  max-width: clamp(600px, 65vw, 960px);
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
.page-title {
  font-family: var(--font-brand);
  font-size: clamp(22px, 2.8vw, 30px);
  font-weight: 700;
  margin-bottom: clamp(16px, 2vw, 24px);
  padding-bottom: clamp(12px, 1.5vw, 16px);
  border-bottom: 1px solid rgba(255, 255, 255, 0.06);
}
.empty { padding: clamp(60px, 10vw, 100px); text-align: center; }
.empty-text { color: var(--color-text-muted); }
.pg { display: flex; justify-content: center; margin-top: clamp(20px, 2.5vw, 32px); }
</style>
