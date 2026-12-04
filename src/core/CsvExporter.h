#pragma once

#include "core/Types.h"

// Экспорт найденных групп дубликатов в CSV с разделителем «;» и UTF-8 BOM (REQ-FUNC-021)
class CsvExporter {
public:
    static bool exportGroups(const QString &filePath,
                             const QVector<DuplicateGroup> &groups);
};
