<script setup>
import { formatDuration, sourceLabel } from '@/utils/format'
import { Play } from 'lucide-vue-next'

const props = defineProps({
  song: { type: Object, required: true },
  index: { type: Number, default: 0 }
})

const emit = defineEmits(['play'])
</script>

<template>
  <div class="song-row" @click="emit('play', song)">
    <!-- 封面 -->
    <div class="cover-wrap">
      <img v-if="song.cover" :src="song.cover" class="cover" alt="" />
      <div v-else class="cover-placeholder">{{ index + 1 }}</div>
      <div class="play-overlay">
        <Play class="play-icon" :size="22" fill="white" />
      </div>
    </div>

    <!-- 信息 -->
    <div class="info">
      <div class="name">{{ song.name }}</div>
      <div class="sub">
        <span class="artist">{{ song.artist || '未知歌手' }}</span>
        <span class="tag" v-if="song.source">{{ sourceLabel(song.source) }}</span>
        <span class="tag vip" v-if="song.fee === 1">VIP</span>
        <span class="tag album" v-if="song.fee === 4">专辑</span>
      </div>
    </div>

    <!-- 时长 -->
    <span class="duration">{{ formatDuration(song.duration) }}</span>
    <!-- 右侧操作插槽（删除等，按需传入） -->
    <slot name="action" />
  </div>
</template>

<style lang="scss" scoped>
.song-row {
  display: flex;
  align-items: center;
  gap: 14px;
  padding: 10px 14px;
  margin: 4px 0;
  border-radius: 16px;
  cursor: pointer;
  transition:
    background 0.22s cubic-bezier(0.22, 0.61, 0.36, 1),
    transform 0.18s ease;

  &:hover {
    background: rgba(255, 140, 66, 0.08);
    transform: translateX(2px);
    .play-overlay {
      opacity: 1;
      .play-icon { transform: scale(1); }
    }
    .cover-wrap {
      box-shadow: 0 4px 18px rgba(255, 140, 66, 0.25), 0 0 0 2px rgba(255, 107, 53, 0.15);
    }
  }
  &:active { transform: scale(0.998); }
}

.cover-wrap {
  position: relative;
  width: 52px;
  height: 52px;
  flex-shrink: 0;
  border-radius: 12px;
  overflow: hidden;
  box-shadow: 0 2px 8px rgba(0, 0, 0, 0.18);
  transition: box-shadow 0.22s ease;
  background: var(--surface-strong);  /* cover placeholder */
}

.cover {
  width: 100%;
  height: 100%;
  object-fit: cover;
  display: block;
}

.cover-placeholder {
  width: 100%;
  height: 100%;
  display: flex;
  align-items: center;
  justify-content: center;
  color: #fff;
  font-size: 16px;
  font-weight: 700;
  text-shadow: 0 1px 3px rgba(0,0,0,0.3);
}

.play-overlay {
  position: absolute;
  inset: 0;
  background: linear-gradient(135deg, rgba(255,107,53,0.55) 0%, rgba(168,85,247,0.55) 100%);
  backdrop-filter: blur(4px);
  -webkit-backdrop-filter: blur(4px);
  display: flex;
  align-items: center;
  justify-content: center;
  opacity: 0;
  transition: opacity 0.22s ease;
  border-radius: 12px;
}

.play-icon {
  transform: scale(0.8);
  transition: transform 0.25s cubic-bezier(0.34, 1.56, 0.64, 1);
  filter: drop-shadow(0 2px 6px rgba(0,0,0,0.3));
}

.info {
  flex: 1;
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 4px;
}

.name {
  font-size: 14px;
  font-weight: 500;
  color: var(--color-text-primary);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  letter-spacing: 0.1px;
}

.sub {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}

.artist {
  font-size: 12px;
  color: var(--color-text-muted);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  max-width: 160px;
}

.tag {
  font-size: 10px;
  padding: 2px 7px;
  border-radius: 8px;
  color: #fff;
  font-weight: 500;
  letter-spacing: 0.3px;
  flex-shrink: 0;
  &.vip { background: linear-gradient(135deg, #F08A60, #E67F58); }
  &.album { background: linear-gradient(135deg, #A275D8, #9164C7); }
  &:not(.vip):not(.album) { background: rgba(168, 85, 247, 0.7); }
}

/* 当前播放高亮（由父组件透传 :class="{active}" 到根元素） */
.song-row.active {
  background: rgba(255, 140, 66, 0.12);
  .name { color: var(--color-primary); font-weight: 600; }
}

.duration {
  font-size: 12px;
  color: var(--color-text-muted);
  flex-shrink: 0;
  font-variant-numeric: tabular-nums;
}
</style>
