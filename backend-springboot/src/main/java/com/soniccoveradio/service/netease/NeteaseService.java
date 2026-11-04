package com.soniccoveradio.service.netease;

import com.alibaba.fastjson2.JSONObject;

public interface NeteaseService {

    JSONObject qrKey(Long platformUserId);

    JSONObject qrCreate(Long platformUserId);

    JSONObject qrCheck(String unikey, Long platformUserId);

    JSONObject search(Long platformUserId, String keywords, Integer limit);

    JSONObject hotSearch(Long platformUserId);

    JSONObject songUrl(Long platformUserId, Long songId, String quality);

    JSONObject lyric(Long platformUserId, Long songId);

    JSONObject playlistUser(Long platformUserId);

    JSONObject playlistTracks(Long platformUserId, Long playlistId);

    JSONObject bindStatus(Long platformUserId);

    JSONObject bindUnbind(Long platformUserId);

    // —— 推荐/发现 ——
    JSONObject recommendHome(Long platformUserId);

    JSONObject recommendDaily(Long platformUserId);

    JSONObject recommendSimilar(Long songId, Integer limit);

    JSONObject recommendSimiPlaylist(Long playlistId, Integer limit);

    JSONObject recommendToplist();

    JSONObject recommendToplistDetail(Long toplistId);

    JSONObject recommendCategories();
}