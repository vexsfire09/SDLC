#pragma once

#include <QString>

// Журналирование действий над файлами с хранением за 30 суток (REQ-OBS-001)
class Logger {
public:
    static void logAction(const QString &action,
                          const QString &sourcePath,
                          const QString &targetPath,
                          const QString &status);
    static void purgeOldLogs(int keepDays = 30);
    static QString logDirectoryPath();
};
