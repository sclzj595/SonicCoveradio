import type { LyricItem } from "../types";

export function parseLrc(lrcText: string): LyricItem[] {
  const lines = lrcText.split("\n");
  const items: LyricItem[] = [];
  const timePattern = /\[(\d{2}):(\d{2})\.(\d{2,3})\]/g;

  for (const line of lines) {
    const matches = [...line.matchAll(timePattern)];
    let text = line.replace(timePattern, "").trim();

    if (!text || matches.length === 0) continue;

    for (const match of matches) {
      const minutes = parseInt(match[1], 10);
      const seconds = parseInt(match[2], 10);
      const milliseconds = match[3].length === 2 ? parseInt(match[3], 10) * 10 : parseInt(match[3], 10);
      const time = minutes * 60 + seconds + milliseconds / 1000;

      items.push({ time, text });
    }
  }

  return items.sort((a, b) => a.time - b.time);
}

export function findCurrentLyric(items: LyricItem[], currentTime: number): number {
  for (let i = items.length - 1; i >= 0; i--) {
    if (currentTime >= items[i].time) {
      return i;
    }
  }
  return -1;
}
