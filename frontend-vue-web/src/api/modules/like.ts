import api from '../request'
import type { Song } from '@/types'

export interface CheckLikedResponse {
  liked: boolean
}

export function like(musicId: string): Promise<void> {
  return api.post('/like/' + musicId)
}

export function unlike(musicId: string): Promise<void> {
  return api.delete('/like/' + musicId)
}

export function checkLiked(musicId: string): Promise<CheckLikedResponse> {
  return api.get('/like/check/' + musicId)
}

export function getLikes(params?: { page?: number; pageSize?: number }): Promise<{ songs: Song[]; total: number }> {
  return api.get('/like/my', { params })
}