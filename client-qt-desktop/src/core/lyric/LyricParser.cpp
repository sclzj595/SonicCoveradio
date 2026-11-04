#include "LyricParser.h"

#include <QRegularExpression>
#include <QStringList>
#include "utils/Logger.hpp"

QList<LyricLine> LyricParser::parseLrc(const QString& lrcText)
{
    QList<LyricLine> lines;
    if (lrcText.isEmpty()) {
        LOG_DEBUG("[LyricParser::parseLrc] empty input");
        return lines;
    }

    LOG_DEBUG("[LyricParser::parseLrc] input size=" << lrcText.size()
              << " first100=" << lrcText.left(100));

    QRegularExpression re(R"(\[(\d{2}):(\d{2})\.(\d{2,3})\])");
    const QStringList rawLines = lrcText.split('\n');

    for (const QString& line : rawLines) {
        auto m = re.match(line);
        if (!m.hasMatch()) continue;

        double t = m.captured(1).toInt() * 60
                 + m.captured(2).toInt()
                 + m.captured(3).toInt() / (m.captured(3).size() == 2 ? 100.0 : 1000.0);
        QString txt = line.mid(m.capturedLength()).trimmed();
        if (!txt.isEmpty())
            lines.append({t, txt, {}});
    }

    std::sort(lines.begin(), lines.end(),
              [](const LyricLine& a, const LyricLine& b) { return a.time < b.time; });

    LOG_INFO("[LyricParser::parseLrc] parsed lines=" << lines.size()
             << (lines.isEmpty() ? "" : QString(" firstLine='%1' @%2s").arg(lines[0].text).arg(lines[0].time, 0, 'f', 2)));
    return lines;
}

QList<LyricLine> LyricParser::parseLrcWithTranslation(const QString& lrcText, const QString& transText)
{
    QList<LyricLine> lines = parseLrc(lrcText);

    if (transText.isEmpty()) {
        LOG_INFO("[LyricParser::parseLrcWithTranslation] no translation text");
        return lines;
    }

    QRegularExpression re(R"(\[(\d{2}):(\d{2})\.(\d{2,3})\])");
    const QStringList rawLines = transText.split('\n');

    QHash<double, QString> transMap;
    for (const QString& line : rawLines) {
        auto m = re.match(line);
        if (!m.hasMatch()) continue;

        double t = m.captured(1).toInt() * 60
                 + m.captured(2).toInt()
                 + m.captured(3).toInt() / (m.captured(3).size() == 2 ? 100.0 : 1000.0);
        QString txt = line.mid(m.capturedLength()).trimmed();
        if (!txt.isEmpty())
            transMap[t] = txt;
    }

    double epsilon = 0.1;
    for (int i = 0; i < lines.size(); ++i) {
        if (transMap.contains(lines[i].time)) {
            lines[i].translation = transMap[lines[i].time];
        } else {
            auto it = transMap.begin();
            while (it != transMap.end()) {
                if (qAbs(it.key() - lines[i].time) < epsilon) {
                    lines[i].translation = it.value();
                    break;
                }
                ++it;
            }
        }
    }

    int translatedCount = 0;
    for (const auto& line : lines) {
        if (!line.translation.isEmpty()) ++translatedCount;
    }

    LOG_INFO("[LyricParser::parseLrcWithTranslation] total=" << lines.size()
             << " translated=" << translatedCount);
    return lines;
}

int LyricParser::findCurrentIndex(const QList<LyricLine>& lines, double seconds)
{
    if (lines.isEmpty()) return -1;
    int lo = 0, hi = lines.size() - 1;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        if (lines[mid].time <= seconds) lo = mid + 1;
        else hi = mid - 1;
    }
    return hi;
}
