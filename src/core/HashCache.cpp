#include "core/HashCache.h"

#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

QString HashCache::defaultCachePath() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(base);
    return base + "/cache.bin";
}

bool HashCache::load(const QString &filePath) {
    m_entries.clear();
    QFile file(filePath);
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_5);

    quint32 magic = 0;
    quint32 version = 0;
    qint32 count = 0;
    in >> magic >> version >> count;

    // При повреждении файла кэш очищается без сбоя (REQ-REL-003)
    if (in.status() != QDataStream::Ok || magic != MagicHeader
        || version != FormatVersion || count < 0 || count > 500000) {
        file.close();
        QFile::remove(filePath);
        return false;
    }

    for (qint32 i = 0; i < count; ++i) {
        QString key;
        Record rec;
        in >> key >> rec.size >> rec.modifiedSecs >> rec.alg >> rec.fullHash;
        if (in.status() != QDataStream::Ok) {
            m_entries.clear();
            file.close();
            QFile::remove(filePath);
            return false;
        }
        m_entries.insert(key, rec);
    }
    return true;
}

bool HashCache::save(const QString &filePath) const {
    QFileInfo info(filePath);
    QDir().mkpath(info.absolutePath());

    const QString tmpPath = filePath + ".tmp";
    QFile tmp(tmpPath);
    if (!tmp.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }

    QDataStream out(&tmp);
    out.setVersion(QDataStream::Qt_6_5);
    out << MagicHeader << FormatVersion << static_cast<qint32>(m_entries.size());

    for (auto it = m_entries.constBegin(); it != m_entries.constEnd(); ++it) {
        const Record &rec = it.value();
        out << it.key() << rec.size << rec.modifiedSecs << rec.alg << rec.fullHash;
    }
    tmp.close();

    if (out.status() != QDataStream::Ok) {
        QFile::remove(tmpPath);
        return false;
    }

    QFile::remove(filePath);
    return QFile::rename(tmpPath, filePath);
}

void HashCache::clear() {
    m_entries.clear();
}

QByteArray HashCache::lookup(const QString &path, qint64 size,
                             const QDateTime &modified, bool useMd5) const {
    const QString key = QDir::fromNativeSeparators(path).toLower();
    auto it = m_entries.constFind(key);
    if (it == m_entries.constEnd()) {
        return QByteArray();
    }
    const quint8 alg = useMd5 ? 1 : 0;
    const Record &rec = it.value();
    if (rec.size == size && rec.modifiedSecs == modified.toSecsSinceEpoch() && rec.alg == alg) {
        return rec.fullHash;
    }
    return QByteArray();
}

void HashCache::store(const QString &path, qint64 size,
                      const QDateTime &modified, bool useMd5, const QByteArray &fullHash) {
    if (fullHash.isEmpty()) {
        return;
    }
    Record rec;
    rec.size = size;
    rec.modifiedSecs = modified.toSecsSinceEpoch();
    rec.alg = useMd5 ? 1 : 0;
    rec.fullHash = fullHash;
    m_entries.insert(QDir::fromNativeSeparators(path).toLower(), rec);
}
