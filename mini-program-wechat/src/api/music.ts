import { get } from "../utils/request";
import type { PlayUrlResult, MusicId } from "../types";

export async function getPlayUrl(musicId: MusicId): Promise<PlayUrlResult> {
  return get<PlayUrlResult>(`/music/play/url/${musicId}`);
}

export async function getNeteasePlayUrl(sourceId: MusicId): Promise<PlayUrlResult> {
  return get<PlayUrlResult>(`/music/play/netease/${sourceId}`);
}

export async function getLyric(musicId: MusicId): Promise<{ lyric: string }> {
  return get<{ lyric: string }>(`/music/lyric/${musicId}`);
}
