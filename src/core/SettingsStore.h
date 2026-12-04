#pragma once

#include "core/Types.h"

// Хранение пользовательских настроек в settings.ini через QSettings (ADR-0006)
class SettingsStore {
public:
    static ScanOptions loadOptions();
    static void saveOptions(const ScanOptions &options);
    static QString settingsFilePath();
};
