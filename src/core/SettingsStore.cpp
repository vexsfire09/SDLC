#include "core/SettingsStore.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

QString SettingsStore::settingsFilePath() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(base);
    return base + "/settings.ini";
}

ScanOptions SettingsStore::loadOptions() {
    QSettings cfg(settingsFilePath(), QSettings::IniFormat);
    ScanOptions opts;
    opts.rootFolders = cfg.value("scan/rootFolders").toStringList();
    opts.excludedFolders = cfg.value("scan/excludedFolders").toStringList();
    opts.protectedFolders = cfg.value("scan/protectedFolders").toStringList();
    opts.extensions = cfg.value("scan/extensions").toStringList();
    opts.includeSubfolders = cfg.value("scan/includeSubfolders", true).toBool();
    opts.includeHidden = cfg.value("scan/includeHidden", false).toBool();
    opts.minSizeBytes = cfg.value("scan/minSizeBytes", 1).toLongLong();
    opts.maxSizeBytes = cfg.value("scan/maxSizeBytes", 0).toLongLong();
    opts.useMd5 = cfg.value("hash/useMd5", false).toBool();
    opts.useCache = cfg.value("hash/useCache", true).toBool();
    if (opts.minSizeBytes < 1) {
        opts.minSizeBytes = 1;
    }
    return opts;
}

void SettingsStore::saveOptions(const ScanOptions &options) {
    QSettings cfg(settingsFilePath(), QSettings::IniFormat);
    cfg.setValue("scan/rootFolders", options.rootFolders);
    cfg.setValue("scan/excludedFolders", options.excludedFolders);
    cfg.setValue("scan/protectedFolders", options.protectedFolders);
    cfg.setValue("scan/extensions", options.extensions);
    cfg.setValue("scan/includeSubfolders", options.includeSubfolders);
    cfg.setValue("scan/includeHidden", options.includeHidden);
    cfg.setValue("scan/minSizeBytes", options.minSizeBytes);
    cfg.setValue("scan/maxSizeBytes", options.maxSizeBytes);
    cfg.setValue("hash/useMd5", options.useMd5);
    cfg.setValue("hash/useCache", options.useCache);
    cfg.sync();
}
