#pragma once

#include <QAtomicInt>
#include <QObject>
#include "core/Types.h"

// Фоновый обработчик поиска дубликатов (ADR-0003, представление 009-concurrency)
class ScanWorker : public QObject {
    Q_OBJECT

public:
    explicit ScanWorker(QObject *parent = nullptr);

    void setPaused(bool paused);
    void cancel();
    bool isPaused() const;

public slots:
    void startScan(const ScanOptions &options);

signals:
    void progressUpdated(int stage, int percent, const QString &currentPath, int checkedCount);
    void scanFinished(const QVector<DuplicateGroup> &groups, const QStringList &skippedFiles);
    void scanCancelled();

private:
    bool waitIfPausedOrCancelled();

    QAtomicInt m_paused{0};
    QAtomicInt m_cancelled{0};
};
