#pragma once

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <QReadWriteLock>
#include <unordered_map>
#include <memory>

/**
 * @brief 三级降级搜索：Trie 内存索引（本地搜索第一层）
 *
 * 设计：
 *  - 纯 C++，零外部依赖（无需 Boost.Locale/ICU）
 *  - Trie 前缀树，每个节点存储匹配条目 ID 集合
 *  - 中文字符按 UTF-16 码点（每个 QChar）建树
 *  - 搜索时支持前缀匹配 → 子串匹配两阶段
 *  - QReadWriteLock 保证读并发（UI 查）与写独占（后台建索引）
 *
 * 用法：
 *  @@code
 *    BoostSearchEngine engine;
 *    engine.buildFromCache(cacheArray);            // 从 SQLite 缓存构建
 *    QJsonArray results = engine.search("林俊杰");  // Trie 前缀检索
 *    engine.addEntry(songJson);                    // 增量插入单条
 *  @@code
 */
class BoostSearchEngine
{
public:
    BoostSearchEngine();
    ~BoostSearchEngine();

    /// 从 JSON 数组全量构建索引（线程安全）
    void buildIndex(const QJsonArray& entries);

    /// 增量插入单条歌曲元数据
    void addEntry(const QJsonObject& entry);

    /// 增量删除指定 musicId 的条目
    void removeEntry(qint64 musicId);

    /// Trie 检索：前缀 → 子串两阶段，返回匹配的歌曲 JSON 数组
    QJsonArray search(const QString& keyword, int limit = 30);

    /// 当前索引条目数
    int size() const;

    /// 清空索引
    void clear();

private:
    struct TrieNode {
        std::unordered_map<ushort, std::unique_ptr<TrieNode>> children;
        QVector<int> entryIds;
        bool hasEntries() const { return !entryIds.isEmpty(); }
    };

    void collectDescendantIds(TrieNode* node, QVector<int>& out) const;
    void insertCharSeq(int entryId, const QString& text);

    static constexpr int kMaxEntries = 50000;
    std::unique_ptr<TrieNode> m_root;
    QJsonArray m_entries;
    mutable QReadWriteLock m_lock;
};

/**
 * @brief 中文分词器：将字符串按 Unicode 码点切分为字素列表
 *
 * 中文无需复杂分词，直接按字符建 Trie 即可满足本地搜索精度。
 * 英文/数字按空格分词后也建 Trie。
 */
namespace TextTokenizer {
    /// 切分为单个字符（含英文按空格分）
    QStringList tokenize(const QString& text);
}
