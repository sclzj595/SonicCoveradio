import type { LyricItem } from '@/types'

export function parseLrc(lrcText: string): LyricItem[] {
  if (!lrcText) return []
  const lines = lrcText.split('\n')
  const result: LyricItem[] = []
  const timeRe = /\[(\d{2}):(\d{2})\.(\d{2,3})\]/
  for (const line of lines) {
    const m = line.match(timeRe)
    if (!m) continue
    const min = parseInt(m[1], 10)
    const sec = parseInt(m[2], 10)
    const ms = parseInt(m[3], 10) * (m[3].length === 2 ? 10 : 1)
    const time = min * 60 + sec + ms / 1000
    const text = line.replace(timeRe, '').trim()
    if (!text) continue
    result.push({ time, text })
  }
  result.sort((a, b) => a.time - b.time)
  return result
}

export function parseLrcWithTranslation(lrcText: string, tlyricText: string): LyricItem[] {
  const lrcItems = parseLrc(lrcText)
  const tlyricItems = parseLrc(tlyricText)
  
  if (!tlyricItems.length) return lrcItems
  
  const tlyricMap = new Map<number, string>()
  for (const item of tlyricItems) {
    tlyricMap.set(item.time, item.text)
  }
  
  return lrcItems.map(item => ({
    ...item,
    translation: tlyricMap.get(item.time) || ''
  }))
}

export function findLrcIndex(lrcItems: LyricItem[], currentTime: number): number {
  if (!lrcItems.length) return -1
  let lo = 0, hi = lrcItems.length - 1
  while (lo <= hi) {
    const mid = (lo + hi) >>> 1
    if (lrcItems[mid].time <= currentTime) {
      lo = mid + 1
    } else {
      hi = mid - 1
    }
  }
  return hi
}