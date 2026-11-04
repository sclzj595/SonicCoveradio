#include "BoostSearchEngine.h"
#include <QSet>
#include <QRegularExpression>
#include <QDebug>

// ========== TextTokenizer ==========
QStringList TextTokenizer::tokenize(const QString& text)
{
    QStringList tokens;
    if (text.isEmpty()) return tokens;

    // 按空格分词（英文场景），再逐字符拆分（中文场景）
    const QString lower = text.toLower();
    const QStringList words = lower.split(QRegularExpression("[\\s,\\.;:!?]+"), Qt::SkipEmptyParts);

    for (const QString& word : words) {
        for (const QChar& ch : word) {
            tokens.append(QString(ch));
        }
        // 也保留完整单词作为 token，支持完整英文词匹配
        if (word.size() > 1)
            tokens.append(word);
    }
    return tokens;
}

// ========== BoostSearchEngine ==========
BoostSearchEngine::BoostSearchEngine()
    : m_root(std::make_unique<TrieNode>())
{
}

BoostSearchEngine::~BoostSearchEngine() = default;

void BoostSearchEngine::buildIndex(const QJsonArray& entries)
{
    QWriteLocker lock(&m_lock);
    m_entries = entries;
    m_root = std::make_unique<TrieNode>();

    for (int i = 0; i < m_entries.size(); ++i) {
        QJsonObject obj = m_entries[i].toObject();
        // 索引 name / artist / album 三个字段
        QString text = obj["name"].toString()
                     + " " + obj["artist"].toString()
                     + " " + obj["album"].toString();
        insertCharSeq(i, text);
    }
    qDebug() << "[BoostSearchEngine] index built, entries:" << m_entries.size();
}

void BoostSearchEngine::addEntry(const QJsonObject& entry)
{
    QWriteLocker lock(&m_lock);
    if (m_entries.size() >= kMaxEntries)
        return;
    int id = m_entries.size();
    m_entries.append(entry);

    QString text = entry["name"].toString()
                 + " " + entry["artist"].toString()
                 + " " + entry["album"].toString();
    insertCharSeq(id, text);
}

void BoostSearchEngine::removeEntry(qint64 musicId)
{
    QWriteLocker lock(&m_lock);
    // 简单重建索引（删除后重建比维护删除高效，且频率低）
    QJsonArray newEntries;
    for (const QJsonValue& v : m_entries) {
        if (v.toObject()["musicId"].toVariant().toLongLong() != musicId)
            newEntries.append(v);
    }
    buildIndex(newEntries);
}

QJsonArray BoostSearchEngine::search(const QString& keyword, int limit)
{
    QReadLocker lock(&m_lock);

    QJsonArray results;
    if (keyword.trimmed().isEmpty() || m_entries.isEmpty()) return results;

    const QString kw = keyword.trimmed().toLower();
    QSet<int> matchedIds;  // 去重

    // ─── 阶段1：前缀匹配（Trie精确走前缀路径） ───
    TrieNode* node = m_root.get();
    // 尝试前缀匹配整个 keyword
    bool prefixMatched = true;
    for (const QChar& ch : kw) {
        auto it = node->children.find(ch.unicode());
        if (it == node->children.end()) {
            prefixMatched = false;
            break;
        }
        node = it->second.get();
    }
    if (prefixMatched) {
        // 收集当前节点及其所有后代的 entryIds
        QVector<int> ids;
        collectDescendantIds(node, ids);
        for (int id : ids) matchedIds.insert(id);
    }

    // ─── 阶段2：子串匹配（Trie未命中，按token逐字检索合并） ───
    if (matchedIds.isEmpty()) {
        // 对关键词的每个字符在 Trie 中独立前缀匹配，交集
        const QStringList chars = TextTokenizer::tokenize(kw);
        if (!chars.isEmpty()) {
            bool first = true;
            for (const QString& ch : chars) {
                if (ch.isEmpty()) continue;
                QSet<int> charMatches;
                TrieNode* cn = m_root.get();
                auto it = cn->children.find(ch[0].unicode());
                if (it != cn->children.end()) {
                    QVector<int> ids;
                    collectDescendantIds(it->second.get(), ids);
                    for (int id : ids) charMatches.insert(id);
                }
                if (first) {
                    matchedIds = charMatches;
                    first = false;
                } else {
                    matchedIds = matchedIds.intersect(charMatches);
                }
                if (matchedIds.isEmpty()) break;
            }
        }
    }

    // ─── 阶段3：兜底直接遍历（Trie全未命中） ───
    if (matchedIds.isEmpty()) {
        for (int i = 0; i < m_entries.size(); ++i) {
            QJsonObject o = m_entries[i].toObject();
            QString text = (o["name"].toString() + " " + o["artist"].toString() + " " + o["album"].toString()).toLower();
            if (text.contains(kw))
                matchedIds.insert(i);
        }
    }

    // 收集结果，按原顺序输出
    for (int i = 0; i < m_entries.size() && results.size() < limit; ++i) {
        if (matchedIds.contains(i))
            results.append(m_entries[i]);
    }

    return results;
}

int BoostSearchEngine::size() const
{
    QReadLocker lock(&m_lock);
    return m_entries.size();
}

void BoostSearchEngine::clear()
{
    QWriteLocker lock(&m_lock);
    m_root = std::make_unique<TrieNode>();
    m_entries = QJsonArray();
}

void BoostSearchEngine::insertCharSeq(int entryId, const QString& text)
{
    // 对 text 中每个字素插入 Trie，每个前缀路径的末端记录 entryId
    const QString lower = text.toLower();
    // 按字符逐一插入路径
    for (int start = 0; start < lower.size(); ++start) {
        TrieNode* cur = m_root.get();
        for (int i = start; i < lower.size(); ++i) {
            ushort uc = lower[i].unicode();
            auto& child = cur->children[uc];
            if (!child) child = std::make_unique<TrieNode>();
            cur = child.get();
            // 沿途节点都记录 entryId（支持子串匹配）
            if (!cur->entryIds.isEmpty() && cur->entryIds.last() == entryId) continue; // 去重
            cur->entryIds.append(entryId);
        }
    }
}

void BoostSearchEngine::collectDescendantIds(TrieNode* node, QVector<int>& out) const
{
    if (!node) return;
    // 收集当前节点
    for (int id : node->entryIds) {
        if (out.isEmpty() || out.last() != id)
            out.append(id);
    }
    // 递归子节点
    for (auto it = node->children.cbegin(); it != node->children.cend(); ++it) {
        collectDescendantIds(it->second.get(), out);
    }
}
