import api from '../request'
import type { Song, PlayUrlResult } from '@/types'

export interface GetLyricResponse {
  lyric: string
  tlyric?: string
}

export function getPlayUrl(musicId: string): Promise<PlayUrlResult> {
  return api.get('/music/play/' + musicId)
}

export function getLyric(musicId: string): Promise<GetLyricResponse> {
  return api.get('/music/lyric/' + musicId)
}

export function getDetail(musicId: string): Promise<Song> {
  return api.get('/music/detail/' + musicId)
}

export function getNeteasePlayUrl(songId: string): Promise<PlayUrlResult> {
  return api.get('/music/play/netease/' + songId)
}