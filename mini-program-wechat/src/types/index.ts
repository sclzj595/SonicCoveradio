export type MusicId = string | number

export interface Song {
  id?: string
  musicId?: MusicId
  sourceId?: MusicId
  name: string
  artist: string
  album?: string
  cover?: string
  coverUrl?: string
  duration?: number
  source?: "netease" | "qq" | "minio" | "local"
  fee?: number
  lyric?: string
  trial?: boolean
}

export function toSongId(id: MusicId | undefined): string | undefined {
  if (id === undefined || id === null) return undefined
  return String(id)
}

export interface User {
  id: string
  username: string
  nickname?: string
  avatar?: string
  email?: string
  phone?: string
  status?: number
}

export interface Playlist {
  id: string
  name: string
  description?: string
  coverUrl?: string
  songCount?: number
  playCount?: number
  createdAt?: string
  updatedAt?: string
  userId?: string
}

export interface PlayQueue {
  songs: Song[]
  currentIndex: number
  playMode: "order" | "loop" | "random"
}

export interface PlayUrlResult {
  url?: string
  reason?: "vip_required" | "digital_album_required" | "trial_only" | "no_license" | string
  trial?: boolean
}

export interface ApiResponse<T = unknown> {
  code: number
  msg: string
  data: T
}

export interface SyncState {
  musicId?: string
  positionMs: number
  durationMs: number
  isPlaying: boolean
  playMode: string
  deviceId: string
  deviceName: string
  platform?: string
  musicName?: string
  name?: string
  artist?: string
  coverUrl?: string
  clientTimestamp: number
  activeDeviceId?: string
  activeDeviceName?: string
  version?: number
  updatedAt?: number
}

export interface DeviceInfo {
  deviceId: string
  deviceName: string
  platform?: string
  lastActive?: string
  lastSeenAt?: number
  isOnline?: boolean
}

export interface LyricItem {
  time: number
  text: string
  translation?: string
}

export interface SearchResult {
  songs: Song[]
  total?: number
  page?: number
  pageSize?: number
}

export type PlayMode = "order" | "loop" | "random"

export type PlaybackSpeed = 0.5 | 0.75 | 1.0 | 1.25 | 1.5 | 1.75 | 2.0
