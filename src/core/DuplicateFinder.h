#pragma once

#include "core/Types.h"

// Трёхэтапная группировка кандидатов в дубликаты (ADR-0002, прецедент UC-07)
class DuplicateFinder {
public:
    static QVector<FileEntry> filterByExactSize(const QVector<FileEntry> &files);
    static QVector<FileEntry> filterByPartialHash(const QVector<FileEntry> &candidates);
    static QVector<DuplicateGroup> buildDuplicateGroups(const QVector<FileEntry> &candidates);
};
