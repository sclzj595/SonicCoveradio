package com.soniccoveradio.core.facade;

import com.alibaba.fastjson2.JSON;
import com.alibaba.fastjson2.JSONObject;
import com.soniccoveradio.core.common.exception.NeteaseProxyException;
import com.soniccoveradio.config.NeteaseProxyConfig;
import lombok.extern.slf4j.Slf4j;
import okhttp3.HttpUrl;
import okhttp3.MediaType;
import okhttp3.OkHttpClient;
import okhttp3.Request;
import okhttp3.RequestBody;
import okhttp3.Response;
import org.springframework.beans.factory.annotation.Qualifier;
import org.springframework.stereotype.Component;

import java.io.IOException;
import java.util.HashMap;
import java.util.Map;
import java.util.Objects;

@Slf4j
@Component
public class NeteaseApiFacade {

    private static final MediaType JSON_TYPE = MediaType.parse("application/json; charset=utf-8");

    private final NeteaseProxyConfig config;
    private final OkHttpClient http;

    public NeteaseApiFacade(NeteaseProxyConfig config,
                            @Qualifier("neteaseProxyHttpClient") OkHttpClient http) {
        this.config = config;
        this.http = http;
    }

    public JSONObject qrKey(Object platformUserId) {
        Map<String, Object> body = new HashMap<>(2);
        body.put("platformUserId", platformUserId);
        return post("/qr/key", body, null).getJSONObject("data");
    }

    public JSONObject qrCreate(Object platformUserId) {
        Map<String, Object> q = new HashMap<>(1);
        q.put("platformUserId", platformUserId);
        return get("/qr/create", q, null).getJSONObject("data");
    }

    public JSONObject qrCheck(Object platformUserId, String unikey) {
        Map<String, Object> q = new HashMap<>(2);
        q.put("platformUserId", platformUserId);
        if (unikey != null && !unikey.isEmpty()) {
            q.put("unikey", unikey);
        }
        return get("/qr/check", q, platformUserId).getJSONObject("data");
    }

    public JSONObject search(Object platformUserId, String keywords, Integer limit) {
        Map<String, Object> q = new HashMap<>(2);
        q.put("keywords", keywords);
        if (limit != null) {
            q.put("limit", limit);
        }
        return get("/search", q, platformUserId).getJSONObject("data");
    }

    public JSONObject hotSearch(Object platformUserId) {
        return get("/search/hot", null, platformUserId).getJSONObject("data");
    }

    public JSONObject publicSearch(String keywords, Integer limit) {
        Map<String, Object> q = new HashMap<>(2);
        q.put("keywords", keywords);
        if (limit != null) {
            q.put("limit", limit);
        }
        return get("/search/public", q, null).getJSONObject("data");
    }

    public JSONObject publicHotSearch() {
        return get("/search/hot/public", null, null).getJSONObject("data");
    }

    public JSONObject searchSuggest(String keywords) {
        Map<String, Object> q = new HashMap<>(1);
        q.put("keywords", keywords);
        return get("/search/suggest", q, null).getJSONObject("data");
    }

    public JSONObject songUrl(Object platformUserId, Object songId, String quality) {
        Map<String, Object> q = new HashMap<>(2);
        q.put("id", songId);
        if (quality != null && !quality.isEmpty()) {
            q.put("quality", quality);
        }
        return get("/song/url", q, platformUserId).getJSONObject("data");
    }

    public JSONObject lyric(Object platformUserId, Object songId) {
        Map<String, Object> q = new HashMap<>(1);
        q.put("id", songId);
        return get("/lyric", q, platformUserId).getJSONObject("data");
    }

    public JSONObject playlistUser(Object platformUserId) {
        return get("/playlist/user", null, platformUserId).getJSONObject("data");
    }

    public JSONObject playlistTracks(Object platformUserId, Object playlistId) {
        Map<String, Object> q = new HashMap<>(1);
        q.put("id", playlistId);
        return get("/playlist/tracks", q, platformUserId).getJSONObject("data");
    }

    public JSONObject bindStatus(Object platformUserId) {
        return get("/bind/status", null, platformUserId).getJSONObject("data");
    }

    public JSONObject bindUnbind(Object platformUserId) {
        return post("/bind/unbind", null, platformUserId).getJSONObject("data");
    }

    // ============================================================
    // 推荐/发现 API ——— (新增)
    // ============================================================

    /** 首页发现（Section[] 聚合） */
    public JSONObject recommendHome(Object platformUserId) {
        return get("/recommend/home", null, platformUserId).getJSONObject("data");
    }

    /** 每日推荐歌曲 */
    public JSONObject recommendDaily(Object platformUserId) {
        return get("/recommend/daily", null, platformUserId).getJSONObject("data");
    }

    /** 相似歌曲 */
    public JSONObject recommendSimilar(Object songId, Integer limit) {
        Map<String, Object> q = new HashMap<>(2);
        q.put("songId", songId);
        if (limit != null) q.put("limit", limit);
        return get("/recommend/similar", q, null).getJSONObject("data");
    }

    /** 相似歌单 */
    public JSONObject recommendSimiPlaylist(Object playlistId, Integer limit) {
        Map<String, Object> q = new HashMap<>(2);
        q.put("playlistId", playlistId);
        if (limit != null) q.put("limit", limit);
        return get("/recommend/simiPlaylist", q, null).getJSONObject("data");
    }

    /** 排行榜列表 */
    public JSONObject recommendToplist() {
        return get("/recommend/toplist", null, null).getJSONObject("data");
    }

    /** 排行榜详情（含歌曲） */
    public JSONObject recommendToplistDetail(Object toplistId) {
        Map<String, Object> q = new HashMap<>(1);
        q.put("id", toplistId);
        return get("/recommend/toplist/detail", q, null).getJSONObject("data");
    }

    /** 歌单分类 */
    public JSONObject recommendCategories() {
        return get("/recommend/categories", null, null).getJSONObject("data");
    }

    // ============================================================

    private JSONObject get(String path, Map<String, Object> query, Object platformUserId) {
        HttpUrl.Builder urlBuilder = HttpUrl.parse(config.getBaseUrl() + path).newBuilder();
        if (query != null) {
            query.forEach((k, v) -> {
                if (v != null) {
                    urlBuilder.addQueryParameter(k, String.valueOf(v));
                }
            });
        }
        return exec(urlBuilder.build(), null, platformUserId);
    }

    private JSONObject post(String path, Map<String, Object> body, Object platformUserId) {
        HttpUrl url = Objects.requireNonNull(HttpUrl.parse(config.getBaseUrl() + path)).newBuilder().build();
        String payload = body == null ? "{}" : JSON.toJSONString(body);
        RequestBody rb = RequestBody.create(payload, JSON_TYPE);
        return exec(url, rb, platformUserId);
    }

    private JSONObject exec(HttpUrl url, RequestBody body, Object platformUserId) {
        Request.Builder rb = new Request.Builder()
                .url(url)
                .header("X-Proxy-Token", config.getInternalToken());
        if (platformUserId != null) {
            rb.header("X-Platform-User-Id", String.valueOf(platformUserId));
        }
        if (body != null) {
            rb.post(body);
        } else {
            rb.get();
        }
        Request req = rb.build();

        long start = System.currentTimeMillis();
        try (Response resp = http.newCall(req).execute()) {
            long cost = System.currentTimeMillis() - start;
            String respText = resp.body() != null ? resp.body().string() : "";
            JSONObject json = JSON.parseObject(respText);

            if (!resp.isSuccessful() || json == null) {
                log.warn("[NeteaseFacade] HTTP {} {} resp={} costMs={}",
                        resp.code(), url, respText, cost);
                throw NeteaseProxyException.apiError("netease proxy http error: " + resp.code());
            }

            int bizCode = json.getIntValue("code");
            if (bizCode != 200) {
                log.warn("[NeteaseFacade] biz fail {} {} code={} msg={} costMs={}",
                        req.method(), url, bizCode, json.getString("msg"), cost);
                throw new NeteaseProxyException(bizCode, json.getString("msg"));
            }

            log.debug("[NeteaseFacade] {} {} costMs={}", req.method(), url, cost);
            return json;
        } catch (NeteaseProxyException e) {
            throw e;
        } catch (IOException e) {
            long cost = System.currentTimeMillis() - start;
            log.error("[NeteaseFacade] io error {} {} costMs={}", req.method(), url, cost, e);
            throw NeteaseProxyException.apiError("netease proxy io error: " + e.getMessage());
        } catch (Exception e) {
            long cost = System.currentTimeMillis() - start;
            log.error("[NeteaseFacade] parse error {} {} costMs={}", req.method(), url, cost, e);
            throw NeteaseProxyException.apiError("netease proxy parse error: " + e.getMessage());
        }
    }
}
