/*
  Launchy: Application Launcher
  Copyright (C) 2007-2010  Josh Karlin, Simon Capewell

  This program is free software; you can redistribute it and/or
  modify it under the terms of the GNU General Public License
  as published by the Free Software Foundation; either version 2
  of the License, or (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program; if not, write to the Free Software
  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
*/

#include "LaunchyWidget.h"

#include <QApplication>
#include <QScrollBar>
#include <QMessageBox>
#include <QMenu>
#include <QSystemTrayIcon>
#include <QPushButton>
#include <QTimer>
#include <QPainter>
#include <QDir>
#include <QStyleFactory>
#include <QLocale>
#include <QNetworkProxy>
#include <QPixmap>
#include <QBitmap>
#include <QKeyEvent>
#include <QCloseEvent>
#include <QInputMethodEvent>
#include <QMouseEvent>
#include <QScreen>
#include <QUrl>
#include <QDateTime>
#include <QDesktopServices>

#include <QHotkey/QHotkey>

#include "PluginInterface/PluginInterface.h"
#include "PluginInterface/PluginMsg.h"
#include "PluginInterface/Runtime.h"

#include "PluginInterface/PluginLabels.h"
#include "Core/OptionItem.h"
#include "Core/SettingsManager.h"
#include "Core/Logger.h"
#include "Core/Catalog.h"
#include "Core/CatalogBuilder.h"
#include "Core/CatalogFast.h"
#include "Core/CatalogRanking.h"
#include "Core/CatalogSchedule.h"
#include "Core/CatalogSlow.h"
#include "Core/PluginRegistry.h"

#include "Platform/Platform.h"

#include "IconDelegate.h"
#include "OptionDialog.h"
#include "FileSearch.h"
#include "TranslationManager.h"
#include "LaunchyApp.h"
#include "Fader.h"
#include "IconDelegate.h"
#include "AnimationLabel.h"
#include "CharListWidget.h"
#include "CharLineEdit.h"
#include "PluginFactory.h"
#include "UpdateChecker.h"
#include "LaunchyVersion.h"
#include "MemProfiler.h"
#include "CatalogUpdateChannel.h"

namespace launchy {

// for qt flags
// check this page https://stackoverflow.com/questions/10755058/qflags-enum-type-conversion-fails-all-of-a-sudden
using ::operator|;

// minimum system idle time (in seconds) required before a scheduled
// catalog rebuild is allowed to start
static const int CATALOG_REBUILD_SYSTEM_IDLE_SECONDS = 10 * 60;

// How often the daily schedule re-reads the clock. A poll rather than one long
// timer armed to the next target: the target is a wall-clock time, and a
// remaining-milliseconds computation drifts across suspend/resume and clock
// corrections, and cannot express a day whose target hour does not exist (the
// spring-forward day). Re-reading the clock is always right and costs an
// integer comparison a minute.
static const int CATALOG_REBUILD_SCHEDULE_POLL_MS = 60 * 1000;

// The single widget of this executable. It lives at file scope on purpose: the
// constructor has to publish the object before it is fully built (see below),
// and cleanupLaunchyWidget() has to reach it without being a member or a friend.
// No other translation unit touches it -- use LaunchyWidget::instance().
static LaunchyWidget* g_widgetInstance = nullptr;

LaunchyWidget::LaunchyWidget(const StartupOption& option)
    // The list follows the member declaration order in the header: that is the
    // order the members are really constructed in, and keeping the two in step
    // avoids -Wreorder surprises where an initializer reads a member that is
    // still uninitialized.
    : QWidget(nullptr),
      m_skinChanged(false),
      m_inputBox(new CharLineEdit(this)),
      m_outputBox(new QLabel(this)),
      m_outputIcon(new QLabel(this)),
      m_alternativeList(new CharListWidget(this)),
      m_optionButton(new QPushButton(this)),
      m_closeButton(new QPushButton(this)),
      m_workingAnimation(new AnimationLabel(this)),
      m_trayIcon(new QSystemTrayIcon(this)),
      m_fader(new Fader(this)),
      m_pHotKey(new QHotkey(this)),
      m_rebuildTimer(new QTimer(this)),
      m_dailyRebuildTimer(new QTimer(this)),
      m_dropTimer(new QTimer(this)),
      m_searchTimer(new QTimer(this)),
      m_catalogLock(),
      m_updateChannel(nullptr),
      m_catalog(nullptr),
      m_dragging(false),
      m_menuOpen(false),
      m_optionDialog(nullptr),
      m_optionsOpen(false) {

    // Publish ourselves as the singleton as early as possible, the rest of the
    // constructor can then safely use g_mainWidget. The startup command runs at
    // the end of this constructor and may open the options dialog, which reads
    // g_mainWidget->getHotkey(). Without this, g_widgetInstance was still null
    // there and opening the options dialog crashed.
    g_widgetInstance = this;

    // The command line as this constructor will act on it. The parameter is
    // read only (it belongs to main()), but the startup logic below adds to it:
    // a first run or always-show has to show the window, a missing catalog has
    // to be rebuilt, an unusable hotkey overrides the whole request.
    StartupOption startup = option;

    // The ini values whose effect the core cannot apply are read here, right
    // where they are applied: the log level, the language, the widget style and
    // the application proxy. No snapshot object in between, so none of them can
    // go stale between being read and being used.
    //
    // Logging comes first, because the rest of this constructor is where startup
    // failures have to become visible. setDebugLogEnabled() also opens
    // launchy.log, so it is called even when nothing asks for debug output.
    //
    // -debug was already acted on in main(), but its effect is decided here: the
    // level is set once from the parsed option OR the ini key, so the key can
    // never lower what the command line asked for. Checking startup.debug rather
    // than the logger's current level keeps the value in one place -- the command
    // line -- instead of reading logger state back out.
    log::setDebugLogEnabled(
        startup.debug
        || g_settings->value(OPTION_DEBUG_LOG, OPTION_DEBUG_LOG_DEFAULT).toBool());

    qInfo() << "Launchy version:" << LAUNCHY_VERSION_STRING
            << "(git " << LAUNCHY_GIT_HASH
            << "build " << LAUNCHY_BUILD_TIME_STRING << ")";
    const SettingsManager& settings = SettingsManager::instance();
    qInfo("Loading settings in %s mode from %s",
          settings.isPortable() ? "portable" : "installed",
          qPrintable(settings.configDirectory()));

    // The language decides every tr() text created below, so it goes in before
    // the first of them exists.
    const QString language = g_settings->value(OPTION_LANGUAGE,
                                               OPTION_LANGUAGE_DEFAULT).toString();
    TranslationManager::instance().setLocale(language.isEmpty() ? QLocale::system()
                                                               : QLocale(language));

    // The widget style. The child widgets built in the member list above already
    // exist, but a style change repolishes every widget, so they pick it up.
    qApp->setStyle(QStyleFactory::create(
        g_settings->value(OPTION_APPSTYLE, OPTION_APPSTYLE_DEFAULT).toString()));

    // The application proxy, installed before the update checker starts since
    // that is what consumes it. The type is written by the options dialog as a
    // QNetworkProxy::ProxyType variant and comes back from the ini as text, so
    // accept either spelling instead of relying on QVariant's enum conversion.
    bool proxyTypeRead = false;
    const int proxyType = g_settings->value(OPTION_PROXY_TYPE, OPTION_PROXY_TYPE_DEFAULT)
                              .toString().toInt(&proxyTypeRead);
    QNetworkProxy proxy;
    proxy.setType(static_cast<QNetworkProxy::ProxyType>(
        proxyTypeRead ? proxyType : OPTION_PROXY_TYPE_DEFAULT));
    proxy.setHostName(g_settings->value(OPTION_PROXY_SERVER_NAME,
                                        OPTION_PROXY_SERVER_NAME_DEFAULT).toString());
    proxy.setPort(g_settings->value(OPTION_PROXY_SERVER_PORT,
                                    OPTION_PROXY_SERVER_PORT_DEFAULT).toString().toUInt());
    if (g_settings->value(OPTION_PROXY_REQUIRE_PASSWORD,
                          OPTION_PROXY_REQUIRE_PASSWORD_DEFAULT).toBool()) {
        proxy.setUser(g_settings->value(OPTION_PROXY_USERNAME,
                                        OPTION_PROXY_USERNAME_DEFAULT).toString());
        proxy.setPassword(g_settings->value(OPTION_PROXY_PASSWORD,
                                            OPTION_PROXY_PASSWORD_DEFAULT).toString());
    }
    QNetworkProxy::setApplicationProxy(proxy);

    // Select the catalog implementation once at startup; changing the search
    // mode requires a restart. The widget owns it for its whole lifetime and
    // only hands it to the builder for rebuilds.
    int mode = g_settings->value(OPTION_SEARCH_MODE, OPTION_SEARCH_MODE_DEFAULT).toInt();
    if (mode == 1) {
        m_catalog = new CatalogSlow;
    }
    else {
        m_catalog = new CatalogFast;
    }

    // The promotion lookup is not installed here any more: the ranking takes it
    // as an argument at search time (see doSearch), so the catalog holds no
    // pointer into the history store this widget owns.

#if defined(Q_OS_WIN) || defined(Q_OS_LINUX)
    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool);
#elif defined(Q_OS_MAC)
    setWindowFlags(Qt::FramelessWindowHint);
#endif

    setObjectName("launchy");
    setWindowTitle(tr("Launchy"));

#if defined(Q_OS_WIN)
    setWindowIcon(QIcon(":/resources/launchy128.png"));
#elif defined(Q_OS_MAC)
    setWindowIcon(QIcon("../Resources/launchy_icon_mac.icns"));
    //setAttribute(Qt::WA_MacAlwaysShowToolWindow);
#endif

    setAttribute(Qt::WA_AlwaysShowToolTips);
    setAttribute(Qt::WA_InputMethodEnabled);
    if (platform().supportsAlphaBorder()) {
        setAttribute(Qt::WA_TranslucentBackground);
    }
    setFocusPolicy(Qt::ClickFocus);

    createActions();

    connect(&m_iconExtractor, &IconExtractor::iconExtracted,
            this, &LaunchyWidget::iconExtracted);

    m_inputBox->setObjectName("input");
    connect(m_inputBox, &CharLineEdit::keyPressed,
            this, &LaunchyWidget::onInputBoxKeyPressed);
    connect(m_inputBox, &CharLineEdit::focusOut,
            this, &LaunchyWidget::onInputBoxFocusOut);
    connect(m_inputBox, &CharLineEdit::inputMethod,
            this, &LaunchyWidget::onInputBoxInputMethod);
    // textEdited is the only reliable "the query really changed" signal: it also
    // fires for backspace, delete, cursor edits and paste, all of which reach
    // keyPressEvent() with an empty QKeyEvent::text() and would otherwise never
    // trigger a search. It is debounced, so plain typing just restarts the timer.
    connect(m_inputBox, &QLineEdit::textEdited,
            this, &LaunchyWidget::onInputBoxTextEdited);

    m_outputBox->setObjectName("output");
    m_outputBox->setAlignment(Qt::AlignHCenter);

    m_outputIcon->setObjectName("outputIcon");
    m_outputIcon->setGeometry(QRect());

    m_alternativeList->setObjectName("alternatives");
    setAlternativeListMode(g_settings->value(OPTION_CONDENSEDVIEW, OPTION_CONDENSEDVIEW_DEFAULT).toInt());
    connect(m_alternativeList, &QListWidget::currentRowChanged,
            this, &LaunchyWidget::onAlternativeListRowChanged);
    connect(m_alternativeList, &CharListWidget::keyPressed,
            this, &LaunchyWidget::onAlternativeListKeyPressed);
    connect(m_alternativeList, &CharListWidget::focusOut,
            this, &LaunchyWidget::onAlternativeListFocusOut);

    m_optionButton->setObjectName("opsButton");
    m_optionButton->setToolTip(tr("Options"));
    m_optionButton->setGeometry(QRect());
    connect(m_optionButton, &QPushButton::clicked,
            this, &LaunchyWidget::showOptionDialog);

    m_closeButton->setObjectName("closeButton");
    m_closeButton->setToolTip(tr("Close"));
    m_closeButton->setGeometry(QRect());
    connect(m_closeButton, &QPushButton::clicked,
            qApp, &QApplication::quit);

    m_workingAnimation->setObjectName("workingAnimation");
    m_workingAnimation->setGeometry(QRect());

    // tray icon
    if (!m_trayIcon->contextMenu()) {
        QMenu* trayMenu = new QMenu(this);
        trayMenu->addAction(m_actShow);
        trayMenu->addAction(m_actReloadSkin);
        trayMenu->addAction(m_actRebuild);
        trayMenu->addSeparator();
        trayMenu->addAction(m_actOptions);
        trayMenu->addAction(m_actCheckUpdate);
        trayMenu->addSeparator();
        trayMenu->addAction(m_actRestart);
        trayMenu->addAction(m_actExit);
        m_trayIcon->setContextMenu(trayMenu);
    }

    m_trayIcon->setIcon(QIcon(":/resources/launchy16.png"));

    connect(m_trayIcon, &QSystemTrayIcon::activated,
            this, &LaunchyWidget::trayIconActivated);

    connect(m_trayIcon, &QSystemTrayIcon::messageClicked,
            this, &LaunchyWidget::trayMessageClicked);

    if (g_settings->value(OPTION_HIDE_TRAY_ICON, OPTION_HIDE_TRAY_ICON_DEFAULT).toBool()) {
        hideTrayIcon();
    }
    else {
        showTrayIcon();
    }

    connect(m_fader, &Fader::fadeLevel, this, &LaunchyWidget::setFadeLevel);

    // If this is the first time running or a new version, call updateVersion
    int version = g_settings->value(OPTION_VERSION, OPTION_VERSION_DEFAULT).toInt();
    if (version != LAUNCHY_VERSION) {
        updateVersion(version);
        startup.show = true;
    }

    // Set the general options. Always-show needs no widget state: it is read
    // from the settings wherever it is used. At startup the window is still
    // hidden, so the value alone decides whether it has to be shown.
    if (g_settings->value(OPTION_ALWAYSSHOW, OPTION_ALWAYSSHOW_DEFAULT).toBool()) {
        startup.show = true;
    }
    setAlwaysTop(g_settings->value(OPTION_ALWAYSTOP, OPTION_ALWAYSTOP_DEFAULT).toBool());

    // Set the hotkey
    QKeySequence hotkey = getHotkey();
    connect(m_pHotKey, &QHotkey::activated, this, &LaunchyWidget::onHotkey);
    if (!setHotkey(hotkey)) {
        QMessageBox::warning(this, tr("Launchy"),
                             tr("The hotkey %1 is already in use, please select another.")
                             .arg(hotkey.toString()));
        // Without a hotkey the launcher can only be reached through the tray, so
        // this overrides what was asked on the command line: show the window and
        // the options dialog, where another hotkey can be picked. Everything
        // else in the struct was read by main() before the widget existed.
        startup = StartupOption();
        startup.show = true;
        startup.options = true;
    }

    // Publish where this process lives before anything can look for it: the
    // lock is what `launchy --update-catalog` probes to decide whether anybody is
    // here to serve a catalog rebuild, and the channel is what such a request
    // arrives through. Both belong to this configuration directory only, so
    // profiles never see each other's requests.
    //
    // Order matters twice. The lock is taken first, so a scheduled run that
    // fires while this constructor is still running sees "someone is here" and
    // delivers instead of skipping. The channel is created after that and adopts
    // whatever request is already on disk as handled -- a note from an earlier
    // session is covered by this startup, replaying it would only rebuild twice.
    //
    // Neither failure is fatal: SingleApplication already guarantees one
    // launcher per executable, so a lock we cannot take means a second copy
    // started from another path, and the launcher itself works regardless.
    const QString configDirectory = settings.configDirectory();
    if (!m_catalogLock.tryTake(configDirectory)) {
        qWarning() << "LaunchyWidget: cannot take" << CatalogLock::lockFilePath(configDirectory)
                   << "- catalog updates requested by the command line will not be served";
    }
    m_updateChannel = new CatalogUpdateChannel(configDirectory, this);
    connect(m_updateChannel, &CatalogUpdateChannel::requested,
            this, &LaunchyWidget::buildCatalog);

    // Load the catalog
    connect(&m_catalogBuilder, &CatalogBuilder::catalogIncrement,
            this, &LaunchyWidget::catalogProgressUpdated);
    connect(&m_catalogBuilder, &CatalogBuilder::catalogFinished,
            this, &LaunchyWidget::catalogBuilt);

    // Rescan if the catalog is missing or if catalog directories were
    // rewritten because the user home directory changed (account rename
    // or settings migrated to another machine)
    if (!m_catalog->load(SettingsManager::instance().catalogFilename())
        || g_needRebuildCatalog.fetchAndStoreRelaxed(0) > 0) {
        startup.rescan = true;
    }

    // Load the history
    m_history.load(SettingsManager::instance().historyFilename());

    // Load fail-safe basic skin
    QFile basicSkinFile(":/resources/basicskin.qss");
    basicSkinFile.open(QFile::ReadOnly);
    qApp->setStyleSheet(basicSkinFile.readAll());
    // Load skin
    applySkin(g_settings->value(OPTION_SKIN, OPTION_SKIN_DEFAULT).toString());

    // Move to saved position
    loadPosition(g_settings->value(OPTION_POS, OPTION_POS_DEFAULT).toPoint());

    connect(LaunchyApp::instance(), &SingleApplication::instanceStarted,
            this, &LaunchyWidget::onSecondInstance);

    // reload skin after new screen is added or removed
    connect(qApp, &QGuiApplication::screenAdded,
            this, &LaunchyWidget::onScreenChanged);

    connect(qApp, &QGuiApplication::screenRemoved,
            this, &LaunchyWidget::onScreenChanged);

    connect(qApp, &QGuiApplication::primaryScreenChanged,
            this, &LaunchyWidget::onScreenChanged);

    // Set the timers
    m_dropTimer->setSingleShot(true);
    connect(m_dropTimer, &QTimer::timeout, this, &LaunchyWidget::dropTimeout);

    m_rebuildTimer->setSingleShot(true);
    connect(m_rebuildTimer, &QTimer::timeout,
            this, &LaunchyWidget::scheduledBuildCatalog);
    startRebuildTimer();

    // The daily schedule is absolute rather than relative, so it polls; the
    // tick decides whether the target has been reached.
    connect(m_dailyRebuildTimer, &QTimer::timeout,
            this, &LaunchyWidget::dailyRebuildTick);
    startDailyRebuildTimer();

    // debounce the catalog search while typing. A short single-shot
    // window means only the final query after the user pauses triggers the
    // (potentially expensive) scan, instead of one search per keystroke.
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(60);
    connect(m_searchTimer, &QTimer::timeout,
            this, &LaunchyWidget::doSearch);

    // start update checker
    UpdateChecker::instance().startup();

    // Load the plugins. The factory is a stack object for this pass only: the
    // loaders it keeps are never unloaded, so nothing has to outlive it.
    PluginFactory factory;
    PluginRegistry::instance().loadPlugins(factory);
    launchy::memprof::record("widget:after-loadPlugins");

    executeStartupCommand(startup);
}

LaunchyWidget::~LaunchyWidget() {
    g_widgetInstance = nullptr;

    // The worker thread scans m_catalog, so it has to be stopped before the
    // catalog is deleted; member destruction alone can not do that for a plain
    // pointer.
    m_catalogBuilder.shutdown();
    delete m_catalog;
    m_catalog = nullptr;

    m_trayIcon->hide();

    if (m_optionDialog) {
        m_optionDialog->close();
        delete m_optionDialog;
        m_optionDialog = nullptr;
    }
}

LaunchyWidget* LaunchyWidget::instance() {
    return g_widgetInstance;
}

void cleanupLaunchyWidget() {
    if (g_widgetInstance) {
        delete g_widgetInstance;
        g_widgetInstance = nullptr;
    }
}

void LaunchyWidget::executeStartupCommand(const StartupOption& option) {
    // -rescue asks for a known-good window before anything else: the saved
    // position may be off-screen and the saved skin unreadable, and both are
    // what would keep the launcher from being usable. It also implies showing
    // the window -- a reset nobody can see is pointless.
    if (option.rescue) {
        // The saved position may sit outside every screen, so ask for the screen
        // covering the window center and let screenAtIndex() fall back when there is none.
        QScreen* screen = screenAtIndex(0);
        if (!screen) {
            qWarning() << "LaunchyWidget::executeStartupCommand, ResetPosition skipped, no screen available";
        }
        else {
            QRect rectScreen = screen->availableGeometry();
            QRect rectWidget = geometry();

            QPoint pos(rectScreen.width() / 2 - rectWidget.width() / 2,
                      rectScreen.height() / 2 - rectWidget.height() / 2);
            move(pos);
        }

        setOpaqueness(100);
        showTrayIcon();
        applySkin("Default");
    }

    if (option.show || option.rescue) {
        showLaunchy();
    }

    if (option.options) {
        showOptionDialog();
    }

    if (option.rescan) {
        buildCatalog();
    }

    if (option.exit) {
        exit();
    }
}

void LaunchyWidget::showEvent(QShowEvent* event) {
    if (m_skinChanged) {
        // output icon may changed with skin
        updateOutputSize();
        m_skinChanged = false;
    }
    QWidget::showEvent(event);
}

void LaunchyWidget::paintEvent(QPaintEvent* event) {
    // Do the default draw first to render any background specified in the stylesheet
    QStyleOption styleOption;
    styleOption.initFrom(this);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    style()->drawPrimitive(QStyle::PE_Widget, &styleOption, &painter, this);

    // Now draw the standard frame.png graphic if there is one
    if (!m_frameGraphic.isNull()) {
        painter.drawPixmap(0, 0, m_frameGraphic);
    }

    QWidget::paintEvent(event);
}

void LaunchyWidget::setAlternativeListMode(int mode) {
    m_alternativeList->setListMode(mode);
}

bool LaunchyWidget::setHotkey(const QKeySequence& hotkey) {
    QKeySequence seqOld = m_pHotKey->shortcut();
    m_pHotKey->setShortcut(hotkey, true);

    if (!m_pHotKey->isRegistered()) {
        m_pHotKey->setShortcut(seqOld, true);
        return false;
    }

    m_trayIcon->setToolTip(tr("Launchy %1\npress %2 to activate")
                           .arg(LAUNCHY_VERSION_STRING)
                           .arg(hotkey.toString()));

    return true;
}

// Repopulate the alternatives list with the current search results
// and set its size and position accordingly.
void LaunchyWidget::updateAlternativeList(bool resetSelection) {
    int mode = g_settings->value(OPTION_CONDENSEDVIEW, OPTION_CONDENSEDVIEW_DEFAULT).toInt();

    int i = 0;
    for (; i < m_searchResult.size(); ++i) {
        qDebug() << "LaunchyWidget::updateAlternativeList," << i << ":"
                 << m_searchResult[i].shortName << ","
                 << m_searchResult[i].fullPath;
        QString fullPath = QDir::toNativeSeparators(m_searchResult[i].fullPath);
#ifndef NDEBUG
        fullPath += QString(" (%1 launches)").arg(m_searchResult[i].usage);
#endif
        QListWidgetItem* item = nullptr;
        if (i < m_alternativeList->count()) {
            item = m_alternativeList->item(i);
        }
        else {
            item = new QListWidgetItem(fullPath, m_alternativeList);
        }

        if (item->data(mode == 1 ? ROLE_SHORT : ROLE_FULL) != fullPath) {
            // condensedTempIcon is a blank icon or null
            item->setData(ROLE_ICON, QIcon());
            item->setSizeHint(QSize(32, 32));
        }
        item->setData(mode == 1 ? ROLE_FULL : ROLE_SHORT, m_searchResult[i].shortName);
        item->setData(mode == 1 ? ROLE_SHORT : ROLE_FULL, fullPath);
        item->setData(Qt::UserRole, m_searchResult[i].fullPath);

        if (i >= m_alternativeList->count()) {
            m_alternativeList->addItem(item);
        }
    }

    while (m_alternativeList->count() > i) {
        delete m_alternativeList->takeItem(i);
    }

    if (resetSelection) {
        m_alternativeList->setCurrentRow(0);
    }

    m_iconExtractor.processIcons(m_searchResult);

    m_alternativeList->updateGeometry(pos(), m_inputBox->pos());
}


void LaunchyWidget::showAlternativeList() {
    // Ensure that any pending shows of the alternatives list are cancelled
    // so that we only update the list once.
    m_dropTimer->stop();

    m_alternativeList->show();
    m_alternativeList->setFocus();
}


void LaunchyWidget::hideAlternativeList() {
    // Ensure that any pending shows of the alternatives list are cancelled
    // so that the list isn't erroneously shown shortly after being dismissed.
    m_dropTimer->stop();
    
    // clear the selection before hiding to prevent flicker
    if (m_alternativeList->isVisible()) {
        m_alternativeList->setCurrentRow(-1);
        // m_alternativeList->repaint();
        m_alternativeList->hide();
        m_iconExtractor.stop();
    }
}

void LaunchyWidget::launchItem() {
    if (m_inputData.empty()) {
        return;
    }

    // A history row is a placeholder CatItem that search()/getAllItem() build
    // for the alternatives list (pluginName == NAME_HISTORY, data == history
    // index, shortName == the whole "key <sep> query" line). Expand it back
    // into the original command segments before launching, so the launch
    // routes through the original plugin (Verby, WebSearchPy, ...) with the
    // real segments -- running the first segment's path with the second
    // segment's text as a literal argument string would mis-handle plugin
    // actions such as "Code <sep> Open containing folder".
    if (m_inputData[0].getTopResult().pluginName == NAME_HISTORY) {
        const int historyIndex = (int)(int64_t)(m_inputData[0].getTopResult().data);
        InputDataList historyEntry = m_history.getItem(historyIndex);
        if (!historyEntry.isEmpty()) {
            m_inputData = historyEntry;
        }
    }

    qDebug() << "LaunchyWidget::launchItem, inputdata size:" << m_inputData.size();

    // Snapshot the query before anything can pump the message loop. A plugin's
    // launchItem (Verby runs ShellExecuteExW) or platform().runProgram() below
    // can re-enter processInput(), which replaces m_inputData; every read after
    // this point comes from the copy instead of the live list. QList is
    // implicitly shared, so this is a refcount bump, not a deep copy.
    const InputDataList inputDataSnapshot = m_inputData;

    // Taken from the snapshot, so the item and the arguments/history entry
    // below always describe the same query. A value rather than a reference:
    // it is handed to plugins as a mutable pointer, and the snapshot element is
    // const here.
    CatItem item = inputDataSnapshot[0].getTopResult();
    qDebug() << "LaunchyWidget::launchItem, item.shortName:" << item.shortName
             << "item.fullPath:" << item.fullPath
             << "item.pluginName:" << item.pluginName
             << "item.data:" << item.data;

    int ops = MSG_CONTROL_LAUNCHITEM;

    if (item.pluginName != NAME_LAUNCHY) {
        ops = PluginRegistry::instance().launchItem(&m_inputData, &item);
        switch (ops) {
        case MSG_CONTROL_EXIT:
            exit();
            break;
        case MSG_CONTROL_OPTIONS:
            showOptionDialog();
            break;
        case MSG_CONTROL_REBUILD:
            buildCatalog();
            break;
        case MSG_CONTROL_RELOADSKIN:
            reloadSkin();
            break;
        default:
            break;
        }
    }

    qDebug() << "LaunchyWidget::launchItem, ops after plugins:" << ops;

    if (ops == MSG_CONTROL_LAUNCHITEM) {
        QString args;
        if (item.pluginName == NAME_HISTORY) {
            qDebug() << "LaunchyWidget::launchItem, get args from history";
            int historyIndex = (int)(int64_t)(item.data);
            InputDataList inputData = m_history.getItem(historyIndex);
            if (!inputData.isEmpty()) {
                for (int i = 1; i < inputData.count(); ++i) {
                    args += inputData[i].getText() + " ";
                }
            }
            else {
                // The entry aged out of the history (trimmed to the configured
                // maximum, or deleted) since the alternatives list was built,
                // fall back on the command line that is still on screen.
                qWarning() << "LaunchyWidget::launchItem, history entry gone:"
                           << historyIndex
                           << ", history size:" << m_history.getItemCount();
                for (int i = 1; i < inputDataSnapshot.count(); ++i) {
                    args += inputDataSnapshot[i].getText() + " ";
                }
            }
        }
        else if (inputDataSnapshot.count() > 1) {
            for (int i = 1; i < inputDataSnapshot.count(); ++i) {
                args += inputDataSnapshot[i].getText() + " ";
            }
        }

        qDebug() << "LaunchyWidget::launchItem, cmd:" << item.fullPath << "args:" << args;

        if (item.fullPath.isEmpty()) {
            // Nothing to run. Passing an empty path to the platform would fall
            // back to Launchy's own working directory and open it in Explorer.
            qWarning() << "LaunchyWidget::launchItem, no file path to launch, item:"
                       << item.shortName << ", plugin:" << item.pluginName;
        }
        else {
            platform().runProgram(item.fullPath, args);
        }
    }

    // udpate outputbox
    updateOutputItem(item);

    m_catalog->incrementUsage(item);
    m_history.addItem(inputDataSnapshot);
}

void LaunchyWidget::onAlternativeListRowChanged(int row) {
    // Selecting a row rewrites the input box and m_inputData by hand (history
    // preview, auto suggest). Block the input box signals for the whole handler:
    // QLineEdit::insert() emits textEdited even when the resulting text is
    // unchanged, and the textEdited fallback would then re-parse m_inputData and
    // schedule a debounced search - which in turn rebuilds the list, moves the
    // current row and lands back here.
    QSignalBlocker inputSignalBlocker(m_inputBox);

    // Check that index is a valid history item index
    // If the current entry is a history item or there is no text entered
    if (row < 0 || row >= m_searchResult.count()) {
        qWarning() << "LaunchyWidget::onAlternativeListRowChanged, invalid row:" << row
                   << ", current row:" << m_alternativeList->currentRow();
        return;
    }

    const CatItem& item = m_searchResult[row];
    qDebug() << "LaunchyWidget::onAlternativeListRowChanged, row:" << row
             << ", item.fullpath:" << item.fullPath
             << ", item.shortName:" << item.shortName
             << ", item.pluginName:" << item.pluginName
             << ", inputBox:" << m_inputBox->text();

    if ( item.pluginName == NAME_HISTORY
         || (!m_inputData.isEmpty()
             && m_inputData.first().hasLabel(LABEL_HISTORY))
         || m_inputBox->text().isEmpty() ) {
        // Used a void* to hold an int.. ick!
        // BUT! Doing so avoids breaking existing catalogs

        // The row index inside the alternatives list has nothing to do with a
        // history index: m_searchResult also carries catalog, plugin and file
        // search matches, so its count is never a valid upper bound for the
        // history. The history index is the one carried by the item itself, and
        // getItem() hands back an empty entry when it no longer resolves, which
        // is how a stale index (the history shrank after the list was built) is
        // caught here.
        int historyIndex = (int)(int64_t)(item.data);
        InputDataList historyEntry = m_history.getItem(historyIndex);
        if (item.pluginName == NAME_HISTORY && !historyEntry.isEmpty()) {
            qDebug() << "LaunchyWidget::onAlternativeListRowChanged, list history"
                     << item.shortName;

            m_inputData = historyEntry;
            m_inputBox->selectAll();
            m_inputBox->insert(m_inputData.toString());
            m_inputBox->selectAll();
            m_outputBox->setText(m_inputData[0].getTopResult().shortName);
            // No need to fetch the icon again, just grab it from the alternatives row
            m_outputIcon->setPixmap(m_alternativeList->item(row)->icon().pixmap(m_outputIcon->size()));
            m_outputItem = item;
            // Previewing a history entry highlights the whole command it ran, so
            // the match text is the full entry, not just its last segment.
            setSearchText(m_inputData.toString());
        }
    }
    else if (!m_inputData.isEmpty() && (m_inputData.last().hasLabel(LABEL_AUTOSUGGEST)
                                        || !m_inputData.last().hasText())) {
        qDebug() << "LaunchyWidget::onAlternativeListRowChanged"
                 << ", auto suggest:" << item.shortName
                 << ", m_inputData.size():" << m_inputData.size();

        m_inputData.last().setText(item.shortName);
        m_inputData.last().setTopResult(item);

        QString inputRoot = m_inputData.toString(true);
        m_inputBox->selectAll();
        m_inputBox->insert(inputRoot + item.shortName);
        m_inputBox->setSelection(inputRoot.length(), item.shortName.length());

        m_outputBox->setText(item.shortName);
        // No need to fetch the icon again, just grab it from the alternatives row
        m_outputIcon->setPixmap(m_alternativeList->item(row)->icon().pixmap(m_outputIcon->size()));
        m_outputItem = item;
        // The completed text no longer corresponds to the list below it, so
        // nothing is highlighted until the next search rebuilds the rows.
        setSearchText(QString());
    }
    else {
        qDebug() << "LaunchyWidget::onAlternativeListRowChanged, update top result";
        m_inputData.last().setTopResult(item);
    }

    qDebug() << "LaunchyWidget::onAlternativeListRowChanged, input box text:"
             << m_inputBox->text();
}

void LaunchyWidget::onInputBoxKeyPressed(QKeyEvent* event) {
    if (event == nullptr) {
        return;
    }

    // Launchy widget would not receive Key_Tab from inputbox,
    // we have to pass it manually
    if (event->key() == Qt::Key_Tab) {
        qDebug() << "LaunchyWidget::onInputBoxKeyPressed,"
                 << "pass event to LaunchyWidget::keyPressEvent";
        keyPressEvent(event);
    }
    else {
//        qDebug() << "LaunchyWidget::onInputBoxKeyPressed,"
//            << "event ignored";
        event->ignore();
    }
}

void LaunchyWidget::onAlternativeListKeyPressed(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        hideAlternativeList();
        m_inputBox->setFocus();
        event->ignore();
    }
    else if (event->key() == Qt::Key_Return
             || event->key() == Qt::Key_Enter
             || event->key() == Qt::Key_Tab) {
        if (!m_searchResult.isEmpty()) {
            int row = m_alternativeList->currentRow();
                if (row > -1) {
                    // Filed under promotionKey(), the spelling searchOnInput()
                    // looks the entry up by -- never the raw input box text.
                    const QString query = promotionKey();
                    // DIAG only: this is the only place a promotion is written.
                    // timerActive means the row comes from the previous query's
                    // list, so the recorded item can be wrong for this text.
                    qInfo() << "LaunchyWidget::onAlternativeListKeyPressed,"
                               " set promoted item, query"
                            << query
                            << "row" << row
                            << "timer active" << m_searchTimer->isActive()
                            << "item" << m_searchResult[row].shortName
                            << m_searchResult[row].fullPath;
                    // Remember the choice for this query, Catalog promotes
                    // it back to the top the next time the query runs
                    m_history.setPromotedItem(query,
                                              m_searchResult[row].shortName,
                                              m_searchResult[row].fullPath);

                if (row > 0) {
                    m_searchResult.move(row, 0);
                }

                if (event->key() == Qt::Key_Tab) {
                    doTab();
                    processInput();
                }
                else {
                    // Load up the inputData properly before running the command
                    /* commented out until I find a fix for it breaking the history selection
                       inputData.last().setTopResult(searchResults[0]);
                       doTab();
                       inputData.parse(input->text());
                       inputData.erase(inputData.end() - 1);*/

                    //updateOutputBox();
                    keyPressEvent(event);
                }
            }
        }
    }
    else if (event->key() == Qt::Key_Delete
             && (event->modifiers() & Qt::ShiftModifier) != 0) {
        int row = m_alternativeList->currentRow();
        if (row > -1) {
            const CatItem& item = m_searchResult[row];

            // Shift+Delete also means "do not put this back for this query", so
            // the promotion recorded when the row was launched goes with it.
            // Without this the demoted row returns to the top on the next run of
            // the same query -- and for a plugin hit that promotion is the only
            // thing the demotion could affect, since the item's usage lives in
            // the plugin and is regenerated for every query.
            const QString query = promotionKey();
            if (!query.isEmpty()
                && m_history.removePromotion(query, item.fullPath)) {
                qDebug() << "LaunchyWidget::onAlternativeListKeyPressed,"
                         << "drop promotion, query" << query
                         << "item" << item.shortName;
            }

            if (item.pluginName == NAME_HISTORY) {
                // Delete selected history entry from the alternatives list.
                // row indexes m_searchResult, not m_history; the history index
                // is the one carried by the item itself.
                int historyIndex = (int)(int64_t)(item.data);
                qDebug() << "LaunchyWidget::onAlternativeListKeyPressed,"
                         << "delete history:" << item.shortName
                         << ", history index:" << historyIndex;
                m_history.removeAt(historyIndex);
                m_inputBox->clear();
                searchOnInput();
                updateAlternativeList(false);
                onAlternativeListRowChanged(m_alternativeList->currentRow());
            }
            else {
                // Demote the selected item down the alternatives list
                qDebug() << "LaunchyWidget::onAlternativeListKeyPressed,"
                         << "demote item:" << item.shortName;
                m_catalog->demoteItem(item);
                searchOnInput();
                updateOutput(false);
            }
            // Keep the focus on the list so the user can keep navigating after
            // the deletion/demotion; the other branches manage their own focus.
            m_alternativeList->setFocus();
        }
    }
    else if (event->key() == Qt::Key_Left
             || event->key() == Qt::Key_Right
             || event->text().length() > 0) {
        // Send text entry to the input control
        activateWindow();
        m_inputBox->setFocus();
        event->ignore();
        m_inputBox->processKey(event);
        keyPressEvent(event);
    }
}

void LaunchyWidget::onAlternativeListFocusOut() {
    qDebug() << "LaunchyWidget::onAlternativeListFocusOut,"
             << "is main widget activeWindow:" << isActiveWindow()
             << ", is alternative list active window:" << m_alternativeList->isActiveWindow();
    if (g_settings->value(OPTION_HIDEIFLOSTFOCUS, OPTION_HIDEIFLOSTFOCUS_DEFAULT).toBool()
        && !isActiveWindow()
        && !m_alternativeList->isActiveWindow()
        && !m_optionsOpen
        && !m_fader->isFadingOut()) {
        hideLaunchy();
    }
}

void LaunchyWidget::keyPressEvent(QKeyEvent* event) {
    if (!event || !m_alternativeList || !m_inputBox) {
        qWarning("LaunchyWidget::keyPressEvent, pointer is null");
        return;
    }

    int key = event->key();
    Qt::KeyboardModifiers mods = event->modifiers();

    qDebug() << "LaunchyWidget::keyPressEvent, key:" << key
             << "modifier:" << mods << "text:" << event->text();

    if (key == Qt::Key_Escape) {
        if (m_alternativeList->isVisible()) {
            hideAlternativeList();
        }
        else {
            hideLaunchy();
        }
    }

    else if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        doEnter();
    }

    else if (key == Qt::Key_Down || key == Qt::Key_PageDown
             || key == Qt::Key_Up || key == Qt::Key_PageUp) {
        if (m_alternativeList->isVisible() && !m_alternativeList->isActiveWindow()) {
            // Don't refactor the activateWindow outside the if,
            // it won't work properly any other way!
            if (m_alternativeList->currentRow() < 0 && m_alternativeList->count() > 0) {
                m_alternativeList->activateWindow();
                m_alternativeList->setCurrentRow(0);
            }
            else {
                m_alternativeList->activateWindow();
                qApp->sendEvent(m_alternativeList, event);
            }
        }
        else if (key == Qt::Key_Down || key == Qt::Key_PageDown
                 || (m_inputBox->text().isEmpty()
                     && (key == Qt::Key_Up || key == Qt::Key_PageUp))) {
            // do a search and show the results, selecting the first one
            searchOnInput();
            if (!m_searchResult.isEmpty()) {
                updateAlternativeList();
                showAlternativeList();
            }
        }
    }

    else if ((key == Qt::Key_Tab || key == Qt::Key_Backspace)
             && mods == Qt::ShiftModifier) {
        doBackTab();
        processInput();
    }

    else if (key == Qt::Key_Tab) {
        doTab();
        processInput();
    }

    else if (key == Qt::Key_Slash || key == Qt::Key_Backslash) {
        if (!m_inputData.isEmpty()
            && m_inputData.last().hasLabel(LABEL_FILE)
            && !m_searchResult.isEmpty()
            && m_searchResult[0].pluginName == NAME_LAUNCHY) {
            doTab();
        }
        processInput();
    }

    else if (key == Qt::Key_Insert && mods == Qt::ShiftModifier) {
        // ensure pasting text with Shift+Insert also parses input
        // longer term parsing should be done using the TextChanged event
        processInput();
    }

    else if (!event->text().isEmpty()){
        // Plain character typing: debounce so rapid input runs one search
        processInput(true);
    }

}

// remove input text back to the previous input section
void LaunchyWidget::doBackTab() {
    // The caller re-parses and searches right after this, so keep the
    // programmatic rewrite out of the textEdited fallback.
    QSignalBlocker inputSignalBlocker(m_inputBox);

    QString text = m_inputBox->text();
    int index = text.lastIndexOf(m_inputBox->separatorText());
    if (index >= 0) {
        text.truncate(index+3);
        m_inputBox->selectAll();
        m_inputBox->insert(text);
    }
    else if (text.lastIndexOf(QDir::separator()) >= 0) {
        text.truncate(text.lastIndexOf(QDir::separator())+1);
        m_inputBox->selectAll();
        m_inputBox->insert(text);
    }
    else if (text.lastIndexOf(QChar(' ')) >= 0) {
        text.truncate(text.lastIndexOf(QChar(' '))+1);
        m_inputBox->selectAll();
        m_inputBox->insert(text);
    }
    else {
        m_inputBox->clear();
    }
}

void LaunchyWidget::doTab() {
    // Completion rewrites the input box and m_inputData itself, and the caller
    // runs processInput() straight after, so keep this rewrite out of the
    // textEdited fallback.
    QSignalBlocker inputSignalBlocker(m_inputBox);

    if (!m_inputData.isEmpty() && !m_searchResult.isEmpty()) {
        qDebug() << "LaunchyWidget::doTab, get path";

        // A history entry stands for a whole command line, not for an item:
        // CommandHistory::search() keeps the full "key <sep> previous query"
        // string in the item shortName. Tabbing on one would paste the previous
        // query back in front of the new one and append a second separator
        // ("gg <sep> cats <sep> dogs"), so complete from a real match instead.
        int bestIndex = -1;
        for (int i = 0; i < m_searchResult.count(); ++i) {
            if (m_searchResult[i].pluginName != NAME_HISTORY) {
                bestIndex = i;
                break;
            }
        }

        if (bestIndex < 0) {
            // Only history matched, keep what the user typed rather than
            // expanding it into a stale command line
            qDebug() << "LaunchyWidget::doTab, no non-history match, keep typed text";
            m_inputBox->selectAll();
            m_inputBox->insert(m_inputData.toString() + m_inputBox->separatorText());
            return;
        }

        const CatItem& bestMatch = m_searchResult[bestIndex];

        // If it's an incomplete file or directory, complete it
        QFileInfo info(bestMatch.fullPath);

        if (m_inputData.last().hasLabel(LABEL_FILE) || info.isDir()) {
            QString path;
            if (info.isSymLink()) {
                path = info.symLinkTarget();
            }
            else {
                path = bestMatch.fullPath;
            }

            if (info.isDir() && !path.endsWith(QDir::separator())) {
                path += QDir::separator();
            }

            m_inputData.last().setLabel(LABEL_FILE);
            m_inputBox->selectAll();
            m_inputBox->insert(m_inputData.toString(true) + QDir::toNativeSeparators(path));
        }
        else {
            m_inputData.last().setTopResult(bestMatch);
            m_inputData.last().setText(bestMatch.shortName);
            m_inputBox->selectAll();
            m_inputBox->insert(m_inputData.toString() + m_inputBox->separatorText());
        }
    }
}

void LaunchyWidget::doEnter() {
    // DIAG only: whether Enter had to flush a pending debounce, and what the
    // results list it is about to launch against looks like. Run with -debug.
    qInfo() << "LaunchyWidget::doEnter, timer active" << m_searchTimer->isActive()
            << "results" << m_searchResult.count()
            << "segments" << m_inputData.count()
            << "input text" << m_inputBox->text();

    // if a debounced search is still pending (user typed fast then hit Enter),
    // run it now so we launch against the final query, not a stale one.
    // doSearch() -> searchOnInput() drops the pending timer on its own.
    if (m_searchTimer->isActive()) {
        doSearch();
    }

    hideAlternativeList();

    if ((!m_inputData.isEmpty() && !m_searchResult.isEmpty())
        || m_inputData.count() > 1) {
        launchItem();
        hideLaunchy();
    }
    else {
        qDebug("LaunchyWidget::doEnter, Nothing to launch");
    }
}

void LaunchyWidget::setSearchText(const QString& text) {
    m_searchText = text;
    m_alternativeList->setSearchText(text);
}

void LaunchyWidget::processInput(bool debounce) {
    qDebug() << "LaunchyWidget::processInput, inputbox text:" << m_inputBox->text();

    m_inputData.parse(m_inputBox->text());

    if (debounce) {
        // defer the search until typing pauses. Refresh the query text
        // now so highlight/decorate use the latest input; the catalog scan
        // itself only runs when the debounce timer fires (final query).
        QString searchText = m_inputData.isEmpty()
            ? QString() : m_inputData.last().getText();
        setSearchText(searchText);
        m_searchTimer->start();
        return;
    }

    // Immediate request: searchOnInput() drops any pending debounced run, so
    // the deferred pass cannot land afterwards and overwrite these results.
    doSearch();
}

// Immediate full search + UI refresh. Shared by explicit single actions and by
// the debounce timer once typing pauses.
void LaunchyWidget::doSearch() {
    searchOnInput();
    updateOutput();

    // If there is no input text, ensure that the alternatives list is hidden
    // otherwise, show it after the user defined delay if it's not currently visible
    if (m_inputBox->text().isEmpty()) {
        hideAlternativeList();
    }
    else if (!m_searchResult.isEmpty() && !m_alternativeList->isVisible()) {
        startDropTimer();
    }
}

QString LaunchyWidget::promotionKey() const {
    return m_inputData.isEmpty() ? QString()
                                 : m_inputData.last().getText().toLower();
}

void LaunchyWidget::searchOnInput() {
    // Searching now supersedes any pending debounced run, so the deferred pass
    // cannot land afterwards and overwrite the results built here. This is the
    // single choke point: every caller that produces results synchronously
    // (key handling, catalog rebuild, demote, ...) goes through it.
    if (m_searchTimer->isActive()) {
        m_searchTimer->stop();
    }

    QString searchText = m_inputData.isEmpty() ? "" : m_inputData.last().getText();
    QString searchTextLower = searchText.toLower();
    // Decoration is case-insensitive on its own (it folds both sides), so the
    // match text keeps the user's original casing.
    setSearchText(searchText);
    m_searchResult.clear();

    // DIAG only: the input the search actually ran on, and how many segments
    // reached the plugins. Run with -debug.
    qInfo() << "LaunchyWidget::searchOnInput, input text" << m_inputBox->text()
            << "segments" << m_inputData.count()
            << "search text" << searchText;

    if ((!m_inputData.isEmpty() && m_inputData.first().hasLabel(LABEL_HISTORY))
        || m_inputBox->text().isEmpty()) {
        // Add history items exclusively and unsorted so they remain in most recently used order
        qDebug() << "LaunchyWidget::searchOnInput, get all history items";
        // DIAG only: a run that takes this branch never asks a plugin, so a
        // missing calculator answer is explained right here. Run with -debug.
        qInfo() << "LaunchyWidget::searchOnInput, history-only branch, input empty"
                << m_inputBox->text().isEmpty()
                << "segments" << m_inputData.count()
                << "first history label"
                << (!m_inputData.isEmpty() && m_inputData.first().hasLabel(LABEL_HISTORY));
        m_history.getAllItem(m_searchResult);
    }
    else {
        // Search the catalog for matching items
        if (m_inputData.count() == 1) {
            qDebug() << "LaunchyWidget::searchOnInput, searching catalog for" << searchText;
            m_catalog->searchCatalogs(searchTextLower, m_searchResult);

            qDebug() << "LaunchyWidget::searchOnInput, searching history for" << searchText;
            m_history.search(searchTextLower, m_searchResult);
        }

        // Give plugins a chance to add their own dynamic matches
        // why getLabels first then getResults, why not getResult straightforward
        PluginRegistry& pluginRegistry = PluginRegistry::instance();
        pluginRegistry.getLabels(&m_inputData);
        pluginRegistry.getResults(&m_inputData, &m_searchResult);

        // Promotion needs exactly one fact from the store this widget owns:
        // which item this exact query picked last time. Hand it over as a
        // callable -- nothing keeps a pointer back into the store.
        const PromotionLookup promote =
            [this](const QString& query, QString& shortName, QString& fullPath) {
                return m_history.promotedItem(query, shortName, fullPath);
            };
        // One pass orders the merged list: the command this exact query ran
        // last time first, everything else by match and usage. Promotion is a
        // key of the comparator, not a step after the sort, so no later re-sort
        // can drop it -- and the catalog knows nothing about history.
        std::sort(m_searchResult.begin(), m_searchResult.end(),
                  CatItemCompareWithPromotion(searchTextLower, promote));

        // Finally, if the search text looks like a file or directory name,
        // add any file or directory matches
        if (FileSearch::looksLikePath(searchText)) {
            FileSearch::search(searchText, m_searchResult, m_inputData);
        }

        // DIAG only: the answer's fate. Promotion is the one lookup that can
        // outrank usage, and the first rows show whether the calculator item is
        // present but sorted below, or missing entirely. Run with -debug.
        QString promotedShortName;
        QString promotedFullPath;
        const bool promoted = m_history.promotedItem(searchTextLower,
                                                     promotedShortName,
                                                     promotedFullPath);
        qInfo() << "LaunchyWidget::searchOnInput, results" << m_searchResult.count()
                << "promoted" << promoted
                << promotedShortName << promotedFullPath;
        for (int i = 0; i < m_searchResult.count() && i < 3; ++i) {
            const CatItem& item = m_searchResult[i];
            qInfo() << "LaunchyWidget::searchOnInput, result" << i << item.shortName << item.fullPath
                    << item.pluginName << "usage" << item.usage;
        }

        if (!m_searchResult.isEmpty()) {
            m_inputData.last().setTopResult(m_searchResult[0]);

            // The command is launched from the best match of the first segment,
            // but while there is more than one segment nothing ever fills that
            // one in: parse() recreates a segment from scratch as soon as its
            // text stops matching what is on screen, which drops the match that
            // was picked up when the segment was typed on its own. Seed it from
            // the same result so a hand edited or pasted command still launches.
            if (m_inputData.count() > 1
                && m_inputData.first().getTopResult().fullPath.isEmpty()) {
                m_inputData.first().setTopResult(m_searchResult[0]);
            }
        }
    }
}

// If there are current results, update the output text and icon
void LaunchyWidget::updateOutput(bool resetAlternativesSelection) {
    if (!m_searchResult.isEmpty()
        && (m_inputData.count() > 1 || !m_inputBox->text().isEmpty())) {

        updateOutputItem(m_searchResult[0]);

        // Only update the alternatives list if it is visible
        if (m_alternativeList->isVisible()) {
            updateAlternativeList(resetAlternativesSelection);
        }
    }
    else {
        // No results to show, clear the output UI and hide the alternatives list
        m_outputBox->clear();
        m_outputIcon->clear();
        m_outputItem = CatItem();
        hideAlternativeList();
    }
}

void LaunchyWidget::updateOutputItem(const CatItem& item) {
    // qDebug() << "Setting output text to" << searchResults[0].shortName;
    QString outputText = Catalog::decorateText(item.shortName, m_searchText, true);

#ifdef _DEBUG
    outputText += QString(" (%1 launches)").arg(item.usage);
#endif

    qDebug() << "LaunchyWidget::updateOutputItem, setting output box text:"
             << outputText << ", usage: " << item.usage;
    m_outputBox->setText(outputText);

    if (m_outputItem != item) {
        m_outputIcon->clear();
        m_iconExtractor.processIcon(item, true);
    }

    m_outputItem = item;
}

void LaunchyWidget::startDropTimer() {
    int delay = g_settings->value(OPTION_AUTOSUGGESTDELAY, OPTION_AUTOSUGGESTDELAY_DEFAULT).toInt();
    if (delay > 0) {
        m_dropTimer->start(delay);
        qDebug() << "LaunchyWidget::startDropTimer, timer start, delay =" << delay;
    }
    else {
        dropTimeout();
    }
}

void LaunchyWidget::retranslateUi() {
    m_actShow->setText(tr("Show Launchy"));
    m_actReloadSkin->setText(tr("Reload skin"));
    m_actRebuild->setText(tr("Rebuild catalog"));
    m_actOptions->setText(tr("Options"));
    m_actCheckUpdate->setText(tr("Check for updates"));
    m_actRestart->setText(tr("Restart"));
    m_actExit->setText(tr("Exit"));

    m_optionButton->setToolTip(tr("Options"));
    m_closeButton->setToolTip(tr("Close"));

    m_trayIcon->setToolTip(tr("Launchy %1\npress %2 to activate")
                           .arg(LAUNCHY_VERSION_STRING)
                           .arg(m_pHotKey->shortcut().toString()));
}

void LaunchyWidget::updateOutputSize() {
    int nIconSize = qMax(m_outputIcon->width(), m_outputIcon->height());
    qDebug() << "LaunchyWidget::updateOutputSize, output icon size:" << nIconSize;
    m_iconExtractor.setPreferredIconSize(nIconSize);
    m_alternativeList->setIconSize(nIconSize);
}

void LaunchyWidget::dropTimeout() {
    qDebug("LaunchyWidget::dropTimeout, function entry");

    // Don't do anything if Launchy has been hidden since the timer was started
    if (isVisible() && m_searchResult.count() > 0) {
        updateAlternativeList();
        showAlternativeList();
    }
}

void LaunchyWidget::iconExtracted(const QString& pluginName, const QString& path, const QIcon& icon) {

    if (path == m_outputItem.fullPath) {
        m_outputIcon->setPixmap(icon.pixmap(m_outputIcon->size()));
    }

    for (int i = 0; i < m_alternativeList->count(); ++i)
    {
        QListWidgetItem* item = m_alternativeList->item(i);
        if (item && item->data(Qt::UserRole).toString() == path)
        {
            item->setIcon(icon);
            item->setData(ROLE_ICON, icon);

            QRect rect = m_alternativeList->visualItemRect(item);
            repaint(rect);
        }
    }
}

void LaunchyWidget::catalogProgressUpdated(int progress) {
    // The catalog builder reports progress 0 whenever a new scan starts, so
    // start the "working" animation here; catalogBuilt() stops it again.
    if (progress == 0) {
        m_workingAnimation->Start();
    }
}

void LaunchyWidget::catalogBuilt() {
    qDebug() << "LaunchyWidget::catalogBuilt, catalog built, updating search results";

    // Any completed rebuild satisfies the daily target, whichever trigger ran
    // it. Recorded on completion, not on request: a build that never finishes
    // stays "due" and is retried on the next tick instead of counting.
    g_settings->setValue(OPTION_LASTREBUILD,
                         QDateTime::currentDateTime().toString(Qt::ISODate));

    m_workingAnimation->Stop();

    // Now do a search using the updated catalog. searchOnInput() drops any
    // pending debounced run and updateOutput() refreshes the UI right after, so
    // the refresh is complete either way; doSearch() is deliberately not used
    // here because its auto-suggest tail would reopen the alternatives list
    // after every catalog rebuild.
    searchOnInput();
    updateOutput();
}

void LaunchyWidget::setSkin(const QString& name) {
    if (isVisible()) {
        hideLaunchy(true);
        applySkin(name);
        showLaunchy(false);
    }
    else {
        applySkin(name);
    }
}

void LaunchyWidget::updateVersion(int oldVersion) {
    if (oldVersion < 249) {
        g_settings->setValue(OPTION_SKIN, OPTION_SKIN_DEFAULT);
    }

    if (oldVersion != LAUNCHY_VERSION) {
        g_settings->setValue(OPTION_VERSION, LAUNCHY_VERSION);
    }
}

QScreen* LaunchyWidget::screenAtIndex(int index) const {
    // screenAt() returns nullptr when the point is not covered by any screen
    // (monitor unplugged, saved position outside the current layout, ...), so
    // this helper never hands out an unvalidated pointer: the last resort is
    // the primary screen, which may still be nullptr if the app has no screen.

    // index -1 means "follow the cursor". screenAt() is
    // allowed to return nullptr here, so it must be validated before use.
    if (index < 0) {
        QScreen* screen = QGuiApplication::screenAt(QCursor::pos());
        if (screen) {
            return screen;
        }
    }

    const QList<QScreen*> listScreen = QApplication::screens();
    if (index >= 0 && index < listScreen.size()) {
        return listScreen.at(index);
    }

    if (!listScreen.isEmpty()) {
        return listScreen.first();
    }

    return QGuiApplication::primaryScreen();
}

QScreen* LaunchyWidget::screenAtPoint(const QPoint& globalPos) const {
    if (QScreen* screen = QGuiApplication::screenAt(globalPos)) {
        return screen;
    }
    return QGuiApplication::primaryScreen();
}

void LaunchyWidget::loadPosition(const QPoint& pos) {
    qDebug() << "LaunchyWidget::loadPosition, required pos:" << pos;

    // move to selected screen
    int nScreenIndex = g_settings->value(OPTION_SCREEN_INDEX, OPTION_SCREEN_INDEX_DEFAULT).toInt();
    qDebug() << "LaunchyWidget::loadPosition, required screen:" << nScreenIndex;

    QScreen* screen = screenAtIndex(nScreenIndex);
    if (!screen) {
        qWarning() << "LaunchyWidget::loadPosition, no screen available, keeping position:" << pos;
        return;
    }

    qDebug() << "LaunchyWidget::loadPosition, required screen:" << screen->name();

    QRect rectScreen = screen->availableGeometry();
    qDebug() << "LaunchyWidget::loadPosition, required screen:" << rectScreen;

    QRect rectWidget = geometry();
    qDebug() << "LaunchyWidget::loadPosition, widget:" << rectWidget;

    // The configured screen index can keep pointing at a monitor that is no
    // longer able to hold the window: unplugged, switched off, or simply no
    // longer the first entry of QApplication::screens() after the display
    // layout changed. Centering the window on that stale geometry is what
    // drops it into a corner - or off the edge - of the display it is really
    // shown on.

    const QPoint posCenter = pos + QPoint(rectWidget.width() / 2, rectWidget.height() / 2);
    qDebug() << "LaunchyWidget::loadPosition, widget center:" << posCenter;

    bool resetPos = false;

    if (nScreenIndex >= 0
        && !rectScreen.contains(posCenter)) {

        qDebug() << "LaunchyWidget::loadPosition, saved pos" << pos
            << "is not on screen" << nScreenIndex << screen->name() << rectScreen;
        
        resetPos = true;
    }

    QPoint posTarget(pos);

    int centerOption = g_settings->value(OPTION_ALWAYSCENTER, OPTION_ALWAYSCENTER_DEFAULT).toInt();
    if (centerOption & 1 || resetPos) {
        posTarget.setX(rectScreen.center().x() - rectWidget.width() / 2);
    }
    if (centerOption & 2 || resetPos) {
        posTarget.setY(rectScreen.center().y() - rectWidget.height() / 2);
    }

    // See if the new position is within the screen dimensions, if not pull it inside
    posTarget.setX(qBound(rectScreen.left(), posTarget.x(),
                          rectScreen.right() + 1 - rectWidget.width()));
    posTarget.setY(qBound(rectScreen.top(), posTarget.y(),
                          rectScreen.bottom() + 1 - rectWidget.height()));

    qDebug() << "LaunchyWidget::loadPosition, target pos:" << posTarget;

    move(posTarget);
}

void LaunchyWidget::savePosition() {
    g_settings->setValue(OPTION_POS, pos());
}

void LaunchyWidget::saveSettings() {
    qDebug() << "LaunchyWidget::saveSettings";
    savePosition();
    g_settings->sync();
    m_catalog->save(SettingsManager::instance().catalogFilename());
    m_history.save(SettingsManager::instance().historyFilename());
}

void LaunchyWidget::startRebuildTimer() {
    int time = g_settings->value(OPTION_REBUILDTIMER, OPTION_REBUILDTIMER_DEFAULT).toInt();
    if (time > 0) {
        m_rebuildTimer->start(time * 60000);
    }
    else {
        m_rebuildTimer->stop();
    }
}

void LaunchyWidget::startDailyRebuildTimer() {
    // A schedule that is off must not wake the process once a minute. The
    // options dialog calls this again when it is accepted, so switching the
    // schedule on there starts polling immediately instead of on next start.
    if (g_settings->value(OPTION_REBUILDSCHEDULE, OPTION_REBUILDSCHEDULE_DEFAULT).toBool()) {
        qDebug() << "LaunchyWidget::startDailyRebuildTimer, polling, target"
                 << g_settings->value(OPTION_REBUILDSCHEDULE_TIME,
                                      OPTION_REBUILDSCHEDULE_TIME_DEFAULT).toString();
        m_dailyRebuildTimer->start(CATALOG_REBUILD_SCHEDULE_POLL_MS);
    }
    else {
        qDebug() << "LaunchyWidget::startDailyRebuildTimer, schedule disabled";
        m_dailyRebuildTimer->stop();
        // Switching the schedule off cancels whatever it owes; leaving the debt
        // behind would rebuild the catalog after the feature was turned off.
        m_dailyRebuildOwed = QDateTime();
    }
}

void LaunchyWidget::showTrayIcon() {
    m_trayIcon->show();
}

void LaunchyWidget::hideTrayIcon() {
    m_trayIcon->hide();
}

void LaunchyWidget::trayNotify(const QString& infoMsg, const QUrl& url) {
    m_notifyUrl = url;
    m_trayIcon->showMessage(tr("Launchy"), infoMsg,
                            QIcon(":/resources/launchy128.png"));
}

void LaunchyWidget::trayMessageClicked() {
    if (!m_notifyUrl.isValid() || m_notifyUrl.isEmpty()) {
        return;
    }
    qDebug() << "LaunchyWidget::trayMessageClicked, open url:" << m_notifyUrl;
    QDesktopServices::openUrl(m_notifyUrl);
    m_notifyUrl.clear();
}

void LaunchyWidget::onHotkey() {

    if (g_settings->value(OPTION_IGNORE_FULL_SCREEN,
                          OPTION_IGNORE_FULL_SCREEN_DEFAULT).toBool()
        && !platform().allowNotification()) {
        qDebug() << "LaunchyWidget::onHotkey, not allow notification";
        return;
    }

    bool alwaysShow = g_settings->value(OPTION_ALWAYSSHOW, OPTION_ALWAYSSHOW_DEFAULT).toBool();

    qDebug() << "LaunchyWidget::onHotkey,"
             << "always show launchy:" << alwaysShow
             << "visible:" << isVisible()
             << "fading:" << m_fader->isFadingOut()
             << "active window:" << QApplication::activeWindow();

    if (m_menuOpen || m_optionsOpen) {
        showLaunchy(true);
    }
    else if (!alwaysShow
             && isVisible()
             && !m_fader->isFadingOut()
             && QApplication::activeWindow() != nullptr) {
        qDebug() << "LaunchyWidget::onHotkey, hideLaunchy";
        hideLaunchy();
    }
    else {
        qDebug() << "LaunchyWidget::onHotkey, showLaunchy";
        showLaunchy();
    }
}

void LaunchyWidget::closeEvent(QCloseEvent* event) {
    event->ignore();
    hideLaunchy();
}

bool LaunchyWidget::setAlwaysTop(bool alwaysTop) {
    if (alwaysTop && (windowFlags() & Qt::WindowStaysOnTopHint) == 0) {
        setWindowFlags(windowFlags() | Qt::WindowStaysOnTopHint);
        m_alternativeList->setWindowFlags(windowFlags() | Qt::WindowStaysOnTopHint);
        return true;
    }
    else if (!alwaysTop && (windowFlags() & Qt::WindowStaysOnTopHint) != 0) {
        setWindowFlags(windowFlags() & ~Qt::WindowStaysOnTopHint);
        m_alternativeList->setWindowFlags(windowFlags() & ~Qt::WindowStaysOnTopHint);
        return true;
    }

    return false;
}

void LaunchyWidget::setOpaqueness(int level) {
    qDebug() << "LaunchyWidget::setOpaqueness," << level;
    double value = level / 100.0;
    setWindowOpacity(value);
    m_alternativeList->setWindowOpacity(value);
}

void LaunchyWidget::reloadSkin() {
    setSkin(m_currentSkin);
}

void LaunchyWidget::exit() {
    qInfo() << "LaunchyWidget::exit, ...";
    m_fader->stop();
    m_fader->wait();
    hideTrayIcon();
    saveSettings();
    qApp->exit();
}

void LaunchyWidget::onInputBoxFocusOut() {
    if (g_settings->value(OPTION_HIDEIFLOSTFOCUS, OPTION_HIDEIFLOSTFOCUS_DEFAULT).toBool()
        && !isActiveWindow()
        && !m_alternativeList->isActiveWindow()
        && !m_optionsOpen
        && !m_fader->isFadingOut()) {
        hideLaunchy();
    }
}

void LaunchyWidget::onInputBoxInputMethod(QInputMethodEvent* event) {
    qDebug() << "LaunchyWidget::onInputBoxInputMethod";
    QString commitStr = event->commitString();
    if (!commitStr.isEmpty()) {
        qDebug() << "LaunchyWidget::onInputBoxInputMethod, commit string:"
                 << commitStr << ", inputbox text:" << m_inputBox->text();
        processInput(true);
    }
}

void LaunchyWidget::onInputBoxTextEdited(const QString& str) {
    qDebug() << "LaunchyWidget::onInputBoxTextEdited, str:" << str;
    processInput(true);
}

void LaunchyWidget::onSecondInstance() {
    // A second launch is the user asking for the launcher, so surface the
    // window itself instead of leaving them with a balloon over a hidden
    // window. showLaunchy() is used rather than the hotkey's toggle rule: a
    // repeated launch must never hide a launcher that happens to be visible
    // already, it only has to bring it forward. When the tray icon is switched
    // off trayNotify() is a no-op, and this call is the only feedback left.
    qInfo() << "LaunchyWidget::onSecondInstance, show launchy";
    showLaunchy();
    trayNotify(tr("Launchy is already running!"));
}

void LaunchyWidget::onScreenChanged(QScreen* screen) {
    qDebug() << "LaunchyWidget::onScreenChanged, screen:"
        << (screen ? screen->name() : QString());
    // reload screen after screen is changed
    reloadSkin();
}

void LaunchyWidget::applySkin(const QString& name) {
    m_currentSkin = name;
    m_skinChanged = true;

    qDebug() << "LaunchyWidget::applySkin, name:" << name;

    QString skinPath = SettingsManager::instance().skinPath(name);
    // Use default skin if this one doesn't exist or isn't valid
    if (skinPath.isEmpty()) {
        skinPath = SettingsManager::instance().skinPath(OPTION_SKIN_DEFAULT);
        // If still no good then fail with an ugly default
        if (skinPath.isEmpty()) {
            return;
        }

        g_settings->setValue(OPTION_SKIN, OPTION_SKIN_DEFAULT);
    }

    // Set a few defaults
    m_closeButton->setGeometry(QRect());
    m_optionButton->setGeometry(QRect());
    m_inputBox->setAlignment(Qt::AlignLeft);
    m_outputBox->setAlignment(Qt::AlignCenter);
    m_alternativeList->resetGeometry();

    QFile fileStyle(skinPath + "style.qss");
    fileStyle.open(QFile::ReadOnly);
    QString strStyleSheet(fileStyle.readAll());
    // transform stylesheet for external resources
    strStyleSheet.replace("url(", "url("+skinPath);
    qApp->setStyleSheet(strStyleSheet);

    bool validFrame = false;
    QPixmap frame;
    if (platform().supportsAlphaBorder()) {
        if (frame.load(skinPath + "frame.png")) {
            validFrame = true;
        }
        else if (frame.load(skinPath + "background.png")) {
            QBitmap border;
            if (border.load(skinPath + "mask.png")) {
                frame.setMask(border);
            }
            if (border.load(skinPath + "alpha.png")) {
                QPainter surface(&frame);
                surface.drawPixmap(0, 0, border);
            }
            validFrame = true;
        }
    }

    if (!validFrame) {
        // Set the background image
        if (frame.load(skinPath + "background_nc.png")) {
            validFrame = true;

            // Set the background mask
            QBitmap mask;
            if (mask.load(skinPath + "mask_nc.png")) {
                // For some reason, w/ compiz setmask won't work
                // for rectangular areas. This is due to compiz and
                // XShapeCombineMask
                setMask(mask);
            }
        }
    }

    if (QFile::exists(skinPath + "spinner.gif")) {
        m_workingAnimation->LoadAnimation(skinPath + "spinner.gif");
    }

    if (validFrame) {
        m_frameGraphic.swap(frame);
        resize(m_frameGraphic.size());
    }
    else {
        m_frameGraphic.fill(Qt::transparent);
    }

    // output size may change when skin change
    updateOutputSize();

    // separator may change when skin change
    InputDataList::setSeparator(m_inputBox->separatorText());
}

void LaunchyWidget::mousePressEvent(QMouseEvent* event) {

    if (event->buttons() == Qt::LeftButton
        && (!g_settings->value(OPTION_DRAGMODE, OPTION_DRAGMODE_DEFAULT).toBool()
            || (event->modifiers() & Qt::ShiftModifier))) {

        m_dragging = true;
        m_dragStartPos = event->pos();
        m_dragStartGlobalPos = event->globalPos();

        qDebug() << "LaunchyWidget::mousePressEvent, drag begin, global pos:"
            << m_dragStartGlobalPos << "pos:" << m_dragStartPos;
    }

    hideAlternativeList();
    activateWindow();
    m_inputBox->setFocus();
}

void LaunchyWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_dragging && event->buttons() == Qt::LeftButton) {

        hideAlternativeList();

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        QPoint posTarget = event->globalPos() - m_dragStartPos;
#else
        QPoint posTarget = event->globalPosition().toPoint() - m_dragStartPos;
#endif

        move(posTarget);

        m_inputBox->setFocus();
    }
}

void LaunchyWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (m_dragging == false) {
        return;
    }

    m_dragging = false;

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QPoint posTarget = event->globalPos();
#else
    QPoint posTarget = event->globalPosition().toPoint();
#endif

    qDebug() << "LaunchyWidget::mouseReleaseEvent, drag end, global pos:" << posTarget;

    hideAlternativeList();
    m_inputBox->setFocus();

    int prevScreenIndex = -1;
    int currScreenIndex = -1;

    QList<QScreen*> listScreens = qApp->screens();
    for (int i = 0; i < listScreens.size(); ++i) {
        QScreen* screen = listScreens.at(i);

        qDebug() << "LaunchyWidget::mouseReleaseEvent, screen:" << i
            << " geometry:" << screen->geometry();

        if (prevScreenIndex == -1 && screen->geometry().contains(m_dragStartGlobalPos)) {
            prevScreenIndex = i;
        }

        if (currScreenIndex == -1 && screen->geometry().contains(posTarget)) {
            currScreenIndex = i;
        }

        if (prevScreenIndex >= 0 && currScreenIndex >= 0) {
            qDebug() << "LaunchyWidget::mouseReleaseEvent, prev screen:" << prevScreenIndex
                << "curr screen:" << currScreenIndex;

            int screenIndex = g_settings->value(OPTION_SCREEN_INDEX, OPTION_SCREEN_INDEX_DEFAULT).toInt();
            if (screenIndex != -1) {
                g_settings->setValue(OPTION_SCREEN_INDEX, currScreenIndex);
            }

            if (prevScreenIndex != currScreenIndex) {
                reloadSkin();
            }

            break;
        }
    }
}

void LaunchyWidget::contextMenuEvent(QContextMenuEvent* event) {
    qDebug() << "LaunchyWidget::contextMenuEvent, global pos:"
        << event->globalPos() << "pos:" << event->pos();

    QMenu menu(this);
    menu.addAction(m_actRebuild);
    menu.addAction(m_actReloadSkin);
    menu.addAction(m_actOptions);
    menu.addSeparator();
    menu.addAction(m_actExit);
    m_menuOpen = true;
    menu.exec(event->globalPos());
    m_menuOpen = false;
}

void LaunchyWidget::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        // retranslate ui form (single inheritance approach)
        retranslateUi();
    }

    // call base class implementation
    QWidget::changeEvent(event);
}

void LaunchyWidget::focusLaunchy() {
    activateWindow();
    raise();
}

void LaunchyWidget::trayIconActivated(QSystemTrayIcon::ActivationReason reason) {
    switch (reason) {
    case QSystemTrayIcon::Trigger:
        showLaunchy();
        break;
    case QSystemTrayIcon::Unknown:
    case QSystemTrayIcon::Context:
    case QSystemTrayIcon::DoubleClick:
    case QSystemTrayIcon::MiddleClick:
        break;
    default:
        break;
    }
}

void LaunchyWidget::scheduledBuildCatalog() {
    // Only scheduled rebuilds are gated by the idle condition, manual
    // requests (F5, tray menu, options dialog, startup rescan) call
    // buildCatalog() directly and always rebuild immediately
    const int idleSeconds = platform().systemIdleSeconds();
    if (idleSeconds < 0 || idleSeconds >= CATALOG_REBUILD_SYSTEM_IDLE_SECONDS) {
        // system has been idle long enough, or the platform can not
        // report idle time, rebuild the catalog now
        buildCatalog();
        return;
    }

    // the system is still in use, check again in one minute
    qDebug() << "LaunchyWidget::scheduledBuildCatalog, system idle for"
             << idleSeconds << "seconds, rebuild catalog postponed";
    m_rebuildTimer->start(CATALOG_REBUILD_SYSTEM_IDLE_SECONDS * 1000);
}

void LaunchyWidget::dailyRebuildTick() {
    // Both keys are read on every tick: the options dialog can change them
    // while this timer runs, and 2 QSettings reads a minute is nothing. The
    // last-build time is read from the settings too -- g_settings keeps it in
    // memory, so a rebuild recorded two seconds ago is already visible here.
    const QDateTime now = QDateTime::currentDateTime();
    const QTime target = launchy::parseRebuildTime(
        g_settings->value(OPTION_REBUILDSCHEDULE_TIME,
                          OPTION_REBUILDSCHEDULE_TIME_DEFAULT).toString());
    const QDateTime lastBuild = QDateTime::fromString(
        g_settings->value(OPTION_LASTREBUILD,
                          OPTION_LASTREBUILD_DEFAULT).toString(),
        Qt::ISODate);

    // Arm the debt, but only in the tick that lands on the target: a start
    // after the time has passed, or a machine that wakes up hours later, is not
    // a reason to rebuild. The catalog is rebuilt on every start anyway.
    if (launchy::dailyRebuildDue(now, target, lastBuild)) {
        m_dailyRebuildOwed = launchy::dailyRebuildTarget(now.date(), target);
    }

    // A debt never survives its day: at midnight the target of the new day is a
    // different moment, and carrying yesterday's over would be the catch-up
    // this schedule deliberately does not do.
    if (m_dailyRebuildOwed.isValid() && m_dailyRebuildOwed.date() != now.date()) {
        qDebug() << "LaunchyWidget::dailyRebuildTick, day changed, dropping the rebuild owed for"
                 << m_dailyRebuildOwed.toString("HH:mm");
        m_dailyRebuildOwed = QDateTime();
    }

    // Any rebuild that completed after the target settles the debt, whichever
    // trigger ran it: F5, the tray, the interval timer, the startup rebuild.
    if (m_dailyRebuildOwed.isValid() && lastBuild.isValid() && lastBuild >= m_dailyRebuildOwed) {
        m_dailyRebuildOwed = QDateTime();
    }

    if (!m_dailyRebuildOwed.isValid()) {
        return;
    }

    // A rebuild already in flight will record its own completion time, so
    // there is nothing to add here; CatalogBuilder would drop a second
    // request anyway, and asking again would only reset the interval timer.
    if (m_catalogBuilder.isRunning()) {
        return;
    }

    // Same rule as the interval timer: a rebuild costs CPU, so it waits until
    // the user has been away for ten minutes. A platform that cannot report
    // idle time answers -1 and is treated as idle, which is what makes the
    // schedule fire on time on Linux.
    //
    // A veto here postpones, it does not cancel: the debt survives and the next
    // tick asks again, so a rebuild due at 04:00 that found the user typing
    // happens at the first idle minute after that.
    const int idleSeconds = launchy::platform().systemIdleSeconds();
    if (idleSeconds >= 0 && idleSeconds < CATALOG_REBUILD_SYSTEM_IDLE_SECONDS) {
        qDebug() << "LaunchyWidget::dailyRebuildTick, system idle for" << idleSeconds
                 << "seconds, rebuild owed for" << m_dailyRebuildOwed.toString("HH:mm")
                 << "postponed";
        return;
    }

    qDebug() << "LaunchyWidget::dailyRebuildTick, rebuilding the catalog scheduled for"
             << m_dailyRebuildOwed.toString("HH:mm");
    buildCatalog();
}

void LaunchyWidget::buildCatalog() {
    m_rebuildTimer->stop();

    // Ask the worker thread to rebuild the catalog; requests received
    // while a rebuild is running are ignored by the builder. The platform
    // hooks are adapted here, at the only place in the application that
    // knows the platform seam, so core never has to include Platform.h.
    CatalogBuilderContext ctx;
    ctx.expandEnvironmentVars = [](const QString& s) {
        return launchy::platform().expandEnvironmentVars(s);
    };
    ctx.alterItem = [](CatItem* item) {
        launchy::platform().alterItem(item);
    };
    m_catalogBuilder.requestBuild(m_catalog, ctx);

    startRebuildTimer();
}

void LaunchyWidget::showOptionDialog() {
    if (!m_optionsOpen) {
        showLaunchy(true);

        // move to selected screen center
        int nScreenIndex = g_settings->value(OPTION_SCREEN_INDEX, OPTION_SCREEN_INDEX_DEFAULT).toInt();
        // screenAt() returns nullptr when the cursor is not over any screen
        // (monitor unplugged, dialog anchored outside, ...), validated by screenAtIndex().
        QScreen* screen = screenAtIndex(nScreenIndex);
        if (!screen) {
            qWarning() << "LaunchyWidget::showOptionDialog, no screen available, aborting";
            return;
        }

        m_optionsOpen = true;

        if (!m_optionDialog) {
            m_optionDialog = new OptionDialog(&m_catalogBuilder, m_catalog,
                                              nullptr);
            // The dialog writes the schedule settings on accept; re-arming here
            // keeps the timer state in the widget that owns it, instead of
            // having the dialog reach back for g_mainWidget.
            connect(m_optionDialog, &QDialog::accepted,
                    this, &LaunchyWidget::startDailyRebuildTimer);
        }

        QRect rectScreen = screen->geometry();
        QRect rectDialog = m_optionDialog->geometry();

        qDebug() << "LaunchyWidget::showOptionDialog, screen:" << rectScreen
            << "dialog:" << rectDialog;

        // dialog target position
        QPoint posTarget;
        posTarget.setX(rectScreen.x() + rectScreen.width() / 2 - rectDialog.width() / 2);
        posTarget.setY(rectScreen.y() + rectScreen.height() / 2 - rectDialog.height() / 2);

        m_optionDialog->move(posTarget);

        m_optionDialog->exec();

        delete m_optionDialog;
        m_optionDialog = nullptr;

        activateWindow();
        m_inputBox->setFocus();
        m_inputBox->selectAll();
        m_optionsOpen = false;
    }
}

void LaunchyWidget::setFadeLevel(double level) {
    level = qMin(level, 1.0);
    level = qMax(level, 0.0);
    setWindowOpacity(level);
    m_alternativeList->setWindowOpacity(level);
    if (level <= 0.001) {
        hide();
    }
    else if (!isVisible()) {
        show();
        raise();
        activateWindow();
        m_inputBox->setFocus();
        m_inputBox->selectAll();
    }
}

void LaunchyWidget::showLaunchy(bool noFade) {

    // DIAG only: showing never re-runs the search, so whatever is printed here
    // is also what the user sees until the next keystroke. Run with -debug.
    qInfo() << "LaunchyWidget::showLaunchy, input text" << m_inputBox->text()
            << "results" << m_searchResult.count()
            << "timer active" << m_searchTimer->isActive(); 

    hideAlternativeList();

    loadPosition(pos());

    m_fader->fadeIn(noFade
                    || g_settings->value(OPTION_ALWAYSSHOW, OPTION_ALWAYSSHOW_DEFAULT).toBool());

    focusLaunchy();

    m_inputBox->selectAll();
    m_inputBox->setFocus();

    // Let the plugins know
    PluginRegistry::instance().showLaunchy();
}

void LaunchyWidget::hideLaunchy(bool noFade) {
    if (!isVisible() || isHidden()) {
        return;
    }

    // DIAG only: hiding drops the pending debounce, so a timer that is still
    // active here is a search the user will never see. Run with -debug.
    qInfo() << "LaunchyWidget::hideLaunchy, input text" << m_inputBox->text()
            << "results" << m_searchResult.count()
            << "timer active" << m_searchTimer->isActive();

    savePosition();
    hideAlternativeList();
    if (g_settings->value(OPTION_ALWAYSSHOW, OPTION_ALWAYSSHOW_DEFAULT).toBool()) {
        return;
    }

    // The widget is going away, so a deferred search would only run against a
    // UI that is already fading out. Drop the pending debounce instead of
    // leaving it to fire on a hidden window; no refresh is needed because the
    // widget is not being looked at any more.
    m_searchTimer->stop();

    if (isVisible()) {
        m_fader->fadeOut(noFade);
    }

    // let the plugins know
    PluginRegistry::instance().hideLaunchy();
}

int LaunchyWidget::getHotkey() const {
    int hotkey = g_settings->value(OPTION_HOTKEY, -1).toInt();
    if (hotkey == -1) {
        hotkey = g_settings->value(OPTION_HOTKEYMOD, OPTION_HOTKEYMOD_DEFAULT).toInt()
            | g_settings->value(OPTION_HOTKEYKEY, OPTION_HOTKEYKEY_DEFAULT).toInt();
    }
    return hotkey;
}

void LaunchyWidget::createActions() {
    m_actShow = new QAction(tr("Show Launchy"), this);
    connect(m_actShow, &QAction::triggered, this, &LaunchyWidget::showLaunchy);

    m_actReloadSkin = new QAction(tr("Reload skin"), this);
    m_actReloadSkin->setShortcut(QKeySequence(Qt::Key_F5 | Qt::SHIFT));
    connect(m_actReloadSkin, &QAction::triggered, this, &LaunchyWidget::reloadSkin);
    addAction(m_actReloadSkin);

    m_actRebuild = new QAction(tr("Rebuild catalog"), this);
    m_actRebuild->setShortcut(QKeySequence(Qt::Key_F5));
    connect(m_actRebuild, &QAction::triggered, this, &LaunchyWidget::buildCatalog);
    addAction(m_actRebuild);

    m_actOptions = new QAction(tr("Options"), this);
    m_actOptions->setShortcut(QKeySequence(Qt::Key_Comma | Qt::CTRL));
    connect(m_actOptions, &QAction::triggered, this, &LaunchyWidget::showOptionDialog);
    addAction(m_actOptions);

    m_actCheckUpdate = new QAction(tr("Check for updates"), this);
    connect(m_actCheckUpdate, &QAction::triggered, []() {
        UpdateChecker::instance().manualCheck();
    });

    m_actRestart = new QAction(tr("Relaunch"), this);
    connect(m_actRestart, &QAction::triggered, [=]() {
        qInfo() << "Performing application relaunch...";
        // restart:
        //qApp->closeAllWindows();
        hideTrayIcon();
        qApp->exit(EXIT_CODE_RESTART);
        qInfo() << "Finish application relaunch...";
    });

    m_actExit = new QAction(tr("Exit"), this);
    connect(m_actExit, &QAction::triggered,
            this, &LaunchyWidget::exit, Qt::QueuedConnection);
}

} // namespace launchy
