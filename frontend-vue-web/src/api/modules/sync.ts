import api from '../request'
import type { SyncState, DeviceInfo } from '@/types'

export function pushSync(data: SyncState): Promise<void> {
  return api.post('/v1/sync/push', data)
}

export function pollSync(): Promise<SyncState | null> {
  return api.get('/v1/sync/poll')
}

export function resumeSync(deviceId: string): Promise<SyncState | null> {
  return api.get('/v1/sync/resume', { params: { deviceId } })
}

export function listDevices(): Promise<DeviceInfo[]> {
  return api.get('/v1/sync/devices')
}