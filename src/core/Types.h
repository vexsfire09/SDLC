#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>

// Сведения об одном найденном файле (представление 003-logical в SDD)
struct FileEntry {
    QString path;
    qint64 size = 0;
    QDateTime modified;
    QByteArray partialHash;
    QByteArray fullHash;
    bool checked = false;
    bool isProtected = false;
};

// Группа файлов с полностью совпадающим содержимым
struct DuplicateGroup {
    qint64 fileSize = 0;
    QByteArray fullHash;
    QVector<FileEntry> files;

    // Объём, который можно освободить при сохранении одной копии
    qint64 reclaimableBytes() const {
        if (files.size() <= 1) {
            return 0;
        }
        return fileSize * (files.size() - 1);
    }
};

// Параметры запуска сеанса поиска
struct ScanOptions {
    QStringList rootFolders;
    QStringList excludedFolders;
    bool includeSubfolders = true;
    bool includeHidden = false;
    qint64 minSizeBytes = 1;       // пустые файлы нулевого размера пропускаются
    qint64 maxSizeBytes = 0;       // 0 означает отсутствие верхней границы
    bool useMd5 = false;           // по умолчанию SHA-256
};

Q_DECLARE_METATYPE(FileEntry)
Q_DECLARE_METATYPE(DuplicateGroup)
Q_DECLARE_METATYPE(QVector<DuplicateGroup>)
Q_DECLARE_METATYPE(ScanOptions)
