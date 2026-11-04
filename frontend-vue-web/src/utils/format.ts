export function formatDuration(ms: number | null | undefined): string {
  if (ms == null || ms <= 0) return '00:00'
  const total = Math.floor(ms / 1000)
  const m = Math.floor(total / 60)
  const s = total % 60
  return String(m).padStart(2, '0') + ':' + String(s).padStart(2, '0')
}

export function formatTime(seconds: number | null | undefined): string {
  if (seconds == null || seconds <= 0) return '00:00'
  const m = Math.floor(seconds / 60)
  const s = Math.floor(seconds % 60)
  return String(m).padStart(2, '0') + ':' + String(s).padStart(2, '0')
}

export function formatBytes(bytes: number | null | undefined): string {
  if (!bytes) return ''
  const units = ['B', 'KB', 'MB', 'GB']
  let i = 0
  let v = bytes
  while (v >= 1024 && i < units.length - 1) {
    v /= 1024
    i++
  }
  return v.toFixed(i === 0 ? 0 : 1) + ' ' + units[i]
}

export function sourceLabel(source: string | undefined): string {
  const map: Record<string, string> = { netease: '网易云', minio: '自建库', local: '自建库', qq: 'QQ' }
  return map[source || ''] || source || '未知'
}