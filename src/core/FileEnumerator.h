#pragma once

#include "core/Types.h"

// Обход выбранных папок и первичный отбор файлов по фильтрам
class FileEnumerator {
public:
    static QVector<FileEntry> enumerate(const ScanOptions &options,
                                        QStringList &skippedFiles);
};
