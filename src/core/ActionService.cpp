#include "core/ActionService.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include "core/Logger.h"
#include "platform/ITrashBackend.h"

ActionService::ActionService(ITrashBackend *trashBackend)
    : m_trashBackend(trashBackend) {
}

bool ActionService::validateSelection(const QVector<DuplicateGroup> &groups,
                                      QString &reason) const {
    int totalChecked = 0;

    for (int g = 0; g < groups.size(); ++g) {
        const DuplicateGroup &group = groups[g];
        int checkedInGroup = 0;
        for (const FileEntry &entry : group.files) {
            if (entry.checked) {
                if (entry.isProtected) {
                    reason = QString("Файл находится в защищённой папке (BR-02):\n%1").arg(entry.path);
                    return false;
                }
                ++checkedInGroup;
                ++totalChecked;
            }
        }
        if (!group.files.isEmpty() && checkedInGroup >= group.files.size()) {
            reason = QString("В группе %1 отмечены все копии. Минимум один экземпляр "
                             "должен остаться на диске (правило BR-01).")
                         .arg(g + 1);
            return false;
        }
    }

    if (totalChecked == 0) {
        reason = "Не отмечено ни одной лишней копии для выполнения действия.";
        return false;
    }
    return true;
}

bool ActionService::hasUnsupportedTrashVolumes(const QVector<DuplicateGroup> &groups) const {
    if (!m_trashBackend) {
        return true;
    }
    for (const DuplicateGroup &group : groups) {
        for (const FileEntry &entry : group.files) {
            if (entry.checked && !m_trashBackend->isTrashSupportedOnVolume(entry.path)) {
                return true;
            }
        }
    }
    return false;
}

static QString uniqueDestinationPath(const QString &targetFolder, const QString &fileName) {
    QDir dir(targetFolder);
    QString candidate = dir.filePath(fileName);
    if (!QFileInfo::exists(candidate)) {
        return QDir::toNativeSeparators(candidate);
    }
    QFileInfo fi(fileName);
    const QString base = fi.completeBaseName();
    const QString ext = fi.suffix().isEmpty() ? QString() : ("." + fi.suffix());
    int idx = 1;
    while (QFileInfo::exists(candidate)) {
        candidate = dir.filePath(QString("%1_%2%3").arg(base).arg(idx++).arg(ext));
    }
    return QDir::toNativeSeparators(candidate);
}

ActionSummary ActionService::executeCleanup(QVector<DuplicateGroup> &groups,
                                            CleanupMode mode,
                                            const QString &targetFolder) {
    ActionSummary summary;

    if (mode == CleanupMode::MoveToFolder && !targetFolder.isEmpty()) {
        QDir().mkpath(targetFolder);
    }

    QVector<DuplicateGroup> remainingGroups;

    for (DuplicateGroup &group : groups) {
        QVector<FileEntry> keptFiles;
        for (FileEntry &entry : group.files) {
            if (!entry.checked) {
                keptFiles.append(entry);
                continue;
            }

            // Повторная проверка размера и времени изменения перед действием (BR-05, REQ-REL-001)
            QFileInfo currentInfo(entry.path);
            if (!currentInfo.exists()) {
                ++summary.skippedCount;
                summary.errors.append(entry.path + " (файл уже отсутствует)");
                Logger::logAction("SKIP", entry.path, "", "Файл отсутствует");
                continue;
            }
            if (currentInfo.size() != entry.size
                || currentInfo.lastModified().toSecsSinceEpoch() != entry.modified.toSecsSinceEpoch()) {
                ++summary.skippedCount;
                entry.checked = false;
                keptFiles.append(entry);
                summary.errors.append(entry.path + " (файл был изменён после поиска)");
                Logger::logAction("SKIP", entry.path, "", "Изменён после сканирования");
                continue;
            }

            bool ok = false;
            QString actionTag;
            QString destInfo;

            if (mode == CleanupMode::MoveToTrash) {
                actionTag = "TRASH";
                ok = m_trashBackend && m_trashBackend->moveToTrash(entry.path, destInfo);
            } else if (mode == CleanupMode::MoveToFolder) {
                actionTag = "MOVE";
                destInfo = uniqueDestinationPath(targetFolder, currentInfo.fileName());
                ok = QFile::rename(entry.path, destInfo);
            } else {
                actionTag = "DELETE";
                ok = QFile::remove(entry.path);
            }

            if (ok) {
                ++summary.processedCount;
                summary.freedBytes += entry.size;
                Logger::logAction(actionTag, entry.path, destInfo, "OK");
            } else {
                ++summary.skippedCount;
                keptFiles.append(entry);
                summary.errors.append(entry.path + " (не удалось выполнить операцию)");
                Logger::logAction(actionTag, entry.path, destInfo, "ERROR");
            }
        }

        if (keptFiles.size() >= 2) {
            group.files = keptFiles;
            remainingGroups.append(group);
        }
    }

    groups = remainingGroups;
    return summary;
}
