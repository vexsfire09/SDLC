#include "ui/MainWindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QThread>
#include <QTreeWidget>
#include <QVBoxLayout>
#include "core/ActionService.h"
#include "core/AutoSelector.h"
#include "core/CsvExporter.h"
#include "core/HashCache.h"
#include "core/Logger.h"
#include "core/ScanWorker.h"
#include "core/SettingsStore.h"
#include "platform/ShellAdapter.h"
#include "platform/TrashAdapter.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent) {
    setWindowTitle("Двойник — поиск и безопасная очистка дубликатов файлов");
    setMinimumSize(1020, 650);
    resize(1100, 700);

    qRegisterMetaType<FileEntry>();
    qRegisterMetaType<DuplicateGroup>();
    qRegisterMetaType<QVector<DuplicateGroup>>();
    qRegisterMetaType<ScanOptions>();

    Logger::purgeOldLogs(30);

    m_trashAdapter = new TrashAdapter();
    m_actionService = new ActionService(m_trashAdapter);

    // Инициализация единственного фонового потока (ADR-0003)
    m_workerThread = new QThread(this);
    m_worker = new ScanWorker();
    m_worker->moveToThread(m_workerThread);

    connect(this, &MainWindow::requestStartScan,
            m_worker, &ScanWorker::startScan, Qt::QueuedConnection);
    connect(m_worker, &ScanWorker::progressUpdated,
            this, &MainWindow::onProgressUpdated, Qt::QueuedConnection);
    connect(m_worker, &ScanWorker::scanFinished,
            this, &MainWindow::onScanFinished, Qt::QueuedConnection);
    connect(m_worker, &ScanWorker::scanCancelled,
            this, &MainWindow::onScanCancelled, Qt::QueuedConnection);
    connect(m_workerThread, &QThread::finished,
            m_worker, &QObject::deleteLater);

    m_workerThread->start();

    QWidget *central = new QWidget(this);
    QHBoxLayout *rootLayout = new QHBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    QFrame *sidebar = new QFrame(central);
    sidebar->setFixedWidth(220);
    sidebar->setStyleSheet(
        "QFrame { background-color: #f3f4f6; border-right: 1px solid #d1d5db; }"
        "QListWidget { background: transparent; border: none; font-size: 14px; }"
        "QListWidget::item { padding: 10px 14px; border-radius: 6px; margin: 2px 8px; }"
        "QListWidget::item:selected { background-color: #2563eb; color: white; font-weight: bold; }");

    QVBoxLayout *sideLayout = new QVBoxLayout(sidebar);
    QLabel *appTitle = new QLabel("Двойник", sidebar);
    appTitle->setStyleSheet("font-size: 18px; font-weight: bold; padding: 12px 10px 6px 10px; border: none;");
    sideLayout->addWidget(appTitle);

    m_navList = new QListWidget(sidebar);
    m_navList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_navList->addItem("Поиск дублей");
    m_navList->addItem("Сравнение папок");
    m_navList->addItem("Настройки");
    m_navList->setCurrentRow(0);
    sideLayout->addWidget(m_navList, 1);

    QLabel *versionLabel = new QLabel("Версия 0.2 (Итерации 2–3)", sidebar);
    versionLabel->setStyleSheet("color: #6b7280; font-size: 12px; padding: 8px 10px; border: none;");
    sideLayout->addWidget(versionLabel);

    m_searchFlowStack = new QStackedWidget(central);
    m_searchFlowStack->addWidget(createSearchPage());
    m_searchFlowStack->addWidget(createScanPage());
    m_searchFlowStack->addWidget(createResultsPage());

    m_mainStack = new QStackedWidget(central);
    m_mainStack->addWidget(m_searchFlowStack);
    m_mainStack->addWidget(createComparePlaceholderPage());
    m_mainStack->addWidget(createSettingsPage());

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(m_mainStack, 1);
    setCentralWidget(central);

    connect(m_navList, &QListWidget::currentRowChanged,
            this, &MainWindow::onNavigationChanged);

    applyLoadedOptions(SettingsStore::loadOptions());
}

MainWindow::~MainWindow() {
    SettingsStore::saveOptions(collectScanOptions());
    if (m_worker) {
        m_worker->cancel();
    }
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait(3000);
    }
    delete m_actionService;
    delete m_trashAdapter;
}

QWidget *MainWindow::createSearchPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);

    QLabel *title = new QLabel("Поиск дубликатов файлов", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    layout->addWidget(title);

    QGroupBox *foldersBox = new QGroupBox("Папки для поиска (REQ-FUNC-001)", page);
    QVBoxLayout *foldersLayout = new QVBoxLayout(foldersBox);

    m_foldersList = new QListWidget(foldersBox);
    foldersLayout->addWidget(m_foldersList);

    QHBoxLayout *folderBtns = new QHBoxLayout();
    QPushButton *addBtn = new QPushButton("Добавить папку...", foldersBox);
    QPushButton *removeBtn = new QPushButton("Убрать выбранную", foldersBox);
    folderBtns->addWidget(addBtn);
    folderBtns->addWidget(removeBtn);
    folderBtns->addStretch();
    foldersLayout->addLayout(folderBtns);
    layout->addWidget(foldersBox, 1);

    QGroupBox *filtersBox = new QGroupBox("Параметры обхода и фильтры (REQ-FUNC-002..004)", page);
    QVBoxLayout *filtersLayout = new QVBoxLayout(filtersBox);

    QHBoxLayout *row1 = new QHBoxLayout();
    m_subfoldersCheck = new QCheckBox("Включая вложенные подпапки", filtersBox);
    m_subfoldersCheck->setChecked(true);
    m_hiddenCheck = new QCheckBox("Учитывать скрытые файлы", filtersBox);
    row1->addWidget(m_subfoldersCheck);
    row1->addWidget(m_hiddenCheck);
    row1->addStretch();
    filtersLayout->addLayout(row1);

    QHBoxLayout *row2 = new QHBoxLayout();
    row2->addWidget(new QLabel("Расширения (через запятую):", filtersBox));
    m_extensionsEdit = new QLineEdit(filtersBox);
    m_extensionsEdit->setPlaceholderText("Все типы (например: jpg, png, pdf, docx)");
    row2->addWidget(m_extensionsEdit, 1);

    row2->addWidget(new QLabel("Мин. размер (КБ):", filtersBox));
    m_minSizeKbSpin = new QSpinBox(filtersBox);
    m_minSizeKbSpin->setRange(0, 1024 * 1024);
    m_minSizeKbSpin->setValue(0);
    row2->addWidget(m_minSizeKbSpin);

    row2->addWidget(new QLabel("Макс. размер (МБ, 0 — без огр.):", filtersBox));
    m_maxSizeMbSpin = new QSpinBox(filtersBox);
    m_maxSizeMbSpin->setRange(0, 102400);
    m_maxSizeMbSpin->setValue(0);
    row2->addWidget(m_maxSizeMbSpin);
    filtersLayout->addLayout(row2);

    layout->addWidget(filtersBox);

    QHBoxLayout *bottomBar = new QHBoxLayout();
    bottomBar->addStretch();
    m_startBtn = new QPushButton("Найти дубликаты", page);
    m_startBtn->setMinimumHeight(38);
    m_startBtn->setMinimumWidth(190);
    m_startBtn->setStyleSheet(
        "QPushButton { background-color: #2563eb; color: white; font-weight: bold; "
        "padding: 8px 18px; border-radius: 6px; }");
    bottomBar->addWidget(m_startBtn);
    layout->addLayout(bottomBar);

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::onAddFolder);
    connect(removeBtn, &QPushButton::clicked, this, &MainWindow::onRemoveFolder);
    connect(m_startBtn, &QPushButton::clicked, this, &MainWindow::onStartScan);

    return page;
}

QWidget *MainWindow::createScanPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(14);

    QLabel *title = new QLabel("Выполнение сканирования", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    layout->addWidget(title);

    m_stageLabel = new QLabel("Этап 1 из 3: подготовка", page);
    m_stageLabel->setStyleSheet("font-size: 14px; font-weight: bold;");
    layout->addWidget(m_stageLabel);

    m_progressBar = new QProgressBar(page);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    layout->addWidget(m_progressBar);

    m_checkedCountLabel = new QLabel("Обработано объектов: 0", page);
    layout->addWidget(m_checkedCountLabel);

    m_currentFileLabel = new QLabel("Текущий файл: —", page);
    m_currentFileLabel->setWordWrap(true);
    m_currentFileLabel->setStyleSheet("color: #4b5563;");
    layout->addWidget(m_currentFileLabel);

    layout->addStretch();

    QHBoxLayout *controls = new QHBoxLayout();
    controls->addStretch();
    m_pauseBtn = new QPushButton("Пауза", page);
    m_cancelBtn = new QPushButton("Отмена", page);
    controls->addWidget(m_pauseBtn);
    controls->addWidget(m_cancelBtn);
    layout->addLayout(controls);

    connect(m_pauseBtn, &QPushButton::clicked, this, &MainWindow::onTogglePause);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::onCancelScan);

    return page;
}

QWidget *MainWindow::createResultsPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 18, 24, 18);
    layout->setSpacing(10);

    QHBoxLayout *topBar = new QHBoxLayout();
    QLabel *title = new QLabel("Результаты поиска дубликатов", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    QPushButton *exportBtn = new QPushButton("Экспорт в CSV...", page);
    QPushButton *newSearchBtn = new QPushButton("Новый поиск", page);
    topBar->addWidget(title);
    topBar->addStretch();
    topBar->addWidget(exportBtn);
    topBar->addWidget(newSearchBtn);
    layout->addLayout(topBar);

    m_summaryLabel = new QLabel("Групп не найдено", page);
    m_summaryLabel->setStyleSheet("font-size: 13px; color: #1f2937; font-weight: bold;");
    layout->addWidget(m_summaryLabel);

    // Панель автовыбора и просмотра (UC-04, REQ-FUNC-012..014)
    QHBoxLayout *selectBar = new QHBoxLayout();
    selectBar->addWidget(new QLabel("Автовыбор:", page));
    m_autoRuleCombo = new QComboBox(page);
    m_autoRuleCombo->addItem("Оставить самый новый файл");
    m_autoRuleCombo->addItem("Оставить самый старый файл");
    m_autoRuleCombo->addItem("Оставить файл с кратчайшим путём");
    selectBar->addWidget(m_autoRuleCombo);

    QPushButton *applyAutoBtn = new QPushButton("Применить правило", page);
    QPushButton *clearSelBtn = new QPushButton("Снять отметки", page);
    QPushButton *openFileBtn = new QPushButton("Открыть файл", page);
    QPushButton *revealBtn = new QPushButton("Показать в Проводнике", page);
    selectBar->addWidget(applyAutoBtn);
    selectBar->addWidget(clearSelBtn);
    selectBar->addStretch();
    selectBar->addWidget(openFileBtn);
    selectBar->addWidget(revealBtn);
    layout->addLayout(selectBar);

    m_resultsTree = new QTreeWidget(page);
    m_resultsTree->setColumnCount(4);
    m_resultsTree->setHeaderLabels({"Группа / Путь к файлу", "Размер", "Изменён", "Статус"});
    m_resultsTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_resultsTree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_resultsTree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_resultsTree->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    layout->addWidget(m_resultsTree, 1);

    // Панель безопасных действий над отмеченными копиями (UC-03, UC-08)
    QHBoxLayout *actionBar = new QHBoxLayout();
    QLabel *safeHint = new QLabel("Защита BR-01: минимум одна копия в каждой группе сохраняется.", page);
    safeHint->setStyleSheet("color: #4b5563; font-size: 12px;");
    actionBar->addWidget(safeHint);
    actionBar->addStretch();

    QPushButton *trashBtn = new QPushButton("В Корзину (по умолчанию)", page);
    trashBtn->setStyleSheet(
        "QPushButton { background-color: #2563eb; color: white; font-weight: bold; "
        "padding: 7px 14px; border-radius: 5px; }");
    QPushButton *moveBtn = new QPushButton("Переместить в папку...", page);
    QPushButton *deleteBtn = new QPushButton("Удалить навсегда...", page);
    deleteBtn->setStyleSheet("QPushButton { color: #b91c1c; padding: 7px 12px; }");

    actionBar->addWidget(trashBtn);
    actionBar->addWidget(moveBtn);
    actionBar->addWidget(deleteBtn);
    layout->addLayout(actionBar);

    connect(newSearchBtn, &QPushButton::clicked, this, &MainWindow::onNewSearch);
    connect(exportBtn, &QPushButton::clicked, this, &MainWindow::onExportCsv);
    connect(applyAutoBtn, &QPushButton::clicked, this, &MainWindow::onApplyAutoSelect);
    connect(clearSelBtn, &QPushButton::clicked, this, &MainWindow::onClearSelection);
    connect(openFileBtn, &QPushButton::clicked, this, &MainWindow::onOpenSelectedFile);
    connect(revealBtn, &QPushButton::clicked, this, &MainWindow::onRevealSelectedFile);
    connect(trashBtn, &QPushButton::clicked, this, &MainWindow::onMoveToTrash);
    connect(moveBtn, &QPushButton::clicked, this, &MainWindow::onMoveToFolder);
    connect(deleteBtn, &QPushButton::clicked, this, &MainWindow::onDeletePermanently);
    connect(m_resultsTree, &QTreeWidget::itemChanged, this, &MainWindow::onResultItemChanged);

    return page;
}

QWidget *MainWindow::createComparePlaceholderPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 24);
    QLabel *title = new QLabel("Сравнение двух папок", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    QLabel *hint = new QLabel(
        "Раздел запланирован к реализации в финальной итерации на общем трёхэтапном ядре (plan-v2).",
        page);
    hint->setWordWrap(true);
    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addStretch();
    return page;
}

QWidget *MainWindow::createSettingsPage() {
    QWidget *page = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);

    QLabel *title = new QLabel("Настройки приложения (settings.ini и cache.bin)", page);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");
    layout->addWidget(title);

    QGroupBox *hashBox = new QGroupBox("Алгоритм хэширования и кэш (REQ-FUNC-022, REQ-FUNC-025)", page);
    QHBoxLayout *hashLayout = new QHBoxLayout(hashBox);
    hashLayout->addWidget(new QLabel("Алгоритм полного хэша:", hashBox));
    m_hashAlgCombo = new QComboBox(hashBox);
    m_hashAlgCombo->addItem("SHA-256 (рекомендуется по умолчанию)");
    m_hashAlgCombo->addItem("MD5 (ускоренный режим)");
    hashLayout->addWidget(m_hashAlgCombo);
    m_useCacheCheck = new QCheckBox("Использовать бинарный кэш cache.bin", hashBox);
    m_useCacheCheck->setChecked(true);
    hashLayout->addWidget(m_useCacheCheck);
    QPushButton *clearCacheBtn = new QPushButton("Очистить кэш", hashBox);
    hashLayout->addWidget(clearCacheBtn);
    hashLayout->addStretch();
    layout->addWidget(hashBox);

    QHBoxLayout *listsRow = new QHBoxLayout();

    QGroupBox *protBox = new QGroupBox("Защищённые папки — запрет удаления (BR-02)", page);
    QVBoxLayout *protLayout = new QVBoxLayout(protBox);
    m_protectedList = new QListWidget(protBox);
    protLayout->addWidget(m_protectedList);
    QHBoxLayout *protBtns = new QHBoxLayout();
    QPushButton *addProtBtn = new QPushButton("Добавить...", protBox);
    QPushButton *remProtBtn = new QPushButton("Убрать", protBox);
    protBtns->addWidget(addProtBtn);
    protBtns->addWidget(remProtBtn);
    protBtns->addStretch();
    protLayout->addLayout(protBtns);
    listsRow->addWidget(protBox);

    QGroupBox *exclBox = new QGroupBox("Исключённые из обхода папки (REQ-FUNC-005)", page);
    QVBoxLayout *exclLayout = new QVBoxLayout(exclBox);
    m_excludedList = new QListWidget(exclBox);
    exclLayout->addWidget(m_excludedList);
    QHBoxLayout *exclBtns = new QHBoxLayout();
    QPushButton *addExclBtn = new QPushButton("Добавить...", exclBox);
    QPushButton *remExclBtn = new QPushButton("Убрать", exclBox);
    exclBtns->addWidget(addExclBtn);
    exclBtns->addWidget(remExclBtn);
    exclBtns->addStretch();
    exclLayout->addLayout(exclBtns);
    listsRow->addWidget(exclBox);

    layout->addLayout(listsRow, 1);

    QHBoxLayout *saveBar = new QHBoxLayout();
    saveBar->addStretch();
    QPushButton *saveBtn = new QPushButton("Сохранить настройки", page);
    saveBar->addWidget(saveBtn);
    layout->addLayout(saveBar);

    connect(addProtBtn, &QPushButton::clicked, this, &MainWindow::onAddProtectedFolder);
    connect(remProtBtn, &QPushButton::clicked, this, &MainWindow::onRemoveProtectedFolder);
    connect(addExclBtn, &QPushButton::clicked, this, &MainWindow::onAddExcludedFolder);
    connect(remExclBtn, &QPushButton::clicked, this, &MainWindow::onRemoveExcludedFolder);
    connect(clearCacheBtn, &QPushButton::clicked, this, &MainWindow::onClearHashCache);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::onSaveSettings);

    return page;
}

ScanOptions MainWindow::collectScanOptions() const {
    ScanOptions opts;
    for (int i = 0; i < m_foldersList->count(); ++i) {
        opts.rootFolders.append(m_foldersList->item(i)->text());
    }
    for (int i = 0; i < m_protectedList->count(); ++i) {
        opts.protectedFolders.append(m_protectedList->item(i)->text());
    }
    for (int i = 0; i < m_excludedList->count(); ++i) {
        opts.excludedFolders.append(m_excludedList->item(i)->text());
    }

    const QStringList rawExts = m_extensionsEdit->text().split(',', Qt::SkipEmptyParts);
    for (const QString &ext : rawExts) {
        if (!ext.trimmed().isEmpty()) {
            opts.extensions.append(ext.trimmed());
        }
    }

    opts.includeSubfolders = m_subfoldersCheck->isChecked();
    opts.includeHidden = m_hiddenCheck->isChecked();
    opts.minSizeBytes = qMax<qint64>(1, static_cast<qint64>(m_minSizeKbSpin->value()) * 1024LL);
    opts.maxSizeBytes = static_cast<qint64>(m_maxSizeMbSpin->value()) * 1024LL * 1024LL;
    opts.useMd5 = (m_hashAlgCombo->currentIndex() == 1);
    opts.useCache = m_useCacheCheck->isChecked();
    return opts;
}

void MainWindow::applyLoadedOptions(const ScanOptions &opts) {
    m_foldersList->clear();
    m_foldersList->addItems(opts.rootFolders);
    m_protectedList->clear();
    m_protectedList->addItems(opts.protectedFolders);
    m_excludedList->clear();
    m_excludedList->addItems(opts.excludedFolders);
    m_extensionsEdit->setText(opts.extensions.join(", "));
    m_subfoldersCheck->setChecked(opts.includeSubfolders);
    m_hiddenCheck->setChecked(opts.includeHidden);
    m_minSizeKbSpin->setValue(static_cast<int>(opts.minSizeBytes / 1024LL));
    m_maxSizeMbSpin->setValue(static_cast<int>(opts.maxSizeBytes / (1024LL * 1024LL)));
    m_hashAlgCombo->setCurrentIndex(opts.useMd5 ? 1 : 0);
    m_useCacheCheck->setChecked(opts.useCache);
}

void MainWindow::onNavigationChanged(int row) {
    if (row >= 0 && row < m_mainStack->count()) {
        m_mainStack->setCurrentIndex(row);
    }
}

static void addUniqueFolderToWidget(QWidget *parent, QListWidget *listWidget, const QString &title) {
    const QString dir = QFileDialog::getExistingDirectory(parent, title);
    if (dir.isEmpty()) {
        return;
    }
    const QString nativeDir = QDir::toNativeSeparators(dir);
    for (int i = 0; i < listWidget->count(); ++i) {
        if (listWidget->item(i)->text().compare(nativeDir, Qt::CaseInsensitive) == 0) {
            return;
        }
    }
    listWidget->addItem(nativeDir);
}

void MainWindow::onAddFolder() {
    addUniqueFolderToWidget(this, m_foldersList, "Выберите папку для поиска дубликатов");
}

void MainWindow::onRemoveFolder() {
    delete m_foldersList->takeItem(m_foldersList->currentRow());
}

void MainWindow::onAddProtectedFolder() {
    addUniqueFolderToWidget(this, m_protectedList, "Выберите защищённую папку");
}

void MainWindow::onRemoveProtectedFolder() {
    delete m_protectedList->takeItem(m_protectedList->currentRow());
}

void MainWindow::onAddExcludedFolder() {
    addUniqueFolderToWidget(this, m_excludedList, "Выберите исключаемую папку");
}

void MainWindow::onRemoveExcludedFolder() {
    delete m_excludedList->takeItem(m_excludedList->currentRow());
}

void MainWindow::onClearHashCache() {
    QFile::remove(HashCache::defaultCachePath());
    QMessageBox::information(this, "Кэш хэшей", "Файл кэша cache.bin успешно очищен.");
}

void MainWindow::onSaveSettings() {
    SettingsStore::saveOptions(collectScanOptions());
    QMessageBox::information(this, "Настройки", "Параметры сохранены в settings.ini.");
}

void MainWindow::onStartScan() {
    if (m_isScanning) {
        return;
    }
    if (m_foldersList->count() == 0) {
        QMessageBox::warning(this, "Не выбраны папки",
                             "Добавьте хотя бы одну папку для запуска поиска дубликатов.");
        return;
    }

    const ScanOptions opts = collectScanOptions();
    if (opts.maxSizeBytes > 0 && opts.maxSizeBytes < opts.minSizeBytes) {
        QMessageBox::warning(this, "Некорректный фильтр",
                             "Максимальный размер файла меньше минимального.");
        return;
    }
    SettingsStore::saveOptions(opts);

    m_isScanning = true;
    m_pauseBtn->setText("Пауза");
    m_progressBar->setValue(0);
    m_stageLabel->setText("Этап 1 из 3: обход каталогов и группировка по размеру");
    m_currentFileLabel->setText("Текущий файл: —");
    m_checkedCountLabel->setText("Обработано объектов: 0");

    m_searchFlowStack->setCurrentIndex(1);
    emit requestStartScan(opts);
}

void MainWindow::onTogglePause() {
    if (!m_isScanning || !m_worker) {
        return;
    }
    const bool nextPaused = !m_worker->isPaused();
    m_worker->setPaused(nextPaused);
    m_pauseBtn->setText(nextPaused ? "Продолжить" : "Пауза");
    if (nextPaused) {
        m_stageLabel->setText("Статус: Пауза (чтение диска приостановлено)");
    }
}

void MainWindow::onCancelScan() {
    if (m_isScanning && m_worker) {
        m_worker->cancel();
    }
}

void MainWindow::onProgressUpdated(int stage, int percent,
                                   const QString &currentPath, int checkedCount) {
    QString stageTitle;
    if (stage == 1) {
        stageTitle = "Этап 1 из 3: группировка по точному размеру";
    } else if (stage == 2) {
        stageTitle = "Этап 2 из 3: расчёт частичного хэша первых 64 КБ";
    } else {
        stageTitle = "Этап 3 из 3: расчёт полного хэша и сверка с cache.bin";
    }
    if (!m_worker->isPaused()) {
        m_stageLabel->setText(stageTitle);
    }
    m_progressBar->setValue(percent);
    m_currentFileLabel->setText("Текущий файл: " + currentPath);
    m_checkedCountLabel->setText(QString("Обработано объектов: %1").arg(checkedCount));
}

void MainWindow::onScanFinished(const QVector<DuplicateGroup> &groups,
                                const QStringList &skippedFiles) {
    m_isScanning = false;
    m_groups = groups;
    m_lastSkippedFiles = skippedFiles;

    if (m_groups.isEmpty()) {
        QMessageBox::information(this, "Результат поиска",
                                 "Дубликаты в выбранных папках не найдены.");
        m_searchFlowStack->setCurrentIndex(0);
        return;
    }

    rebuildResultsTree();
    m_searchFlowStack->setCurrentIndex(2);
}

void MainWindow::rebuildResultsTree() {
    m_updatingTreeChecks = true;
    m_resultsTree->clear();

    for (int g = 0; g < m_groups.size(); ++g) {
        const DuplicateGroup &grp = m_groups[g];
        QTreeWidgetItem *groupItem = new QTreeWidgetItem(m_resultsTree);
        groupItem->setText(0, QString("Группа %1 (%2 файла, можно освободить %3)")
                                  .arg(g + 1)
                                  .arg(grp.files.size())
                                  .arg(formatSize(grp.reclaimableBytes())));
        groupItem->setText(1, formatSize(grp.fileSize));
        groupItem->setData(0, Qt::UserRole, -1);

        for (int f = 0; f < grp.files.size(); ++f) {
            const FileEntry &fe = grp.files[f];
            QTreeWidgetItem *fileItem = new QTreeWidgetItem(groupItem);
            fileItem->setText(0, fe.path);
            fileItem->setText(1, formatSize(fe.size));
            fileItem->setText(2, fe.modified.toString("dd.MM.yyyy HH:mm"));
            fileItem->setText(3, fe.isProtected ? "Защищён (BR-02)" : "Доступен");
            fileItem->setData(0, Qt::UserRole, g);
            fileItem->setData(1, Qt::UserRole, f);
            fileItem->setFlags(fileItem->flags() | Qt::ItemIsUserCheckable);
            fileItem->setCheckState(0, fe.checked ? Qt::Checked : Qt::Unchecked);
        }
        groupItem->setExpanded(true);
    }

    m_updatingTreeChecks = false;
    updateSelectionSummary();
}

void MainWindow::updateSelectionSummary() {
    qint64 totalReclaim = 0;
    qint64 markedBytes = 0;
    int markedFiles = 0;

    for (const DuplicateGroup &grp : m_groups) {
        totalReclaim += grp.reclaimableBytes();
        for (const FileEntry &fe : grp.files) {
            if (fe.checked) {
                ++markedFiles;
                markedBytes += fe.size;
            }
        }
    }

    m_summaryLabel->setText(
        QString("Групп: %1 | Потенциал: %2 | Отмечено копий: %3 (%4) | Пропущено: %5")
            .arg(m_groups.size())
            .arg(formatSize(totalReclaim))
            .arg(markedFiles)
            .arg(formatSize(markedBytes))
            .arg(m_lastSkippedFiles.size()));
}

void MainWindow::onResultItemChanged(QTreeWidgetItem *item, int column) {
    if (m_updatingTreeChecks || column != 0 || !item) {
        return;
    }
    const int g = item->data(0, Qt::UserRole).toInt();
    const int f = item->data(1, Qt::UserRole).toInt();
    if (g < 0 || g >= m_groups.size() || f < 0 || f >= m_groups[g].files.size()) {
        return;
    }

    const bool wantChecked = (item->checkState(0) == Qt::Checked);
    DuplicateGroup &group = m_groups[g];
    FileEntry &entry = group.files[f];

    if (wantChecked && entry.isProtected) {
        m_updatingTreeChecks = true;
        item->setCheckState(0, Qt::Unchecked);
        m_updatingTreeChecks = false;
        QMessageBox::information(this, "Защищённая папка (BR-02)",
                                 "Этот файл расположен в защищённой папке и не может быть отмечен.");
        return;
    }

    if (wantChecked) {
        int alreadyChecked = 0;
        for (int i = 0; i < group.files.size(); ++i) {
            if (i != f && group.files[i].checked) {
                ++alreadyChecked;
            }
        }
        if (alreadyChecked + 1 >= group.files.size()) {
            m_updatingTreeChecks = true;
            item->setCheckState(0, Qt::Unchecked);
            m_updatingTreeChecks = false;
            QMessageBox::warning(this, "Защита последней копии (BR-01)",
                                 "Нельзя отметить все копии в группе: минимум один файл должен остаться.");
            return;
        }
    }

    entry.checked = wantChecked;
    updateSelectionSummary();
}

void MainWindow::onApplyAutoSelect() {
    const AutoSelectRule rule = static_cast<AutoSelectRule>(m_autoRuleCombo->currentIndex());
    AutoSelector::applyRule(m_groups, rule);
    rebuildResultsTree();
}

void MainWindow::onClearSelection() {
    AutoSelector::clearSelection(m_groups);
    rebuildResultsTree();
}

QString MainWindow::selectedResultFilePath() const {
    QTreeWidgetItem *cur = m_resultsTree->currentItem();
    if (!cur || cur->data(0, Qt::UserRole).toInt() < 0) {
        return QString();
    }
    return cur->text(0);
}

void MainWindow::onOpenSelectedFile() {
    const QString path = selectedResultFilePath();
    if (path.isEmpty()) {
        QMessageBox::information(this, "Просмотр файла", "Выберите конкретный файл в списке результатов.");
        return;
    }
    if (!ShellAdapter::openWithDefaultApp(path)) {
        QMessageBox::warning(this, "Ошибка открытия", "Не удалось открыть выбранный файл.");
    }
}

void MainWindow::onRevealSelectedFile() {
    const QString path = selectedResultFilePath();
    if (path.isEmpty()) {
        QMessageBox::information(this, "Проводник", "Выберите конкретный файл в списке результатов.");
        return;
    }
    if (!ShellAdapter::revealInExplorer(path)) {
        QMessageBox::warning(this, "Ошибка", "Не удалось показать файл в Проводнике Windows.");
    }
}

void MainWindow::onExportCsv() {
    if (m_groups.isEmpty()) {
        return;
    }
    const QString outPath = QFileDialog::getSaveFileName(
        this, "Сохранить отчёт о дубликатах", "duplicates_report.csv", "CSV файлы (*.csv)");
    if (outPath.isEmpty()) {
        return;
    }
    if (CsvExporter::exportGroups(outPath, m_groups)) {
        QMessageBox::information(this, "Экспорт завершён",
                                 "Отчёт успешно сохранён:\n" + QDir::toNativeSeparators(outPath));
    } else {
        QMessageBox::warning(this, "Ошибка записи", "Не удалось записать файл CSV.");
    }
}

void MainWindow::onMoveToTrash() {
    runCleanupAction(CleanupMode::MoveToTrash);
}

void MainWindow::onMoveToFolder() {
    runCleanupAction(CleanupMode::MoveToFolder);
}

void MainWindow::onDeletePermanently() {
    runCleanupAction(CleanupMode::DeletePermanently);
}

void MainWindow::runCleanupAction(CleanupMode mode) {
    QString validationError;
    if (!m_actionService->validateSelection(m_groups, validationError)) {
        QMessageBox::warning(this, "Проверка безопасности (UC-08)", validationError);
        return;
    }

    QString targetFolder;
    if (mode == CleanupMode::MoveToFolder) {
        targetFolder = QFileDialog::getExistingDirectory(this, "Выберите папку для переноса копий");
        if (targetFolder.isEmpty()) {
            return;
        }
    }

    if (mode == CleanupMode::MoveToTrash && m_actionService->hasUnsupportedTrashVolumes(m_groups)) {
        const auto ans = QMessageBox::warning(
            this, "Предупреждение о Корзине (BR-04)",
            "Часть отмеченных файлов находится на съёмном или сетевом носителе, "
            "где системная Корзина может быть недоступна. Продолжить попытку перемещения?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ans != QMessageBox::Yes) {
            return;
        }
    }

    QString promptText;
    if (mode == CleanupMode::MoveToTrash) {
        promptText = "Переместить отмеченные лишние копии в Корзину Windows?";
    } else if (mode == CleanupMode::MoveToFolder) {
        promptText = "Переместить отмеченные лишние копии в папку:\n"
            + QDir::toNativeSeparators(targetFolder) + " ?";
    } else {
        promptText = "ВНИМАНИЕ: отмеченные файлы будут удалены БЕЗВОЗВРАТНО мимо Корзины.\n"
                     "Вы действительно хотите продолжить?";
    }

    if (QMessageBox::question(this, "Подтверждение операции", promptText,
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    const ActionSummary summary = m_actionService->executeCleanup(m_groups, mode, targetFolder);
    QString report = QString("Обработано файлов: %1\nОсвобождено объёма: %2")
                         .arg(summary.processedCount)
                         .arg(formatSize(summary.freedBytes));
    if (summary.skippedCount > 0) {
        report += QString("\nПропущено: %1").arg(summary.skippedCount);
    }
    QMessageBox::information(this, "Итог очистки", report);

    if (m_groups.isEmpty()) {
        m_searchFlowStack->setCurrentIndex(0);
    } else {
        rebuildResultsTree();
    }
}

void MainWindow::onScanCancelled() {
    m_isScanning = false;
    m_searchFlowStack->setCurrentIndex(0);
}

void MainWindow::onNewSearch() {
    m_searchFlowStack->setCurrentIndex(0);
}

QString MainWindow::formatSize(qint64 bytes) {
    if (bytes < 1024) {
        return QString("%1 Б").arg(bytes);
    }
    if (bytes < 1024 * 1024) {
        return QString("%1 КБ").arg(bytes / 1024.0, 0, 'f', 1);
    }
    if (bytes < 1024LL * 1024LL * 1024LL) {
        return QString("%1 МБ").arg(bytes / (1024.0 * 1024.0), 0, 'f', 2);
    }
    return QString("%1 ГБ").arg(bytes / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
}
