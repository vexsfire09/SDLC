#include "core/ScanWorker.h"

#include <QElapsedTimer>
#include <QThread>
#include "core/DuplicateFinder.h"
#include "core/FileEnumerator.h"
#include "core/HashCache.h"
#include "core/HashService.h"

ScanWorker::ScanWorker(QObject *parent)
    : QObject(parent) {
}

void ScanWorker::setPaused(bool paused) {
    m_paused.storeRelease(paused ? 1 : 0);
}

void ScanWorker::cancel() {
    m_cancelled.storeRelease(1);
    m_paused.storeRelease(0);
}

bool ScanWorker::isPaused() const {
    return m_paused.loadAcquire() != 0;
}

bool ScanWorker::waitIfPausedOrCancelled() {
    if (m_cancelled.loadAcquire() != 0) {
        return false;
    }
    while (m_paused.loadAcquire() != 0) {
        if (m_cancelled.loadAcquire() != 0) {
            return false;
        }
        QThread::msleep(100);
    }
    return true;
}

void ScanWorker::startScan(const ScanOptions &options) {
    m_paused.storeRelease(0);
    m_cancelled.storeRelease(0);

    QElapsedTimer uiTimer;
    uiTimer.start();

    QStringList skipped;
    emit progressUpdated(1, 5, "Обход выбранных каталогов...", 0);

    QVector<FileEntry> allFiles = FileEnumerator::enumerate(options, skipped);
    if (!waitIfPausedOrCancelled()) {
        emit scanCancelled();
        return;
    }

    // Этап 1: группировка по точному размеру
    QVector<FileEntry> stage1 = DuplicateFinder::filterByExactSize(allFiles);
    emit progressUpdated(1, 20, "Группировка по размеру завершена", allFiles.size());

    if (stage1.isEmpty()) {
        emit scanFinished(QVector<DuplicateGroup>(), skipped);
        return;
    }

    // Этап 2: расчёт частичного хэша первых 64 КБ
    for (int i = 0; i < stage1.size(); ++i) {
        if (!waitIfPausedOrCancelled()) {
            emit scanCancelled();
            return;
        }
        bool ok = false;
        stage1[i].partialHash = HashService::computePartialHash(stage1[i].path, options.useMd5, ok);
        if (!ok) {
            skipped.append(stage1[i].path + " (ошибка чтения начала файла)");
        }
        if (uiTimer.elapsed() >= 100) {
            int pct = 20 + (i + 1) * 30 / stage1.size();
            emit progressUpdated(2, pct, stage1[i].path, i + 1);
            uiTimer.restart();
        }
    }

    QVector<FileEntry> stage2 = DuplicateFinder::filterByPartialHash(stage1);
    if (stage2.isEmpty()) {
        emit scanFinished(QVector<DuplicateGroup>(), skipped);
        return;
    }

    HashCache cache;
    const QString cachePath = HashCache::defaultCachePath();
    if (options.useCache) {
        cache.load(cachePath);
    }

    // Этап 3: расчёт полного криптографического хэша (с проверкой cache.bin)
    for (int i = 0; i < stage2.size(); ++i) {
        if (!waitIfPausedOrCancelled()) {
            emit scanCancelled();
            return;
        }

        QByteArray cachedHash;
        if (options.useCache) {
            cachedHash = cache.lookup(stage2[i].path, stage2[i].size,
                                      stage2[i].modified, options.useMd5);
        }

        if (!cachedHash.isEmpty()) {
            stage2[i].fullHash = cachedHash;
        } else {
            bool ok = false;
            stage2[i].fullHash = HashService::computeFullHash(
                stage2[i].path, options.useMd5, &m_paused, &m_cancelled, ok);

            if (m_cancelled.loadAcquire() != 0) {
                emit scanCancelled();
                return;
            }
            if (!ok) {
                skipped.append(stage2[i].path + " (ошибка чтения при полном хэшировании)");
            } else if (options.useCache) {
                cache.store(stage2[i].path, stage2[i].size,
                            stage2[i].modified, options.useMd5, stage2[i].fullHash);
            }
        }

        if (uiTimer.elapsed() >= 100) {
            int pct = 50 + (i + 1) * 50 / stage2.size();
            emit progressUpdated(3, pct, stage2[i].path, i + 1);
            uiTimer.restart();
        }
    }

    if (options.useCache) {
        cache.save(cachePath);
    }

    QVector<DuplicateGroup> groups = DuplicateFinder::buildDuplicateGroups(stage2);
    emit progressUpdated(3, 100, "Поиск завершён", allFiles.size());
    emit scanFinished(groups, skipped);
}
