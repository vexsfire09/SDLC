#include "core/DuplicateFinder.h"

#include <QHash>
#include <algorithm>

QVector<FileEntry> DuplicateFinder::filterByExactSize(const QVector<FileEntry> &files) {
    QHash<qint64, QVector<FileEntry>> buckets;
    for (const FileEntry &entry : files) {
        if (entry.size > 0) {
            buckets[entry.size].append(entry);
        }
    }

    QVector<FileEntry> candidates;
    for (auto it = buckets.constBegin(); it != buckets.constEnd(); ++it) {
        if (it.value().size() >= 2) {
            candidates.append(it.value());
        }
    }
    return candidates;
}

QVector<FileEntry> DuplicateFinder::filterByPartialHash(const QVector<FileEntry> &candidates) {
    QHash<QString, QVector<FileEntry>> buckets;
    for (const FileEntry &entry : candidates) {
        if (entry.partialHash.isEmpty()) {
            continue;
        }
        const QString key = QString::number(entry.size) + ":" + QString::fromLatin1(entry.partialHash);
        buckets[key].append(entry);
    }

    QVector<FileEntry> result;
    for (auto it = buckets.constBegin(); it != buckets.constEnd(); ++it) {
        if (it.value().size() >= 2) {
            result.append(it.value());
        }
    }
    return result;
}

QVector<DuplicateGroup> DuplicateFinder::buildDuplicateGroups(const QVector<FileEntry> &candidates) {
    QHash<QString, QVector<FileEntry>> buckets;
    for (const FileEntry &entry : candidates) {
        if (entry.fullHash.isEmpty()) {
            continue;
        }
        const QString key = QString::number(entry.size) + ":" + QString::fromLatin1(entry.fullHash);
        buckets[key].append(entry);
    }

    QVector<DuplicateGroup> groups;
    for (auto it = buckets.constBegin(); it != buckets.constEnd(); ++it) {
        if (it.value().size() >= 2) {
            DuplicateGroup group;
            group.fileSize = it.value().first().size;
            group.fullHash = it.value().first().fullHash;
            group.files = it.value();
            groups.append(group);
        }
    }

    // Сортировка групп по убыванию освобождаемого места
    std::sort(groups.begin(), groups.end(),
              [](const DuplicateGroup &a, const DuplicateGroup &b) {
                  return a.reclaimableBytes() > b.reclaimableBytes();
              });

    return groups;
}
