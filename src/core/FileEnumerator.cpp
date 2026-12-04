#include "core/FileEnumerator.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QSet>

static bool isInsideFolderList(const QString &filePath, const QStringList &folders) {
    const QString cleanFile = QDir::fromNativeSeparators(filePath).toLower();
    for (const QString &folder : folders) {
        if (folder.trimmed().isEmpty()) {
            continue;
        }
        QString cleanFolder = QDir::fromNativeSeparators(folder.trimmed()).toLower();
        if (!cleanFolder.endsWith('/')) {
            cleanFolder += '/';
        }
        if (cleanFile.startsWith(cleanFolder)) {
            return true;
        }
    }
    return false;
}

static bool matchesExtensionFilter(const QFileInfo &info, const QStringList &extensions) {
    if (extensions.isEmpty()) {
        return true;
    }
    const QString ext = info.suffix().toLower();
    for (QString item : extensions) {
        item = item.trimmed().toLower();
        if (item.startsWith("*.")) {
            item = item.mid(2);
        } else if (item.startsWith('.')) {
            item = item.mid(1);
        }
        if (!item.isEmpty() && ext == item) {
            return true;
        }
    }
    return false;
}

QVector<FileEntry> FileEnumerator::enumerate(const ScanOptions &options,
                                             QStringList &skippedFiles) {
    QVector<FileEntry> result;
    QSet<QString> visitedPaths;

    QDir::Filters filters = QDir::Files | QDir::NoSymLinks | QDir::Readable;
    if (options.includeHidden) {
        filters |= QDir::Hidden;
    }

    QDirIterator::IteratorFlags flags = options.includeSubfolders
        ? QDirIterator::Subdirectories
        : QDirIterator::NoIteratorFlags;

    for (const QString &root : options.rootFolders) {
        QFileInfo rootInfo(root);
        if (!rootInfo.exists() || !rootInfo.isDir()) {
            skippedFiles.append(root + " (папка недоступна)");
            continue;
        }

        QDirIterator it(root, filters, flags);
        while (it.hasNext()) {
            const QString path = it.next();
            const QString canonical = QFileInfo(path).absoluteFilePath();

            if (visitedPaths.contains(canonical)) {
                continue;
            }
            if (isInsideFolderList(canonical, options.excludedFolders)) {
                continue;
            }

            QFileInfo info = it.fileInfo();
            if (!info.isReadable()) {
                skippedFiles.append(canonical + " (отказ в доступе)");
                continue;
            }
            if (!matchesExtensionFilter(info, options.extensions)) {
                continue;
            }

            const qint64 sz = info.size();
            if (sz < options.minSizeBytes) {
                continue;
            }
            if (options.maxSizeBytes > 0 && sz > options.maxSizeBytes) {
                continue;
            }

            visitedPaths.insert(canonical);

            FileEntry entry;
            entry.path = QDir::toNativeSeparators(canonical);
            entry.size = sz;
            entry.modified = info.lastModified();
            entry.isProtected = isInsideFolderList(canonical, options.protectedFolders);
            result.append(entry);
        }
    }

    return result;
}
