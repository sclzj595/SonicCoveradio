package com.soniccoveradio.core.facade;

import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.data.redis.connection.RedisConnection;
import org.springframework.data.redis.core.RedisCallback;
import org.springframework.data.redis.core.RedisTemplate;
import org.springframework.stereotype.Component;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

/**
 * RedisSearch 门面（对应项目结构 core/facade/RedisSearchFacade.java）
 *
 * <p>全模块调用 RedisSearch 的「唯一入口」：封装 FT.CREATE / FT.DROPINDEX / FT.INFO / FT.SEARCH
 * 以及索引文档的 Hash 写入。业务层只调本类暴露的 Java 方法，不感知底层 Redis 命令细节。
 *
 * <p>所有命令通过 {@link RedisTemplate#execute(RedisCallback)} 拿原生 {@link RedisConnection}
 * 执行，绕开 RedisTemplate 序列化器，直接操作 byte[]，保证 FT.* 命令与 Hash 文档原样落库。
 *
 * <p>索引设计：
 * <ul>
 *   <li>索引名 {@code music_idx}，基于 Hash 类型，文档 key 前缀 {@code music:}</li>
 *   <li>Schema：name TEXT(权重 2.0) / artist TEXT(权重 1.0) / album TEXT(权重 0.5)</li>
 * </ul>
 */
@Slf4j
@Component
@RequiredArgsConstructor
public class RedisSearchFacade {

    public static final String INDEX_NAME = "music_idx";
    public static final String DOC_PREFIX = "music:";

    /** 单次检索的方法级超时（毫秒），小于 spring.redis.timeout 以便快速失败并优雅降级 */
    private static final long SEARCH_TIMEOUT_MS = 3000L;

    private final RedisTemplate<String, Object> redisTemplate;

    /* ============================================================
     * 索引管理
     * ============================================================ */

    /**
     * 创建 music 索引（已存在则跳过）
     *
     * <p>FT.CREATE music_idx ON HASH PREFIX 1 music:
     *   SCHEMA name TEXT WEIGHT 2.0 artist TEXT WEIGHT 1.0 album TEXT WEIGHT 0.5
     */
    public boolean createIndex() {
        if (indexExists()) {
            log.info("[RedisSearch] index {} already exists, skip create", INDEX_NAME);
            return false;
        }
        redisTemplate.execute((RedisCallback<Void>) conn -> {
            conn.execute("FT.CREATE",
                    INDEX_NAME.getBytes(StandardCharsets.UTF_8),
                    "ON".getBytes(StandardCharsets.UTF_8),
                    "HASH".getBytes(StandardCharsets.UTF_8),
                    "PREFIX".getBytes(StandardCharsets.UTF_8),
                    "1".getBytes(StandardCharsets.UTF_8),
                    DOC_PREFIX.getBytes(StandardCharsets.UTF_8),
                    "SCHEMA".getBytes(StandardCharsets.UTF_8),
                    "name".getBytes(StandardCharsets.UTF_8),
                    "TEXT".getBytes(StandardCharsets.UTF_8),
                    "WEIGHT".getBytes(StandardCharsets.UTF_8),
                    "2.0".getBytes(StandardCharsets.UTF_8),
                    "artist".getBytes(StandardCharsets.UTF_8),
                    "TEXT".getBytes(StandardCharsets.UTF_8),
                    "WEIGHT".getBytes(StandardCharsets.UTF_8),
                    "1.0".getBytes(StandardCharsets.UTF_8),
                    "album".getBytes(StandardCharsets.UTF_8),
                    "TEXT".getBytes(StandardCharsets.UTF_8),
                    "WEIGHT".getBytes(StandardCharsets.UTF_8),
                    "0.5".getBytes(StandardCharsets.UTF_8)
            );
            return null;
        });
        log.info("[RedisSearch] index {} created", INDEX_NAME);
        return true;
    }

    /** 删除索引（不删文档数据） */
    public void dropIndex() {
        if (!indexExists()) {
            return;
        }
        redisTemplate.execute((RedisCallback<Void>) conn -> {
            conn.execute("FT.DROPINDEX", INDEX_NAME.getBytes(StandardCharsets.UTF_8));
            return null;
        });
        log.info("[RedisSearch] index {} dropped", INDEX_NAME);
    }

    /** 索引是否存在（FT.INFO 成功即存在，异常即不存在） */
    public boolean indexExists() {
        try {
            redisTemplate.execute((RedisCallback<Object>) conn ->
                    conn.execute("FT.INFO", INDEX_NAME.getBytes(StandardCharsets.UTF_8)));
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    /* ============================================================
     * 文档写入
     * ============================================================ */

    /**
     * 写入/更新单条 music 文档到 Redis Hash（供索引消费）
     *
     * <p>key = music:{musicId}，字段：name / artist / album / cover / duration / source / sourceId / fee
     */
    public void upsertDoc(Long musicId, Map<String, String> fields) {
        if (musicId == null || fields == null || fields.isEmpty()) {
            return;
        }
        String key = DOC_PREFIX + musicId;
        redisTemplate.execute((RedisCallback<Void>) conn -> {
            byte[] keyBytes = key.getBytes(StandardCharsets.UTF_8);
            // 先删旧字段避免残留
            conn.del(keyBytes);
            for (Map.Entry<String, String> e : fields.entrySet()) {
                if (e.getValue() == null) {
                    continue;
                }
                conn.hSet(keyBytes,
                        e.getKey().getBytes(StandardCharsets.UTF_8),
                        e.getValue().getBytes(StandardCharsets.UTF_8));
            }
            return null;
        });
    }

    /** 删除单条文档 */
    public void removeDoc(Long musicId) {
        if (musicId == null) {
            return;
        }
        redisTemplate.execute((RedisCallback<Void>) conn -> {
            conn.del((DOC_PREFIX + musicId).getBytes(StandardCharsets.UTF_8));
            return null;
        });
    }

    /* ============================================================
     * 检索
     * ============================================================ */

    /**
     * 执行检索
     *
     * @param keywords 关键词（原样传入，RedisSearch 对中文做分词匹配）
     * @param offset   偏移量
     * @param limit    每页条数
     * @return 命中总数 + 文档列表（每个文档含 docId 与字段 map）
     */
    public SearchRawResult search(String keywords, int offset, int limit) {
        long start = System.currentTimeMillis();
        SearchRawResult result;
        try {
            CompletableFuture<SearchRawResult> future = CompletableFuture.supplyAsync(() -> {
                Object raw = redisTemplate.execute((RedisCallback<Object>) conn -> {
                    List<byte[]> args = new ArrayList<>(8);
                    args.add(INDEX_NAME.getBytes(StandardCharsets.UTF_8));
                    args.add(("\"" + escape(keywords) + "\"").getBytes(StandardCharsets.UTF_8));
                    args.add("LIMIT".getBytes(StandardCharsets.UTF_8));
                    args.add(String.valueOf(offset).getBytes(StandardCharsets.UTF_8));
                    args.add(String.valueOf(limit).getBytes(StandardCharsets.UTF_8));
                    return conn.execute("FT.SEARCH", args.toArray(new byte[0][]));
                });
                return parseSearchResult(raw);
            });
            result = future.get(SEARCH_TIMEOUT_MS, TimeUnit.MILLISECONDS);
        } catch (TimeoutException e) {
            log.warn("[RedisSearch] search timeout keywords={} timeoutMs={}", keywords, SEARCH_TIMEOUT_MS);
            result = new SearchRawResult();
        } catch (ExecutionException e) {
            Throwable cause = e.getCause() == null ? e : e.getCause();
            log.error("[RedisSearch] search error keywords={} cause={}", keywords, cause.toString());
            result = new SearchRawResult();
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            log.warn("[RedisSearch] search interrupted keywords={}", keywords);
            result = new SearchRawResult();
        }
        long cost = System.currentTimeMillis() - start;
        log.debug("[RedisSearch] search keywords={} total={} costMs={}", keywords, result.total, cost);
        return result;
    }

    /* ============================================================
     * 私有工具
     * ============================================================ */

    /** 转义查询串中的特殊字符，避免破坏 FT.SEARCH 查询语法 */
    private String escape(String s) {
        if (s == null) {
            return "";
        }
        return s.replace("\"", "\\\"").replace("\\", "\\\\");
    }

    /**
     * 解析 FT.SEARCH 返回结构：
     * <pre>
     * [total, docId1, [f1,v1,f2,v2,...], docId2, [...], ...]
     * </pre>
     */
    @SuppressWarnings("unchecked")
    private SearchRawResult parseSearchResult(Object raw) {
        SearchRawResult result = new SearchRawResult();
        if (!(raw instanceof List)) {
            return result;
        }
        List<Object> list = (List<Object>) raw;
        if (list.isEmpty()) {
            return result;
        }
        // 第一个元素是总数
        Object totalObj = list.get(0);
        result.total = toLong(totalObj);

        // 后续元素两两一组：docId + fields(可能为 null / List)
        for (int i = 1; i < list.size(); i += 2) {
            if (i + 1 >= list.size()) {
                break;
            }
            String docId = String.valueOf(list.get(i));
            Map<String, String> fields = parseFields(list.get(i + 1));
            SearchRawResult.Doc doc = new SearchRawResult.Doc();
            doc.id = docId;
            doc.fields = fields;
            result.docs.add(doc);
        }
        return result;
    }

    @SuppressWarnings("unchecked")
    private Map<String, String> parseFields(Object rawFields) {
        Map<String, String> map = new LinkedHashMap<>();
        if (!(rawFields instanceof List)) {
            return map;
        }
        List<Object> arr = (List<Object>) rawFields;
        // [field1, value1, field2, value2, ...]
        for (int i = 0; i + 1 < arr.size(); i += 2) {
            String k = bytesToString(arr.get(i));
            String v = bytesToString(arr.get(i + 1));
            map.put(k, v);
        }
        return map;
    }

    private String bytesToString(Object o) {
        if (o == null) {
            return null;
        }
        if (o instanceof byte[]) {
            return new String((byte[]) o, StandardCharsets.UTF_8);
        }
        return String.valueOf(o);
    }

    private long toLong(Object o) {
        if (o instanceof Number) {
            return ((Number) o).longValue();
        }
        if (o instanceof byte[]) {
            return Long.parseLong(new String((byte[]) o, StandardCharsets.UTF_8));
        }
        return 0L;
    }

    /* ============================================================
     * 返回结构
     * ============================================================ */

    public static class SearchRawResult {
        public long total;
        public List<Doc> docs = new ArrayList<>();
        public static class Doc {
            public String id;
            public Map<String, String> fields;
        }
    }
}
