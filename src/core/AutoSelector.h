#pragma once

#include "core/Types.h"

// Автоматическая отметка лишних копий по правилу с защитой BR-01 и BR-02
class AutoSelector {
public:
    static int applyRule(QVector<DuplicateGroup> &groups, AutoSelectRule rule);
    static void clearSelection(QVector<DuplicateGroup> &groups);
};
