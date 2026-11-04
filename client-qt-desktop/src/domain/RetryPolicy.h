#pragma once

#include "domain/PlaybackModels.h"
#include <QtMath>
#include <algorithm>

// ============================================================
// Phase 2：RetryPolicy —— 音质降级 + 指数退避重试策略
//
// 替代旧架构硬编码的指数退避逻辑
// 提供可配置的重试次数、降级链、退避因子
//
// 典型配置：
//   RetryPolicies::standardQualityDegradation()
//     → JYMaster → HiRes → Lossless → ExHigh → Standard
//     最多 5 次重试，退避: 300ms → 390ms → 507ms → ...
// ============================================================

struct RetryPolicy {
    int maxRetries = 5;
    QVector<AudioQuality> qualityChain = kQualityDegradationChain;
    int baseDelayMs = 500;
    float backoffMultiplier = 1.5f;
    int maxDelayMs = 5000;

    /// 计算第 attempt 次重试的延迟（0-based）
    int delayForAttempt(int attempt) const {
        if (attempt <= 0) return 0;
        int delay = static_cast<int>(baseDelayMs * qPow(backoffMultiplier, (std::min)(attempt - 1, 10)));
        return (std::min)(delay, maxDelayMs);
    }

    /// 获取第 attempt 次的目标音质
    AudioQuality qualityForAttempt(int attempt) const {
        if (attempt < 0 || attempt >= qualityChain.size())
            return AudioQuality::Standard;
        return qualityChain[attempt];
    }

    bool isValid() const {
        return maxRetries > 0 && !qualityChain.isEmpty();
    }
};

// 预定义策略
namespace RetryPolicies {

    /// 标准音质尝试链：从 Standard 开始，逐步尝试更高音质，5 次重试
    inline RetryPolicy standardQualityDegradation() {
        RetryPolicy p;
        p.maxRetries = 5;
        p.qualityChain = kQualityDegradationChain;  // Standard → ExHigh → Lossless → HiRes → JYMaster
        p.baseDelayMs = 300;
        p.backoffMultiplier = 1.3f;
        p.maxDelayMs = 3000;
        return p;
    }

    /// 快速降级（仅尝试 ExHigh → Standard）
    inline RetryPolicy quickFallback() {
        RetryPolicy p;
        p.maxRetries = 2;
        p.qualityChain = {AudioQuality::ExHigh, AudioQuality::Standard};
        p.baseDelayMs = 100;
        p.backoffMultiplier = 1.0f;
        return p;
    }

    /// 仅主音源，不降级
    inline RetryPolicy noDegradation() {
        RetryPolicy p;
        p.maxRetries = 1;
        p.qualityChain = {AudioQuality::ExHigh};
        p.baseDelayMs = 0;
        return p;
    }
}
