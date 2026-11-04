import api from '../request'
import type { Song } from '@/types'

export function searchNetease(keywords: string, limit = 30): Promise<{ songs: Song[] }> {
  return api.get('/netease/search', { params: { keywords, limit } })
}

export function getNeteaseDetail(songId: string): Promise<Song> {
  return api.get('/netease/song/' + songId)
}

export function getNeteaseLyric(songId: string): Promise<{ lyric: string; tlyric?: string }> {
  return api.get('/netease/lyric', { params: { id: songId } })
}

export function getNeteasePlaylist(playlistId: string): Promise<{ songs: Song[]; name: string }> {
  return api.get('/netease/playlist/tracks', { params: { id: playlistId } })
}

export function getQrKey(): Promise<{ unikey: string; platformUserId: number }> {
  return api.post('/netease/qr/key')
}

export function getQrCreate(): Promise<{ unikey: string; qrUrl: string; qrImg: string }> {
  return api.get('/netease/qr/create')
}

export function getQrCheck(unikey: string): Promise<{ code: number; message?: string; bound?: boolean; nickname?: string; neteaseUid?: number }> {
  return api.get('/netease/qr/check', { params: { unikey } })
}

export function getBindStatus(): Promise<{ bound: boolean; nickname?: string; avatar?: string }> {
  return api.get('/netease/bind/status')
}

export function unbindNetease(): Promise<{ unbound: boolean }> {
  return api.post('/netease/bind/unbind')
}

export function triggerSync(): Promise<{ recordId: number; status: string }> {
  return api.post('/netease/sync/playlists')
}

export function getSyncLatest(): Promise<{ songs: Song[]; status?: string; total?: number; successCount?: number; failedCount?: number }> {
  return api.get('/netease/sync/latest')
}