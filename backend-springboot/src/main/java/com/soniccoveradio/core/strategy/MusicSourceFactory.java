package com.soniccoveradio.core.strategy;

import com.soniccoveradio.entity.business.MusicEntity;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Component;

import javax.annotation.PostConstruct;
import java.util.List;
import java.util.Map;
import java.util.function.Function;
import java.util.stream.Collectors;

/**
 * 音源策略工厂（对应项目结构 core/strategy/MusicSourceFactory.java）
 *
 * <p>启动时收集所有 {@link MusicSourceStrategy} 实现按 {@code getSource()} 建索引；
 * 运行时根据 {@code MusicEntity.source} 字段查表分发。
 *
 * <p>新增音源只需新建实现类并标注 {@code @Component}，无需修改本工厂。
 */
@Slf4j
@Component
@RequiredArgsConstructor
public class MusicSourceFactory {

    private final List<MusicSourceStrategy> strategies;

    private Map<String, MusicSourceStrategy> strategyMap;

    @PostConstruct
    public void init() {
        strategyMap = strategies.stream()
                .collect(Collectors.toMap(
                        s -> s.getSource().toLowerCase(),
                        Function.identity(),
                        (a, b) -> a
                ));
        log.info("[MusicSourceFactory] registered strategies: {}", strategyMap.keySet());
    }

    /**
     * 按歌曲实体取策略
     *
     * @throws IllegalStateException 无对应策略
     */
    public MusicSourceStrategy get(MusicEntity music) {
        if (music == null || music.getSource() == null) {
            throw new IllegalArgumentException("music or music.source is null");
        }
        MusicSourceStrategy s = strategyMap.get(music.getSource().toLowerCase());
        if (s == null) {
            throw new IllegalStateException("no MusicSourceStrategy for source: " + music.getSource());
        }
        return s;
    }

    /** 按源标识直接取策略 */
    public MusicSourceStrategy get(String source) {
        MusicSourceStrategy s = strategyMap.get(source == null ? "" : source.toLowerCase());
        if (s == null) {
            throw new IllegalStateException("no MusicSourceStrategy for source: " + source);
        }
        return s;
    }
}
