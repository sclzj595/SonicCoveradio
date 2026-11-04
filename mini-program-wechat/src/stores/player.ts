import { reactive, computed, ref } from "vue";
import type { Song, PlayMode, PlaybackSpeed, LyricItem } from "../types";
import { getPlayUrl } from "../api/music";
import { parseLrc } from "../utils/lrc";
import { deviceStore } from "./device";

interface PlayerState {
  current: Song | null;
  isPlaying: boolean;
  currentTime: number;
  duration: number;
  playMode: PlayMode;
  playbackSpeed: PlaybackSpeed;
  volume: number;
  lyrics: LyricItem[];
  currentLyricIndex: number;
  playUrl: string;
}

const state = reactive<PlayerState>({
  current: null,
  isPlaying: false,
  currentTime: 0,
  duration: 0,
  playMode: "order",
  playbackSpeed: 1.0,
  volume: 1.0,
  lyrics: [],
  currentLyricIndex: -1,
  playUrl: "",
});

let audioContext: UniApp.InnerAudioContext | null = null;
let progressTimer: ReturnType<typeof setInterval> | null = null;
let syncThrottleTimer: ReturnType<typeof setTimeout> | null = null;
let pendingSync = false;

const SYNC_THROTTLE_MS = 2000;

function throttledSync() {
  if (syncThrottleTimer) {
    pendingSync = true;
    return;
  }
  syncThrottleTimer = setTimeout(() => {
    syncNow();
    syncThrottleTimer = null;
    if (pendingSync) {
      pendingSync = false;
      throttledSync();
    }
  }, SYNC_THROTTLE_MS);
}

async function syncNow() {
  if (!state.current) return;
  try {
    await deviceStore.syncState(
      state.current,
      state.isPlaying,
      state.currentTime * 1000,
      state.duration * 1000,
      state.playMode
    );
  } catch {}
}

function createAudioContext(): UniApp.InnerAudioContext {
  if (!audioContext) {
    audioContext = uni.createInnerAudioContext();
    audioContext.onEnded(onEnded);
    audioContext.onTimeUpdate(onTimeUpdate);
    audioContext.onError(onError);
  }
  return audioContext;
}

function onTimeUpdate() {
  if (audioContext) {
    state.currentTime = audioContext.currentTime;
    if (state.lyrics.length > 0) {
      for (let i = state.lyrics.length - 1; i >= 0; i--) {
        if (state.currentTime >= state.lyrics[i].time) {
          state.currentLyricIndex = i;
          break;
        }
      }
    }
  }
}

function onEnded() {
  state.isPlaying = false;
  handleSongEnded();
}

function onError(err: unknown) {
  console.error("Audio error:", err);
  state.isPlaying = false;
}

async function loadSong(song: Song) {
  state.current = song;
  state.currentTime = 0;
  state.duration = song.duration || 0;

  try {
    const result = await getPlayUrl(song.musicId!);
    if (result.url) {
      state.playUrl = result.url;
      const ctx = createAudioContext();
      ctx.src = result.url;
      ctx.autoplay = true;
      ctx.playbackRate = state.playbackSpeed;
      ctx.volume = state.volume;
      play();

      if (song.lyric) {
        state.lyrics = parseLrc(song.lyric);
        state.currentLyricIndex = -1;
      }
      throttledSync();
    } else if (result.reason === "trial_only") {
      uni.showToast({
        title: "试听中",
        icon: "none",
      });
    }
  } catch (error) {
    console.error("Load song error:", error);
    uni.showToast({
      title: "加载失败",
      icon: "none",
    });
  }
}

function handleSongEnded() {
  switch (state.playMode) {
    case "order":
      if (queue.value && queue.value.length > 0) {
        const nextIndex = (currentIndex.value + 1) % queue.value.length;
        if (nextIndex === 0 && currentIndex.value > 0) {
          break;
        }
        currentIndex.value = nextIndex;
        if (queue.value[nextIndex]) {
          loadSong(queue.value[nextIndex]);
        }
      }
      break;
    case "loop":
      seek(0);
      play();
      break;
    case "random":
      if (queue.value && queue.value.length > 0) {
        const randomIndex = Math.floor(Math.random() * queue.value.length);
        currentIndex.value = randomIndex;
        if (queue.value[randomIndex]) {
          loadSong(queue.value[randomIndex]);
        }
      }
      break;
  }
}

const queue = ref<Song[]>([]);
const currentIndex = ref(0);

export const playerStore = {
  state,
  queue,
  currentIndex,
  currentLyric: computed(() => state.lyrics[state.currentLyricIndex] || null),
  playSong(song: Song) {
    loadSong(song);
  },
  playById(songs: Song[], index: number) {
    queue.value = songs;
    currentIndex.value = index;
    if (songs[index]) {
      loadSong(songs[index]);
    }
  },
  playList(songs: Song[], startIndex = 0) {
    queue.value = songs;
    currentIndex.value = startIndex;
    if (songs[startIndex]) {
      loadSong(songs[startIndex]);
    }
  },
  next() {
    if (queue.value && queue.value.length > 0) {
      const nextIndex = (currentIndex.value + 1) % queue.value.length;
      currentIndex.value = nextIndex;
      if (queue.value[nextIndex]) {
        loadSong(queue.value[nextIndex]);
      }
    }
  },
  prev() {
    if (queue.value && queue.value.length > 0) {
      let prevIndex: number;
      if (state.playMode === "random") {
        prevIndex = Math.floor(Math.random() * queue.value.length);
      } else {
        prevIndex = (currentIndex.value - 1 + queue.value.length) % queue.value.length;
      }
      currentIndex.value = prevIndex;
      if (queue.value[prevIndex]) {
        loadSong(queue.value[prevIndex]);
      }
    }
  },
  play() {
    if (audioContext) {
      audioContext.play();
      state.isPlaying = true;
      throttledSync();
    }
  },
  pause() {
    if (audioContext) {
      audioContext.pause();
      state.isPlaying = false;
      throttledSync();
    }
  },
  togglePlay() {
    if (state.isPlaying) {
      this.pause();
    } else {
      this.play();
    }
  },
  seek(time: number) {
    if (audioContext) {
      audioContext.seek(time);
      state.currentTime = time;
      throttledSync();
    }
  },
  setPlayMode(mode: PlayMode) {
    state.playMode = mode;
    uni.setStorageSync("playMode", mode);
    throttledSync();
  },
  togglePlayMode() {
    const modes: PlayMode[] = ["order", "loop", "random"];
    const currentIdx = modes.indexOf(state.playMode);
    const nextIdx = (currentIdx + 1) % modes.length;
    this.setPlayMode(modes[nextIdx]);
  },
  setPlaybackSpeed(speed: PlaybackSpeed) {
    state.playbackSpeed = speed;
    if (audioContext) {
      audioContext.playbackRate = speed;
    }
    uni.setStorageSync("playbackSpeed", String(speed));
  },
  setVolume(volume: number) {
    state.volume = Math.max(0, Math.min(1, volume));
    if (audioContext) {
      audioContext.volume = state.volume;
    }
  },
  getPlayModeIcon(): string {
    switch (state.playMode) {
      case "order":
        return "🔀";
      case "loop":
        return "🔁";
      case "random":
        return "🔀";
    }
  },
  getPlayModeText(): string {
    switch (state.playMode) {
      case "order":
        return "顺序播放";
      case "loop":
        return "单曲循环";
      case "random":
        return "随机播放";
    }
  },
  init() {
    const savedMode = uni.getStorageSync("playMode") as PlayMode | undefined;
    if (savedMode) {
      state.playMode = savedMode;
    }
    const savedSpeed = uni.getStorageSync("playbackSpeed") as PlaybackSpeed | undefined;
    if (savedSpeed) {
      state.playbackSpeed = savedSpeed;
    }
    createAudioContext();
  },
  destroy() {
    if (audioContext) {
      audioContext.destroy();
      audioContext = null;
    }
    if (progressTimer) {
      clearInterval(progressTimer);
      progressTimer = null;
    }
    if (syncThrottleTimer) {
      clearTimeout(syncThrottleTimer);
      syncThrottleTimer = null;
    }
  },
  isCurrentSong(song: Song): boolean {
    if (!state.current) return false;
    const currentId = state.current.id || state.current.musicId;
    const songId = song.id || song.musicId;
    return String(currentId) === String(songId);
  },
};
