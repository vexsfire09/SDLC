#include "core/Logger.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextStream>

QString Logger::logDirectoryPath() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QString logDir = base + "/log";
    QDir().mkpath(logDir);
    return logDir;
}

void Logger::logAction(const QString &action,
                       const QString &sourcePath,
                       const QString &targetPath,
                       const QString &status) {
    const QString fileName = logDirectoryPath() + "/"
        + QDate::currentDate().toString("yyyy-MM-dd") + ".log";

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        return;
    }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") << " | "
        << action << " | " << sourcePath << " | "
        << (targetPath.isEmpty() ? "-" : targetPath) << " | " << status << "\n";
}

void Logger::purgeOldLogs(int keepDays) {
    QDir dir(logDirectoryPath());
    const QDate border = QDate::currentDate().addDays(-keepDays);
    const QFileInfoList files = dir.entryInfoList({"*.log"}, QDir::Files);

    for (const QFileInfo &info : files) {
        const QDate logDate = QDate::fromString(info.completeBaseName(), "yyyy-MM-dd");
        if (logDate.isValid() && logDate < border) {
            QFile::remove(info.absoluteFilePath());
        }
    }
}
