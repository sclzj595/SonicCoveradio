import { get, post } from "../utils/request";
import type { Song } from "../types";

export async function getNeteasePlayUrl(sourceId: string | number): Promise<{ url?: string; reason?: string; trial?: boolean }> {
  return get<{ url?: string; reason?: string; trial?: boolean }>(`/music/play/netease/${sourceId}`);
}

export async function searchMultiSource(keyword: string, page = 1, pageSize = 20): Promise<{ songs: Song[]; total?: number }> {
  return get<{ songs: Song[]; total?: number }>("/search/multi", { keyword, page, pageSize });
}

export async function getRecommendFeed(): Promise<{ sections: Array<{ type: string; songs?: Song[]; playlists?: Array<{ id: string; name: string; coverUrl?: string }> }> }> {
  return get("/recommend/home");
}
