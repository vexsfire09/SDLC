#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>

// Правило автоматического выбора лишних копий (REQ-FUNC-014)
enum class AutoSelectRule {
    KeepNewest = 0,
    KeepOldest = 1,
    KeepShortestPath = 2
};

// Вид операции очистки отмеченных файлов (REQ-FUNC-016, REQ-FUNC-018, REQ-FUNC-019)
enum class CleanupMode {
    MoveToTrash = 0,
    MoveToFolder = 1,
    DeletePermanently = 2
};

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

    // Вычисляемый объём, который можно освободить при сохранении одной копии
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
    QStringList protectedFolders;
    QStringList extensions;        // пустой список — все типы файлов
    bool includeSubfolders = true;
    bool includeHidden = false;
    qint64 minSizeBytes = 1;       // пустые файлы нулевого размера пропускаются
    qint64 maxSizeBytes = 0;       // 0 означает отсутствие верхней границы
    bool useMd5 = false;           // по умолчанию SHA-256
    bool useCache = true;          // использование бинарного кэша cache.bin
};

// Итоговая сводка выполнения операции очистки
struct ActionSummary {
    int processedCount = 0;
    int skippedCount = 0;
    qint64 freedBytes = 0;
    QStringList errors;
};

Q_DECLARE_METATYPE(FileEntry)
Q_DECLARE_METATYPE(DuplicateGroup)
Q_DECLARE_METATYPE(QVector<DuplicateGroup>)
Q_DECLARE_METATYPE(ScanOptions)
