#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QString>

// Бинарный кэш вычисленных полных хэшей cache.bin (ADR-0007, REQ-FUNC-022)
class HashCache {
public:
    HashCache() = default;

    bool load(const QString &filePath);
    bool save(const QString &filePath) const;
    void clear();

    QByteArray lookup(const QString &path, qint64 size,
                      const QDateTime &modified, bool useMd5) const;
    void store(const QString &path, qint64 size,
               const QDateTime &modified, bool useMd5, const QByteArray &fullHash);

    int size() const { return m_entries.size(); }
    static QString defaultCachePath();

private:
    struct Record {
        qint64 size = 0;
        qint64 modifiedSecs = 0;
        quint8 alg = 0;
        QByteArray fullHash;
    };

    static constexpr quint32 MagicHeader = 0x44564843; // "DVHC"
    static constexpr quint32 FormatVersion = 1;

    QHash<QString, Record> m_entries;
};
