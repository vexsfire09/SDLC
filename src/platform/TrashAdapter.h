#pragma once

#include "platform/ITrashBackend.h"

// Платформенный адаптер Корзины Windows (ADR-0005, REQ-FUNC-016, REQ-FUNC-017)
class TrashAdapter : public ITrashBackend {
public:
    TrashAdapter() = default;

    bool isTrashSupportedOnVolume(const QString &filePath) const override;
    bool moveToTrash(const QString &filePath, QString &pathInTrash) override;
};
