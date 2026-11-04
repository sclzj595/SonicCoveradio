import { get } from "../utils/request";
import type { SearchResult } from "../types";

export async function search(keyword: string, page = 1, pageSize = 20): Promise<SearchResult> {
  return get<SearchResult>("/search", { keywords: keyword, page, size: pageSize });
}

export async function suggest(keyword: string): Promise<{ suggestions: string[] }> {
  return get<{ suggestions: string[] }>("/search/suggest", { keywords: keyword });
}
