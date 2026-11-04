import api from '../request'
import type { Song } from '@/types'

export interface RecordHistoryResponse {
  id: string
}

export function recordHistory(musicId: string, metadata?: { name?: string; artist?: string; coverUrl?: string; durationMs?: number }): Promise<RecordHistoryResponse> {
  return api.post('/history/add', { musicId, ...metadata })
}

export function getHistory(params?: { page?: number; size?: number }): Promise<{ list: Song[]; total: number; page: number; size: number }> {
  return api.get('/history', { params })
}

export function getRecentHistory(limit = 10): Promise<{ songs: Song[] }> {
  return api.get('/history/recent', { params: { limit } })
}