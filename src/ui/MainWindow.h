#pragma once

#include <QMainWindow>
#include "core/Types.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QThread;
class QTreeWidget;
class QTreeWidgetItem;
class ActionService;
class ScanWorker;
class TrashAdapter;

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

    void onResultItemChanged(QTreeWidgetItem *item, int column);
    void onApplyAutoSelect();
    void onClearSelection();
    void onOpenSelectedFile();
    void onRevealSelectedFile();
    void onExportCsv();
    void onMoveToTrash();
    void onMoveToFolder();
    void onDeletePermanently();

    void onAddProtectedFolder();
    void onRemoveProtectedFolder();
    void onAddExcludedFolder();
    void onRemoveExcludedFolder();
    void onClearHashCache();
    void onSaveSettings();

private:
    QWidget *createSearchPage();
    QWidget *createScanPage();
    QWidget *createResultsPage();
    QWidget *createComparePlaceholderPage();
    QWidget *createSettingsPage();

    ScanOptions collectScanOptions() const;
    void applyLoadedOptions(const ScanOptions &opts);
    void rebuildResultsTree();
    void updateSelectionSummary();
    QString selectedResultFilePath() const;
    void runCleanupAction(CleanupMode mode);
    static QString formatSize(qint64 bytes);

    QListWidget *m_navList = nullptr;
    QStackedWidget *m_mainStack = nullptr;
    QStackedWidget *m_searchFlowStack = nullptr;

    // Элементы экрана выбора папок и фильтров (SearchPage)
    QListWidget *m_foldersList = nullptr;
    QCheckBox *m_subfoldersCheck = nullptr;
    QCheckBox *m_hiddenCheck = nullptr;
    QLineEdit *m_extensionsEdit = nullptr;
    QSpinBox *m_minSizeKbSpin = nullptr;
    QSpinBox *m_maxSizeMbSpin = nullptr;
    QPushButton *m_startBtn = nullptr;

    // Элементы экрана сканирования (ScanPage)
    QLabel *m_stageLabel = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QLabel *m_currentFileLabel = nullptr;
    QLabel *m_checkedCountLabel = nullptr;
    QPushButton *m_pauseBtn = nullptr;
    QPushButton *m_cancelBtn = nullptr;

    // Элементы экрана результатов и очистки (ResultsPage)
    QLabel *m_summaryLabel = nullptr;
    QComboBox *m_autoRuleCombo = nullptr;
    QTreeWidget *m_resultsTree = nullptr;

    // Элементы экрана настроек (SettingsPage)
    QComboBox *m_hashAlgCombo = nullptr;
    QCheckBox *m_useCacheCheck = nullptr;
    QListWidget *m_protectedList = nullptr;
    QListWidget *m_excludedList = nullptr;

    // Связанные сервисы и фоновый рабочий поток
    QThread *m_workerThread = nullptr;
    ScanWorker *m_worker = nullptr;
    TrashAdapter *m_trashAdapter = nullptr;
    ActionService *m_actionService = nullptr;

    QVector<DuplicateGroup> m_groups;
    QStringList m_lastSkippedFiles;
    bool m_isScanning = false;
    bool m_updatingTreeChecks = false;
};
