#pragma once

#include <QString>

// Абстрактный интерфейс работы с системной корзиной ОС (для изоляции платформенного слоя)
class ITrashBackend {
public:
    virtual ~ITrashBackend() = default;

    virtual bool isTrashSupportedOnVolume(const QString &filePath) const = 0;
    virtual bool moveToTrash(const QString &filePath, QString &pathInTrash) = 0;
};
