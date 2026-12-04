#pragma once

#include "core/Types.h"

class ITrashBackend;

// Сервис безопасного выполнения действий над дубликатами (UC-03, UC-08, BR-01..BR-05)
class ActionService {
public:
    explicit ActionService(ITrashBackend *trashBackend);

    bool validateSelection(const QVector<DuplicateGroup> &groups, QString &reason) const;
    bool hasUnsupportedTrashVolumes(const QVector<DuplicateGroup> &groups) const;

    ActionSummary executeCleanup(QVector<DuplicateGroup> &groups,
                                 CleanupMode mode,
                                 const QString &targetFolder = QString());

private:
    ITrashBackend *m_trashBackend = nullptr;
};
