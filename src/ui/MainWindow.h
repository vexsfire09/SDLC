#pragma once

#include <QMainWindow>
#include "core/Types.h"

class QCheckBox;
class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QStackedWidget;
class QThread;
class QTreeWidget;
class ScanWorker;

// Главное окно приложения «Двойник» (представление 002-composition)
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

signals:
    void requestStartScan(const ScanOptions &options);

private slots:
    void onNavigationChanged(int row);
    void onAddFolder();
    void onRemoveFolder();
    void onStartScan();
    void onTogglePause();
    void onCancelScan();
    void onProgressUpdated(int stage, int percent, const QString &currentPath, int checkedCount);
    void onScanFinished(const QVector<DuplicateGroup> &groups, const QStringList &skippedFiles);
    void onScanCancelled();
    void onNewSearch();

private:
    QWidget *createSearchPage();
    QWidget *createScanPage();
    QWidget *createResultsPage();
    QWidget *createComparePlaceholderPage();
    QWidget *createSettingsPlaceholderPage();
    static QString formatSize(qint64 bytes);

    QListWidget *m_navList = nullptr;
    QStackedWidget *m_mainStack = nullptr;
    QStackedWidget *m_searchFlowStack = nullptr;

    // Элементы экрана выбора папок (SearchPage)
    QListWidget *m_foldersList = nullptr;
    QCheckBox *m_subfoldersCheck = nullptr;
    QCheckBox *m_hiddenCheck = nullptr;
    QPushButton *m_startBtn = nullptr;

    // Элементы экрана сканирования (ScanPage)
    QLabel *m_stageLabel = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QLabel *m_currentFileLabel = nullptr;
    QLabel *m_checkedCountLabel = nullptr;
    QPushButton *m_pauseBtn = nullptr;
    QPushButton *m_cancelBtn = nullptr;

    // Элементы экрана результатов (ResultsPage)
    QLabel *m_summaryLabel = nullptr;
    QTreeWidget *m_resultsTree = nullptr;

    // Фоновый рабочий поток (QThread + ScanWorker)
    QThread *m_workerThread = nullptr;
    ScanWorker *m_worker = nullptr;
    bool m_isScanning = false;
};
