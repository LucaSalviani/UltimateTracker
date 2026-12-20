#include "ui/MainWindow.h"
#include "ui/RoutineDialog.h"

#include <cmath>
#include "core/DayClock.h"
#include "core/Format.h"
#include "core/Stats.h"
#include "ui/ActivitiesWidget.h"
#include "ui/Fade.h"
#include "ui/FolderMenu.h"
#include "ui/GoalPanel.h"
#include "ui/MoodBar.h"
#include "ui/NotePad.h"
#include "ui/MiniPlayer.h"
#include "ui/DevMode.h"
#include "ui/Greeting.h"
#include "ui/Tour.h"
#include "ui/FocusGuard.h"
#include "ui/DetailCard.h"
#include "ui/Celebration.h"
#include "ui/SystemIntegration.h"
#include "core/Goals.h"
#include "core/StartGoal.h"
#include "core/AppUsage.h"
#include "ui/AppTracker.h"
#include "ui/AppUsageDialog.h"
#include "core/Milestones.h"
#include "core/Sync.h"
#include "core/Live.h"
#include "core/Insights.h"
#include "core/Kinds.h"
#include "ui/SyncDialog.h"
#include "ui/LiveStats.h"
#include "ui/TimerDeck.h"
#include "ui/Icons.h"
#include "ui/SettingsDialog.h"
#include "ui/Sounds.h"
#include "ui/StatsWidget.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QCloseEvent>
#include <QElapsedTimer>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QTimeEdit>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>
#include <QFile>
#include <QHBoxLayout>
#include <QStyle>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QActionGroup>
#include <QMessageBox>
#include <QMouseEvent>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QSpinBox>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

// ---------------------------------------------------------------------------
// Detalles específicos de Windows 11: esquinas redondeadas y sombra en la
// ventana sin marco, "siempre visible" sin recrear la ventana y traer al frente.
// ---------------------------------------------------------------------------
// Ajustes › Cronómetro → reproductor
static TimerDeck::AdjustOptions deckAdjustFrom(Database* db)
{
    TimerDeck::AdjustOptions o;
    o.wheel = db->setting("timer_wheel", 1).toBool();
    o.wheelStep = db->setting("timer_wheel_step", 1).toInt();
    o.type = db->setting("timer_type", 1).toBool();
    o.buttons = db->setting("timer_buttons", 0).toBool();
    o.stepSmall = db->setting("timer_step_small", 1).toInt();
    o.stepBig = db->setting("timer_step_big", 5).toInt();
    return o;
}

namespace win {
void applyChrome(QWidget* w)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(w->winId());
    const DWORD round = 2;     // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &round, sizeof(round));
    const BOOL dark = theme::current().light ? FALSE : TRUE;
    DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
    const MARGINS shadow = {1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &shadow);
#else
    Q_UNUSED(w);
#endif
}

// Pantalla completa de verdad: sin esquinas redondeadas ni el marco de 1 px de
// la sombra (si no, se ve una línea del fondo en los bordes).
void setFullscreenChrome(QWidget* w, bool on)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(w->winId());
    const DWORD corner = on ? 1 /*DWMWCP_DONOTROUND*/ : 2 /*DWMWCP_ROUND*/;
    DwmSetWindowAttribute(hwnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &corner, sizeof(corner));
    const MARGINS m = on ? MARGINS{0, 0, 0, 0} : MARGINS{1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &m);
#else
    Q_UNUSED(w);
    Q_UNUSED(on);
#endif
}

// La ventana no tiene marco, así que hay que pedirle a Windows explícitamente
// que la deje minimizar y restaurar desde la barra de tareas.
void enableMinimize(QWidget* w)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(w->winId());
    const LONG_PTR style = GetWindowLongPtr(hwnd, GWL_STYLE);
    SetWindowLongPtr(hwnd, GWL_STYLE, style | WS_MINIMIZEBOX | WS_SYSMENU);
#else
    Q_UNUSED(w);
#endif
}

void setTopmost(QWidget* w, bool on)
{
#ifdef Q_OS_WIN
    SetWindowPos(reinterpret_cast<HWND>(w->winId()), on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#else
    const bool visible = w->isVisible();
    w->setWindowFlag(Qt::WindowStaysOnTopHint, on);
    if (visible) w->show();
#endif
}

void forceForeground(QWidget* w, bool keepTopmost, bool takeFocus = true)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(w->winId());
    if (!takeFocus) {   // Mejoras 5.0: se muestra adelante pero sin quitarle el teclado a lo que estés usando
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);
        if (!keepTopmost)
            SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);
        return;
    }
    // Truco clásico: subirla a "topmost" un instante para que Windows la muestre
    // aunque otra app tenga el foco, y después devolverla a la normalidad.
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    if (!keepTopmost)
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd);
#else
    Q_UNUSED(keepTopmost);
    w->raise();
    if (takeFocus) w->activateWindow();
#endif
}
} // namespace win

namespace {
QToolButton* iconButton(QWidget* parent, icons::Id id, const QString& tip)
{
    auto* b = new QToolButton(parent);
    b->setIcon(icons::get(id));
    b->setIconSize(QSize(18, 18));
    b->setToolTip(tip);
    b->setFocusPolicy(Qt::NoFocus);
    b->setAutoRaise(true);
    return b;
}

QPushButton* textButton(QWidget* parent, const QString& text, const char* role = nullptr)
{
    auto* b = new QPushButton(text, parent);
    b->setFocusPolicy(Qt::NoFocus);
    b->setCursor(Qt::PointingHandCursor);
    if (role) b->setProperty("role", role);
    return b;
}

QToolButton* roundButton(QWidget* parent, icons::Id id, const QString& tip)
{
    auto* b = new QToolButton(parent);
    b->setIcon(icons::get(id, QColor(0x14, 0x14, 0x14)));
    b->setIconSize(QSize(20, 20));
    b->setFixedSize(40, 40);
    b->setToolTip(tip);
    b->setFocusPolicy(Qt::NoFocus);
    b->setCursor(Qt::PointingHandCursor);
    b->setProperty("role", "play");
    return b;
}

QLabel* dimLabel(QWidget* parent, const QString& text = {})
{
    auto* l = new QLabel(text, parent);
    l->setProperty("dim", true);
    return l;
}

enum Page { PageGrid = 0, PageStats = 1, PageActivities = 2 };

constexpr int kResizeMargin = 6;   // píxeles del borde que sirven para redimensionar

// Tamaño elegido en Ajustes: chica = los tamaños de siempre, mediana +15 %, grande +35 %.
double g_sizeScale = 1.15;

double scaleFor(const QString& preset)
{
    if (preset == QLatin1String("small")) return 1.0;
    if (preset == QLatin1String("large")) return 1.35;
    return 1.15;
}

QSize defaultSize(const QString& key)
{
    // Día: del tamaño de la calculadora pero apaisada.
    QSize s(700, 400);
    if (key == "week")       s = {1180, 640};
    if (key == "month")      s = {1340, 900};
    if (key == "stats")      s = {1034, 704};
    if (key == "activities") s = {594, 560};
    return s * g_sizeScale;
}
} // namespace

// ===========================================================================
MainWindow::MainWindow(Database* db, QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint)
    , m_db(db)
{
    setObjectName("Root");
    setWindowTitle(QStringLiteral("UltimateTracker"));
    setWindowIcon(icons::get(icons::Id::AppLogo));
    setAttribute(Qt::WA_StyledBackground);
    setAttribute(Qt::WA_AlwaysShowToolTips);   // tooltips aunque la ventana no tenga foco
    setMinimumSize(380, 240);

    // M20: en modo desarrollador el reloj se puede acelerar o adelantar.
    m_session = new SessionController(m_db, devmode::active() ? devmode::clock() : SessionController::Clock{}, true, this);
    m_session->recoverAfterRestart();
    m_sounds = new Sounds(this);
    m_sounds->setLogFile(QDir(QFileInfo(m_db->handle().databaseName()).absolutePath()).filePath(QStringLiteral("sonidos.log")));
    applySoundSettings();
    m_today = dayclock::today();
    m_jokers = m_db->setting("jokers_per_week", 2).toInt();
    m_resizable = m_db->setting("resizable", 1).toBool();
    m_numericDate = m_db->setting("date_format", "numeric").toString() == QLatin1String("numeric");
    m_sessionDay = dayclock::today();

    m_session->setWorkSec(m_db->setting("work_min", 25).toInt() * 60);
    m_session->setBreakSec(m_db->setting("break_min", 10).toInt() * 60);
    reloadFolders();
    qint64 lastFolder = m_db->setting("last_folder", 0).toLongLong();
    if (!m_tree.contains(lastFolder) && !m_tree.children(0).isEmpty()) lastFolder = m_tree.children(0).first();
    m_session->setFolderId(lastFolder);

    // ---- Página de grilla
    auto* gridPage = new QWidget(this);
    m_grid = new GridWidget(gridPage);
    // Ajuste viejo "proportional" (sí/no) → modo de tamaño.
    if (m_db->setting("size_mode").toString().isEmpty())
        m_db->setSetting("size_mode", m_db->setting("proportional", 0).toBool() ? 2 : 0);
    applyGroupStyle();
    m_grid->setBaseScale(m_db->setting("tile_size", 100).toInt() / 100.0);
    m_toast = new QLabel(gridPage);
    m_toast->setProperty("role", "toast");
    m_toast->setAlignment(Qt::AlignCenter);
    m_toast->setTextFormat(Qt::RichText);
    m_toast->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    m_toast->setCursor(Qt::ArrowCursor);
    // M40: en Estadísticas y Actividades la columna de la grilla no se ve; ahí el
    // aviso flota abajo al centro (si no, "Deshacer" o "Exportado" no aparecían).
    m_floatToast = new QLabel(this);
    m_floatToast->setProperty("role", "toast");
    m_floatToast->setAlignment(Qt::AlignCenter);
    m_floatToast->setTextFormat(Qt::RichText);
    m_floatToast->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    m_floatToast->setCursor(Qt::ArrowCursor);
    for (QLabel* t : {m_toast, m_floatToast}) {
        connect(t, &QLabel::linkActivated, this, [this] {
            auto fn = std::move(m_toastAction);
            m_toastAction = nullptr;
            m_toast->hide();
            m_floatToast->hide();
            if (fn) fn();
        });
        t->hide();
    }
    m_toastTimer.setSingleShot(true);
    connect(&m_toastTimer, &QTimer::timeout, m_toast, &QLabel::hide);
    connect(&m_toastTimer, &QTimer::timeout, m_floatToast, &QLabel::hide);
    connect(&m_toastTimer, &QTimer::timeout, this, [this] { m_toastShowing = false; m_toastAction = nullptr; showNextToast(); });

    m_liveStats = new LiveStats(gridPage);
    // Mejoras 6.0: tres vistas: «Esta actividad» (solo lo de la actividad), «Todo el día · por actividad»
    // (todo, separado por actividad) y «Todo el día · junto» (todo, sin separar).
    {
        const QString ls = m_db->setting("live_scope", "day").toString();
        m_liveActivityScope = ls == QLatin1String("activity");
        m_liveFlat = ls == QLatin1String("flat");
        applyGroupStyle();
    }
    connect(m_liveStats, &LiveStats::scopeToggled, this, [this] {
        if (m_liveActivityScope) { m_liveActivityScope = false; m_liveFlat = false; }
        else if (!m_liveFlat) m_liveFlat = true;
        else { m_liveFlat = false; m_liveActivityScope = true; }
        m_db->setSetting("live_scope", m_liveActivityScope ? "activity" : (m_liveFlat ? "flat" : "day"));
        applyGroupStyle();
        reloadGrid();
    });

    // Columna izquierda: grilla + stats en vivo. Derecha: el reproductor.
    auto* left = new QVBoxLayout;
    left->setContentsMargins(0, 0, 0, 0);
    left->setSpacing(6);
    left->addWidget(m_grid, 1);
    left->addWidget(m_toast);
    left->addWidget(m_liveStats);

    auto* body = new QHBoxLayout;
    body->setContentsMargins(10, 4, 10, 10);
    body->setSpacing(10);
    body->addLayout(left, 1);
    body->addWidget(buildDeck());

    auto* gridLay = new QVBoxLayout(gridPage);
    gridLay->setContentsMargins(0, 0, 0, 0);
    gridLay->setSpacing(0);
    gridLay->addWidget(buildDateBand());
    gridLay->addLayout(body, 1);

    // ---- Páginas superpuestas
    m_stats = new StatsWidget(m_db, this);
    m_stats->setJokersPerWeek(m_jokers);
    connect(m_stats, &StatsWidget::backRequested, this, [this] { showOverlay(Overlay::None); });
    connect(m_stats, &StatsWidget::dayRequested, this, [this](const QDate& day) {
        showOverlay(Overlay::None);
        m_grid->setAnchor(day);
        setZoom(GridWidget::Zoom::Day);
    });
    connect(m_stats, &StatsWidget::message, this, &MainWindow::toast);
    connect(m_stats, &StatsWidget::collectionBoxClosed, this, [this] { m_sounds->playBox(); });

    m_activities = new ActivitiesWidget(m_db, this);
    connect(m_activities, &ActivitiesWidget::backRequested, this, [this] { showOverlay(Overlay::None); });
    connect(m_activities, &ActivitiesWidget::activitiesChanged, this, &MainWindow::reloadFolders);
    connect(m_activities, &ActivitiesWidget::undoable, this, [this](const QString& text, std::function<void()> undo) {
        toastAction(text, QStringLiteral("Deshacer"), std::move(undo));
    });

    m_pages = new QStackedWidget(this);
    m_pages->insertWidget(PageGrid, gridPage);
    m_pages->insertWidget(PageStats, m_stats);
    m_pages->insertWidget(PageActivities, m_activities);
    // El tamaño de la ventana lo manejamos nosotros según la vista; que una
    // página más grande no imponga su mínimo en la vista día.
    for (QWidget* w : {gridPage, static_cast<QWidget*>(m_stats), static_cast<QWidget*>(m_activities)})
        w->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

    auto* root = new QVBoxLayout(this);
    m_rootLayout = root;
    root->setContentsMargins(1, 1, 1, 1);
    root->setSpacing(0);
    m_titleBar = buildTitleBar();
    root->addWidget(m_titleBar);
    root->addWidget(m_pages, 1);

    m_edgeTab = new EdgeTab();
    connect(m_edgeTab, &EdgeTab::activated, this, &MainWindow::undock);
    buildTray();
    reloadFolders();   // ahora que existen la grilla y el menú de actividades
    applySizeMode(GridWidget::SizeMode(m_db->setting("size_mode", 0).toInt()), false);
    preloadFromGoal();

    // ---- Señales del motor
    connect(m_session, &SessionController::stateChanged, this, &MainWindow::onStateChanged);
    connect(m_session, &SessionController::ticked, this, &MainWindow::onTick);
    connect(m_session, &SessionController::pomodoroStarted, this, [this] {
        reloadGrid();
    });
    connect(m_session, &SessionController::pomodoroSaved, this, &MainWindow::reloadGrid);
    // M13: sin "¿En qué trabajaste?" en el reproductor; la nota queda en el click derecho.
    m_deck->setNoteEnabled(false);
    connect(m_session, &SessionController::pomodoroSaved, this, &MainWindow::checkGoalReached);
    connect(m_session, &SessionController::pomodoroSaved, this, [this](qint64 id) {
        const auto p = id > 0 ? m_db->pomodoro(id) : std::nullopt;
        if (p && p->status != PomoStatus::Running && p->status != PomoStatus::Parked) checkShortTermMilestones();
    });
    connect(m_session, &SessionController::pomodoroSaved, this, &MainWindow::preloadFromGoal);
    connect(m_session, &SessionController::pomodoroSaved, this, [this](qint64 id) {
        // pomodoroSaved llega antes que pomodoroCompleted: se decide en la vuelta siguiente
        // si terminó por tiempo (hay festejo grande → demora) o a mano.
        if (id <= 0) return;
        QTimer::singleShot(0, this, [this, id] {
            const bool byTime = m_lastCompletedId == id && m_db->setting("celebrations", 1).toBool();
            m_grid->markCompleted(id, byTime ? 2400 : 150);
        });
    });
    connect(m_session, &SessionController::pomodoroChanged, this, [this] {
        rebuildFolderMenu();
        reloadGrid();
    });
    connect(m_session, &SessionController::studyRecorded, this, &MainWindow::onStudyRecorded);
    connect(m_session, &SessionController::pomodoroCompleted, this, [this](qint64 id) {
        m_sounds->playChime();
        notifyWindows(QStringLiteral("Terminó el pomodoro"), QStringLiteral("Tomate un recreo o seguí con otro."));
        bringToFront(false);
        m_lastCompletedId = id;   // M18: el cuadradito espera a que termine el festejo grande
        // M8: animación de logro
        const auto p = m_db->pomodoro(id);
        if (!p) return;
        const qint64 total = m_tree.rollUp(m_db->studyByFolder()).value(p->folderId);
        celebrate(int(Celebration::Kind::Pomodoro),
                  QStringLiteral("Pomodoro %1 completo").arg(todayCount(), 2, 10, QChar('0')),
                  fmt::duration(qMax(p->studiedSec, p->plannedSec)),
                  QStringLiteral("%1 · %2 en total").arg(m_tree.path(p->folderId), fmt::duration(int(total))));
    });
    connect(m_session, &SessionController::breakFinished, this, [this] {
        m_sounds->startAlarm();
        notifyWindows(QStringLiteral("Terminó el recreo"), QStringLiteral("A seguir: dale play al próximo pomodoro."));
        bringToFront(false);
    });

    connect(m_grid, &GridWidget::goalClicked, this, &MainWindow::openGoalPanel);
    connect(m_grid, &GridWidget::dayMenuRequested, this, [this](const QDate& d, const QPoint& p) { showDayMenu(d, p); });
    connect(m_grid, &GridWidget::routineClicked, this, [this](qint64 id, const QDate& d) { editRoutineEvent(id, d); });
    connect(m_grid, &GridWidget::routineMenuRequested, this, [this](qint64 id, const QDate& d, const QPoint& gp) {
        QMenu menu(this);
        menu.addAction(QStringLiteral("Editar…"), this, [this, id, d] { editRoutineEvent(id, d); });
        menu.addAction(QStringLiteral("Agregar otro este día…"), this, [this, d] { editRoutineEvent(0, d); });
        menu.exec(gp);
    });
    connect(m_grid, &GridWidget::ghostMenuRequested, this, [this](const QDate& d, int m, qint64 f, const QPoint& p) { showDayMenu(d, p, m, f); });
    connect(m_grid, &GridWidget::dayActivated, this, [this](const QDate& d) {
        m_grid->setAnchor(d);
        setZoom(GridWidget::Zoom::Day);
    });
    connect(m_grid, &GridWidget::pomodoroMenuRequested, this, &MainWindow::showPomodoroMenu);
    connect(m_grid, &GridWidget::selectionMenuRequested, this, &MainWindow::showSelectionMenu);
    connect(m_grid, &GridWidget::selectionChanged, this, [this](int n) {
        if (n == 2 && !m_db->setting("tip/selection").toBool()) {   // la primera vez, cómo seguir
            m_db->setSetting("tip/selection", 1);
            toast(QStringLiteral("Elegiste varios: click derecho sobre uno › Mover a actividad"));
        }
    });

    // ---- Atajos
    auto* leave = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Q")), this);
    connect(leave, &QShortcut::activated, this, &MainWindow::leaveSession);
    auto* space = new QShortcut(QKeySequence(Qt::Key_Space), this);
    connect(space, &QShortcut::activated, this, [this] { if (!keyGuarded()) togglePlay(); });
    auto* zoomOut = new QShortcut(QKeySequence::ZoomOut, this);
    connect(zoomOut, &QShortcut::activated, this, [this] { setZoom(GridWidget::Zoom(qMin(2, int(m_grid->zoom()) + 1))); });
    auto* zoomIn = new QShortcut(QKeySequence::ZoomIn, this);
    connect(zoomIn, &QShortcut::activated, this, [this] { setZoom(GridWidget::Zoom(qMax(0, int(m_grid->zoom()) - 1))); });

    // ---- Redimensión desde los bordes
    m_saveSizeTimer.setSingleShot(true);
    m_saveSizeTimer.setInterval(500);
    connect(&m_saveSizeTimer, &QTimer::timeout, this, [this] {
        m_db->setSetting("size/" + viewKey(), QStringLiteral("%1,%2").arg(width()).arg(height()));
    });
    qApp->installEventFilter(this);

    // ---- Cambio de día con la app abierta
    auto* midnight = new QTimer(this);
    midnight->setInterval(30 * 1000);
    connect(midnight, &QTimer::timeout, this, &MainWindow::checkDayRollover);
    // M15: "Seguir a Windows": si cambiás el modo de Windows, la app lo sigue.
    // M31: solo en ese modo y nunca con Ajustes abierto (pisaba la vista previa: el tema
    // elegido "se ponía y se salía").
    connect(midnight, &QTimer::timeout, this, [this] {
        if (m_settingsOpen || m_db->setting("theme_mode").toString() != QLatin1String("system")) return;
        const QString key = SettingsDialog::themeKey(m_db);
        if (key != theme::current().key) {
            theme::apply(key);
            if (!isFullScreen()) win::applyChrome(this);
        }
    });
    midnight->start();

    // ---- M9: atajo global, inicio con Windows y copia de seguridad diaria
    // B2-4: al desbloquear o despertar la PC (con la app abierta), saludo si es el primer uso del día.
    m_wake = new WakeWatcher(this);
    m_wakeDebounce = new QTimer(this);
    m_wakeDebounce->setSingleShot(true);
    m_wakeDebounce->setInterval(4000);   // despertar + desbloquear llegan juntos: uno solo
    connect(m_wake, &WakeWatcher::woke, this, [this](const QString& why) {
        logStart(QStringLiteral("aviso: %1%2").arg(why, m_wake->locked() ? QStringLiteral(" (sesión bloqueada)") : QString()));
        m_wakeDebounce->start();
    });
    connect(m_wakeDebounce, &QTimer::timeout, this, &MainWindow::onWake);
    // Mejoras 3.0: los avisos de Windows llegan a la ventana aunque nunca se haya
    // mostrado (app abierta en la bandeja desde el inicio).
    m_wake->attach(quintptr(winId()));
    // Celu-4: sincronización con el celu (cada minuto, al terminar un pomodoro y al abrir).
    // En el modo de pruebas no: es una copia de los datos.
    if (!devmode::active()) {
        m_sync = new SyncClient(m_db, this);
        connect(m_sync, &SyncClient::applied, this, [this] {
            reloadFolders();
            reloadGrid();
            if (m_overlay == Overlay::Stats) m_stats->refresh();
            if (m_overlay == Overlay::Activities) m_activities->refresh();
        });
        connect(m_sync, &SyncClient::changed, this, [this] {
            if (m_sync->signedIn()) m_sync->setAutoSync(true, 60000); else m_sync->setAutoSync(false);
        });
        connect(m_session, &SessionController::pomodoroSaved, this, [this] { QTimer::singleShot(1500, m_sync, &SyncClient::syncNow); });
        if (m_sync->signedIn()) QTimer::singleShot(3000, this, [this] { m_sync->setAutoSync(true, 60000); });
        // En vivo: el mismo reloj en la PC y el celu. Se pregunta cada 3 s con la
        // ventana a la vista y cada 10 s en la bandeja.
        m_live = new LiveLink(m_db, m_session, m_sync, QStringLiteral("la PC"), {}, this);
        connect(m_live, &LiveLink::changed, this, [this] {
            const bool mirror = m_live->mirroring();
            if (mirror && !m_wasMirroring) toast(QStringLiteral("En vivo: el reloj lo está manejando %1").arg(m_live->remoteLabel()));
            m_wasMirroring = mirror;
            refreshDeck();
            reloadGrid();
        });
        auto livePace = [this] { m_live->setPollInterval(m_sync->signedIn() ? (isVisible() && !isMinimized() ? 3000 : 10000) : 0); };
        auto* paceTimer = new QTimer(this);
        connect(paceTimer, &QTimer::timeout, this, livePace);
        paceTimer->start(2000);
        QTimer::singleShot(1500, this, [this, livePace] { livePace(); m_live->pollNow(); });
    }
    m_hotkey = new GlobalHotkey(this);
    connect(m_hotkey, &GlobalHotkey::activated, this, [this] {
        togglePlay();
        const auto st = m_session->state();
        const QString msg = st == SessionController::State::Running ? QStringLiteral("▶ Pomodoro en marcha")
                          : st == SessionController::State::Paused  ? QStringLiteral("⏸ En pausa")
                                                                    : QString();
        if (!msg.isEmpty() && m_tray && !isActiveWindow())
            m_tray->showMessage(QStringLiteral("UltimateTracker"), msg, QSystemTrayIcon::NoIcon, 1500);
    });
    applySystemSettings();
    applyTrackerSettings();
    QTimer::singleShot(8000, this, &MainWindow::runDailyBackup);
    if (m_db->setting("mini_open", 0).toBool()) QTimer::singleShot(300, this, &MainWindow::toggleMini);

    // ---- Pantalla completa: F11 alterna, Esc sale
    auto* f11 = new QShortcut(QKeySequence(Qt::Key_F11), this);
    connect(f11, &QShortcut::activated, this, &MainWindow::toggleFullScreen);
    auto* esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(esc, &QShortcut::activated, this, [this] {
        if (auto cards = findChildren<DetailCard*>(); std::any_of(cards.begin(), cards.end(), [](DetailCard* c) { return c->isVisible(); })) {
            for (DetailCard* c : cards) c->closeCard();   // Mejoras 3.0: la mini ventana de detalle
        }
        else if (m_grid->hasSelection()) m_grid->clearSelection();
        else if (m_goalPanel && m_goalPanel->isVisible()) closeGoalPanel();
        else if (m_overlay != Overlay::None) showOverlay(Overlay::None);   // M37
        else if (isFullScreen()) toggleFullScreen();
    });
    auto* mKey = new QShortcut(QKeySequence(Qt::Key_M), this);
    connect(mKey, &QShortcut::activated, this, [this] { if (!keyGuarded()) toggleMini(); });
    // M37: más atajos
    auto key = [this](const QKeySequence& seq, auto fn) {
        const bool single = seq.count() == 1 && !(seq[0].keyboardModifiers());
        connect(new QShortcut(seq, this), &QShortcut::activated, this, [this, single, fn] {
            if (single && keyGuarded()) return;   // Mejoras 5.0: ver bringToFront(false)
            fn();
        });
    };
    key(QKeySequence(Qt::Key_Left), [this] {
        if (m_overlay == Overlay::Stats) m_stats->step(-1); else if (m_overlay == Overlay::None) navigate(-1);
    });
    key(QKeySequence(Qt::Key_Right), [this] {
        if (m_overlay == Overlay::Stats) m_stats->step(+1); else if (m_overlay == Overlay::None) navigate(+1);
    });
    key(QKeySequence(Qt::Key_T), [this] {
        if (m_overlay == Overlay::Stats) { m_stats->resetToToday(); m_stats->refresh(); }
        else { showOverlay(Overlay::None); goToday(); }
    });
    key(QKeySequence(Qt::Key_N), [this] {
        // El que corre (o está en pausa) o, si no, el último que terminó hoy.
        if (const auto cur = m_session->currentPomodoro()) { editNote(cur->id); return; }
        if (!m_todayPomos.isEmpty()) { editNote(m_todayPomos.last().id); return; }
        toast(QStringLiteral("Hoy todavía no hay pomodoros para anotar"));
    });
    key(QKeySequence(Qt::Key_L), [this] { toggleLibreta(); });
    key(QKeySequence(Qt::Key_D), [this] { toggleDiary(); });
    key(QKeySequence(Qt::Key_S), [this] { showOverlay(m_overlay == Overlay::Stats ? Overlay::None : Overlay::Stats); });
    key(QKeySequence(Qt::Key_A), [this] { showOverlay(m_overlay == Overlay::Activities ? Overlay::None : Overlay::Activities); });
    key(QKeySequence(QStringLiteral("Ctrl+,")), [this] { openSettings(); });
    key(QKeySequence(QStringLiteral("?")), [this] { showShortcuts(); });
    key(QKeySequence(QStringLiteral("Shift+?")), [this] { showShortcuts(); });
    key(QKeySequence(Qt::Key_F1), [this] { showShortcuts(); });
    key(QKeySequence::Undo, [this] {
        // Ctrl+Z = el "Deshacer" del aviso que está a la vista.
        QLabel* t = m_floatToast->isVisible() ? m_floatToast : m_toast;
        if (t->isVisible() && m_toastAction && t->text().contains(QStringLiteral(">Deshacer<")))
            emit t->linkActivated(QStringLiteral("act"));
        else
            toast(QStringLiteral("Nada para deshacer"));
    });
    auto* gKey = new QShortcut(QKeySequence(Qt::Key_G), this);
    connect(gKey, &QShortcut::activated, this, [this] {
        if (m_goalPanel && m_goalPanel->isVisible()) closeGoalPanel(); else openGoalPanel(m_grid->anchor());
    });

    // ---- Estado inicial: siempre abre en el día de hoy
    resize(viewSize("day"));
    const QPoint savedPos = m_db->setting("window_pos").toPoint();
    if (!savedPos.isNull() && QGuiApplication::screenAt(savedPos + QPoint(40, 40)))
        move(savedPos);
    m_grid->setAnchor(m_today);
    m_grid->setToday(m_today);
    setZoom(GridWidget::Zoom::Day);
    onStateChanged(m_session->state());
}

MainWindow::~MainWindow()
{
    qApp->removeEventFilter(this);
    if (m_cursorOverridden) QApplication::restoreOverrideCursor();
    // M34: con el reinicio "por dentro" puede haber otra ventana después: no dejar huérfanos.
    delete m_edgeTab;
    if (m_mini) m_mini->deleteLater();
}

// ===========================================================================
// Construcción
// ===========================================================================
QWidget* MainWindow::buildTitleBar()
{
    auto* bar = new QWidget(this);
    bar->setObjectName("TitleBar");
    bar->setFixedHeight(36);

    // Click derecho en la barra: volver al tamaño original.
    bar->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(bar, &QWidget::customContextMenuRequested, this, [this, bar](const QPoint& pos) {
        QMenu menu(this);
        menu.addAction(QStringLiteral("Restablecer tamaño de esta vista"), this, [this] { resetViewSize(false); });
        menu.addAction(QStringLiteral("Restablecer tamaño de todas las vistas"), this, [this] { resetViewSize(true); });
        menu.exec(bar->mapToGlobal(pos));
    });

    auto* logo = new QLabel(bar);
    logo->setPixmap(icons::get(icons::Id::AppLogo).pixmap(16, 16));
    auto* name = dimLabel(bar, devmode::active() ? QStringLiteral("UltimateTracker · PRUEBAS")
                                                 : QStringLiteral("UltimateTracker"));
    if (devmode::active()) name->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(theme::pomoAccent.name()));

    // M16: el botón va ciclando entre los modos de tamaño habilitados en Ajustes.
    m_btnProportional = iconButton(bar, icons::Id::Proportional, QString());
    m_btnProportional->setCheckable(true);
    connect(m_btnProportional, &QToolButton::clicked, this, [this] {
        const int mask = m_db->setting("size_modes", 7).toInt();
        int mode = int(m_grid->sizeMode());
        for (int i = 0; i < 3; ++i) {
            mode = (mode + 1) % 3;
            if (mask & (1 << mode)) break;
        }
        applySizeMode(GridWidget::SizeMode(mode), true);
    });

    m_btnZoomIn = iconButton(bar, icons::Id::ZoomIn, QStringLiteral("Acercar: mes → semana → día (Ctrl +)"));
    m_btnZoomOut = iconButton(bar, icons::Id::ZoomOut, QStringLiteral("Alejar: día → semana → mes (Ctrl −)"));
    connect(m_btnZoomOut, &QToolButton::clicked, this, [this] { setZoom(GridWidget::Zoom(qMin(2, int(m_grid->zoom()) + 1))); });
    // Mejoras 6.0: desde Estadísticas o Actividades, «acercar» vuelve a la vista principal.
    connect(m_btnZoomIn, &QToolButton::clicked, this, [this] {
        if (m_overlay != Overlay::None) { showOverlay(Overlay::None); return; }
        setZoom(GridWidget::Zoom(qMax(0, int(m_grid->zoom()) - 1)));
    });

    auto* goalBtn = iconButton(bar, icons::Id::Goal, QStringLiteral("Objetivo del día (G)"));
    goalBtn->setObjectName("TbGoal");
    connect(goalBtn, &QToolButton::clicked, this, [this] {
        if (m_goalPanel && m_goalPanel->isVisible()) closeGoalPanel();
        else openGoalPanel(m_grid->zoom() == GridWidget::Zoom::Day ? m_grid->anchor() : m_today);
    });

    // Anotador del día y libreta, sin pasar por el objetivo: un click abre el anotador; el menú (⋯) tiene los dos.
    auto* bookBtn = iconButton(bar, icons::Id::Notebook, QStringLiteral("Anotador del día (D) · Libreta (L)"));
    bookBtn->setObjectName("TbNotes");
    connect(bookBtn, &QToolButton::clicked, this, [this] { toggleDiary(); });

    auto* stats = iconButton(bar, icons::Id::Stats, QStringLiteral("Estadísticas"));
    stats->setObjectName("TbStats");
    connect(stats, &QToolButton::clicked, this, [this] {
        showOverlay(m_overlay == Overlay::Stats ? Overlay::None : Overlay::Stats);
    });

    auto* menuBtn = iconButton(bar, icons::Id::Menu, QStringLiteral("Más: ajustes, fijar, borde, pantalla completa, salir"));
    menuBtn->setObjectName("TbMenu");
    auto* menu = new QMenu(menuBtn);
    // Mejoras 7.0: el contenido del menú se arma más abajo (necesita los botones de fijar / borde / pantalla completa).
    connect(menuBtn, &QToolButton::clicked, this, [menuBtn, menu] {
        menu->popup(menuBtn->mapToGlobal(QPoint(0, menuBtn->height())));
    });

    m_btnFull = iconButton(bar, icons::Id::FullScreen, QStringLiteral("Pantalla completa (F11 · Esc para salir)"));
    connect(m_btnFull, &QToolButton::clicked, this, &MainWindow::toggleFullScreen);

    m_btnPin = iconButton(bar, icons::Id::Pin, QStringLiteral("Siempre visible (por encima de las demás ventanas)"));
    m_btnPin->setCheckable(true);
    connect(m_btnPin, &QToolButton::toggled, this, &MainWindow::togglePin);

    auto* dock = iconButton(bar, icons::Id::Dock,
                            QStringLiteral("Esconder en el borde (también: soltar la ventana contra un borde)"));
    connect(dock, &QToolButton::clicked, this, &MainWindow::dockToNearestEdge);

    // M32: barra más liviana. Fijar, esconder en el borde y pantalla completa van al
    // menú ⋯ (siguen F11 y el arrastre contra un borde). El botón de pantalla
    // completa solo aparece mientras estás en ella, para salir.
    m_btnPin->hide();
    dock->hide();
    m_btnFull->hide();
    {   // Mejoras 7.0: menú ⋯ por secciones: ventana · vista · datos · ayuda · ajustes y salir
        auto* pinAct = new QAction(icons::get(icons::Id::Pin), QStringLiteral("Siempre visible"), menu);
        pinAct->setCheckable(true);
        connect(pinAct, &QAction::toggled, m_btnPin, &QToolButton::setChecked);
        connect(m_btnPin, &QToolButton::toggled, pinAct, &QAction::setChecked);
        auto* dockAct = new QAction(icons::get(icons::Id::Dock), QStringLiteral("Esconder en el borde"), menu);
        connect(dockAct, &QAction::triggered, this, &MainWindow::dockToNearestEdge);
        auto* fullAct = new QAction(icons::get(icons::Id::FullScreen), QStringLiteral("Pantalla completa (F11)"), menu);
        connect(fullAct, &QAction::triggered, this, &MainWindow::toggleFullScreen);
        menu->addAction(pinAct);
        menu->addAction(dockAct);
        menu->addAction(fullAct);
        menu->addAction(QStringLiteral("Mini reproductor (M)"), this, &MainWindow::toggleMini);
        menu->addSeparator();

        auto* sizeMenu = menu->addMenu(QStringLiteral("Tamaño de los cuadraditos"));
        connect(sizeMenu, &QMenu::aboutToShow, this, [this, sizeMenu] {
            sizeMenu->clear();
            static const char* nm[] = {"Todos iguales", "Proporcional a lo ancho", "Proporcional completo"};
            const int mask = m_db->setting("size_modes", 7).toInt();
            auto* grp = new QActionGroup(sizeMenu);
            for (int i = 0; i < 3; ++i) {
                if (!(mask & (1 << i))) continue;
                QAction* a = sizeMenu->addAction(QString::fromUtf8(nm[i]));
                a->setCheckable(true);
                a->setActionGroup(grp);
                a->setChecked(int(m_grid->sizeMode()) == i);
                connect(a, &QAction::triggered, this, [this, i] { applySizeMode(GridWidget::SizeMode(i), true); });
            }
        });
        auto* editAct = menu->addAction(QStringLiteral("Personalizar estadísticas"), this, [this] { m_stats->setEditing(!m_stats->isEditing()); });
        editAct->setCheckable(true);
        connect(menu, &QMenu::aboutToShow, this, [this, editAct] {
            editAct->setVisible(m_overlay == Overlay::Stats);
            editAct->setChecked(m_stats->isEditing());
        });
        menu->addSeparator();

        menu->addAction(QStringLiteral("Anotador del día  (D)"), this, [this] { toggleDiary(); });
        menu->addAction(QStringLiteral("Libreta  (L)"), this, [this] { toggleLibreta(); });
        menu->addAction(QStringLiteral("Arranque de mañana…"), this, [this] { editStartGoal(m_today.addDays(1), false); });
        menu->addAction(QStringLiteral("Uso de apps…"), this, [this] {
            m_appTracker->flush();
            AppUsageDialog dlg(m_db, m_today, this);
            win::applyChrome(&dlg);
            dlg.exec();
        });
        auto* exportMenu = menu->addMenu(QStringLiteral("Exportar"));
        exportMenu->addAction(QStringLiteral("Informe completo (gráficos, diario, notas y CSVs)…"), this, [this] { m_stats->exportReport(); });
        exportMenu->addSeparator();
        exportMenu->addAction(QStringLiteral("CSV de lo que estoy viendo en Estadísticas…"), this, [this] { m_stats->exportCsv(false); });
        exportMenu->addAction(QStringLiteral("CSV de todo el historial…"), this, [this] { m_stats->exportCsv(true); });
        menu->addAction(QStringLiteral("Sincronizar con el celu…"), this, [this] {
            if (!m_sync) { toast(QStringLiteral("En el modo de pruebas no se sincroniza")); return; }
            SyncDialog dlg(m_sync, this);
            win::applyChrome(&dlg);
            dlg.exec();
        });
        menu->addSeparator();

        menu->addAction(QStringLiteral("Atajos de teclado  (?)"), this, &MainWindow::showShortcuts);
        menu->addAction(QStringLiteral("Ver tutorial"), this, [this] { startTour(); });
        menu->addSeparator();
        menu->addAction(QStringLiteral("Ajustes…  (Ctrl+,)"), this, [this] { openSettings(); });
        menu->addAction(QStringLiteral("Salir"), this, &MainWindow::quitApp);
    }

    auto* minimize = iconButton(bar, icons::Id::Minimize, QStringLiteral("Minimizar"));
    connect(minimize, &QToolButton::clicked, this, &QWidget::showMinimized);

    auto* close = iconButton(bar, icons::Id::Close, QStringLiteral("Cerrar"));
    close->setProperty("role", "close");
    connect(close, &QToolButton::clicked, this, &QWidget::close);

    auto* lay = new QHBoxLayout(bar);
    lay->setContentsMargins(12, 0, 4, 0);
    lay->setSpacing(2);
    lay->addWidget(logo);
    lay->addSpacing(6);
    lay->addWidget(name);
    lay->addStretch();
    lay->addWidget(m_btnProportional);
    lay->addWidget(m_btnZoomIn);
    lay->addWidget(m_btnZoomOut);
    if (QToolButton* dev = buildDevButton(bar)) lay->addWidget(dev);
    lay->addWidget(goalBtn);
    lay->addWidget(bookBtn);
    lay->addWidget(stats);
    lay->addWidget(menuBtn);
    lay->addSpacing(6);
    lay->addWidget(m_btnFull);
    lay->addWidget(m_btnPin);
    lay->addWidget(dock);
    lay->addWidget(minimize);
    lay->addWidget(close);
    return bar;
}

QWidget* MainWindow::buildDateBand()
{
    auto* outer = new QWidget(this);
    auto* outerLay = new QVBoxLayout(outer);
    outerLay->setContentsMargins(10, 2, 10, 4);

    m_band = new QWidget(outer);
    m_band->setObjectName("DateBand");
    m_band->setAttribute(Qt::WA_StyledBackground);
    m_band->setFixedHeight(40);

    auto* prev = iconButton(m_band, icons::Id::ChevronLeft, QStringLiteral("Anterior"));
    auto* next = iconButton(m_band, icons::Id::ChevronRight, QStringLiteral("Siguiente"));
    connect(prev, &QToolButton::clicked, this, [this] { navigate(-1); });
    connect(next, &QToolButton::clicked, this, [this] { navigate(+1); });

    m_dateLabel = new QLabel(m_band);
    m_dateLabel->setProperty("role", "date");

    // M14: a la izquierda, el objetivo del día (o "Trabajo de hoy"). Click → panel del objetivo.
    m_objectiveBtn = new QPushButton(m_band);
    m_objectiveBtn->setObjectName("BandObjective");
    m_objectiveBtn->setIcon(icons::get(icons::Id::Goal, icons::Ink::Dim));
    m_objectiveBtn->setIconSize(QSize(15, 15));
    m_objectiveBtn->setCursor(Qt::PointingHandCursor);
    m_objectiveBtn->setFocusPolicy(Qt::NoFocus);
    m_objectiveBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_objectiveBtn->setToolTip(QStringLiteral("Objetivo del día (G)"));
    connect(m_objectiveBtn, &QPushButton::clicked, this, [this] {
        if (m_goalPanel && m_goalPanel->isVisible()) closeGoalPanel(); else openGoalPanel(m_grid->anchor());
    });

    m_btnToday = textButton(m_band, QStringLiteral("Hoy"), "chip");
    connect(m_btnToday, &QPushButton::clicked, this, &MainWindow::goToday);
    // Mejoras 6.0: capa de la rutina en semana y mes (se prende y se apaga).
    m_btnRoutine = textButton(m_band, QStringLiteral("Rutina"), "chip");
    m_btnRoutine->setCheckable(true);
    m_btnRoutine->setChecked(m_db->setting("routine_layer", 0).toBool());
    m_btnRoutine->setToolTip(QStringLiteral("Mostrar tu rutina (facultad, gimnasio…) en el calendario. Click derecho en un día: agregar."));
    connect(m_btnRoutine, &QPushButton::toggled, this, [this](bool on) {
        m_db->setSetting("routine_layer", on ? 1 : 0);
        reloadRoutine();
    });

    // Tarea a la izquierda, fecha a la derecha.
    auto* lay = new QHBoxLayout(m_band);
    lay->setContentsMargins(6, 0, 4, 0);
    lay->setSpacing(4);
    lay->addWidget(m_objectiveBtn, 1);
    lay->addStretch(0);
    lay->addWidget(m_btnRoutine);
    lay->addWidget(m_btnToday);
    lay->addSpacing(4);
    lay->addWidget(prev);
    lay->addWidget(m_dateLabel);
    lay->addWidget(next);

    outerLay->addWidget(m_band);
    return outer;
}

QWidget* MainWindow::buildDeck()
{
    m_deck = new TimerDeck(this);
    g_sizeScale = scaleFor(m_db->setting("window_size", "medium").toString());
    updateDeckWidth();

    m_folderMenu = new FolderMenu(this);
    connect(m_folderMenu, &FolderMenu::folderChosen, this, &MainWindow::chooseFolder);
    connect(m_folderMenu, &FolderMenu::manageRequested, this, [this] { showOverlay(Overlay::Activities); });
    m_deck->setActivityMenu(m_folderMenu);
    m_deck->setAdjustOptions(deckAdjustFrom(m_db));

    connect(m_deck, &TimerDeck::playClicked, this, [this] {
        if (m_session->state() == SessionController::State::Paused) m_session->resume();
        else m_session->start();
    });
    connect(m_deck, &TimerDeck::pauseClicked, m_session, &SessionController::pause);
    connect(m_deck, &TimerDeck::endPomodoroClicked, m_session, &SessionController::endPomodoro);
    connect(m_deck, &TimerDeck::resetPomodoroClicked, this, [this] {   // Mejoras 7.0
        QMessageBox box(this);
        box.setWindowTitle(QStringLiteral("Reiniciar pomodoro"));
        box.setText(QStringLiteral("¿Reiniciar el pomodoro?"));
        box.setInformativeText(QStringLiteral("Se descarta lo que llevabas y vuelve a empezar de cero con la misma duración y actividad."));
        auto* yes = box.addButton(QStringLiteral("Reiniciar"), QMessageBox::DestructiveRole);
        auto* no = box.addButton(QStringLiteral("Cancelar"), QMessageBox::RejectRole);
        box.setDefaultButton(no);
        box.setEscapeButton(no);
        win::applyChrome(&box);
        box.exec();
        if (box.clickedButton() == yes) m_session->restartPomodoro();
    });
    connect(m_deck, &TimerDeck::startBreakClicked, m_session, &SessionController::startBreak);
    connect(m_deck, &TimerDeck::skipBreakClicked, m_session, &SessionController::skipBreak);
    connect(m_deck, &TimerDeck::endBreakClicked, m_session, &SessionController::endBreakEarly);
    connect(m_deck, &TimerDeck::breakPauseClicked, this, [this] {
        if (m_session->breakPaused()) m_session->resumeBreak(); else m_session->pauseBreak();
    });
    connect(m_deck, &TimerDeck::silenceClicked, m_session, &SessionController::silenceAlarm);
    connect(m_deck, &TimerDeck::leaveClicked, this, &MainWindow::leaveSession);
    connect(m_deck, &TimerDeck::takeBreakClicked, m_session, &SessionController::takeBreakNow);
    // Mejoras 3.0: distracciones (Instagram, WhatsApp…) con un pomodoro corriendo
    m_guard = new FocusGuard(this);
    m_guardAlarm = new FocusAlarm;
    connect(this, &QObject::destroyed, m_guardAlarm, &QObject::deleteLater);
    m_appTracker = new AppTracker(m_db, this);
    applyTrackerSettings();
    connect(m_session, &SessionController::stateChanged, this, [this](SessionController::State s) {
        m_appTracker->setInPomodoro(s == SessionController::State::Running || s == SessionController::State::Paused);
        m_guard->setWatching(s == SessionController::State::Running && !m_session->passive());
    });
    connect(m_guard, &FocusGuard::distracted, this, [this](const QString& what) {
        if (m_session->state() != SessionController::State::Running) return;
        const bool pause = m_db->setting("guard_pause", 1).toBool();
        m_guardPaused = pause;
        if (pause) m_session->pause();
        m_sounds->startAlarm();
        QTimer::singleShot(2500, m_sounds, &Sounds::stopAlarm);
        m_guardAlarm->setSnoozeMin(qBound(1, m_db->setting("guard_snooze_min", 10).toInt(), 240));
        m_guardAlarm->showFor(what, pause);
    });
    connect(m_guardAlarm, &FocusAlarm::backToWork, this, [this] {
        m_sounds->stopAlarm();
        if (m_guardPaused && m_session->state() == SessionController::State::Paused) m_session->resume();
        m_guardPaused = false;
        m_guard->minimizeOffender();   // beta 56: «Volver al pomodoro» también minimiza lo que te distrajo
        bringToFront();
    });
    connect(m_guardAlarm, &FocusAlarm::needed, this, [this] {
        m_sounds->stopAlarm();
        m_guard->snooze(qBound(1, m_db->setting("guard_snooze_min", 10).toInt(), 240) * 60);
        if (m_guardPaused && m_session->state() == SessionController::State::Paused) m_session->resume();
        m_guardPaused = false;
    });
    applyGuardSettings();
    connect(m_deck, &TimerDeck::goTodayClicked, this, &MainWindow::goToday);
    connect(m_deck, &TimerDeck::durationChanged, this, [this](int min) {
        // El − / + ajusta lo que está por arrancar: el pomodoro o el recreo.
        if (m_session->state() == SessionController::State::WorkDone) m_session->setBreakSec(min * 60);
        else m_session->setWorkSec(min * 60);
        refreshDeck();
    });
    return m_deck;
}

void MainWindow::buildTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
    m_tray = new QSystemTrayIcon(icons::get(icons::Id::AppLogo), this);
    m_tray->setToolTip(QStringLiteral("UltimateTracker"));
    auto* menu = new QMenu(this);
    menu->addAction(QStringLiteral("Mostrar"), this, [this] { bringToFront(); });
    menu->addAction(QStringLiteral("Mini reproductor"), this, &MainWindow::toggleMini);
    menu->addAction(QStringLiteral("Me voy (terminar la sesión)"), this, &MainWindow::leaveSession);
    menu->addSeparator();
    menu->addAction(QStringLiteral("Salir"), this, &MainWindow::quitApp);
    m_tray->setContextMenu(menu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) bringToFront();
    });
    m_tray->show();
}

// ===========================================================================
// Tamaño de la ventana
// ===========================================================================
int MainWindow::level() const
{
    return m_overlay != Overlay::None ? 3 : int(m_grid->zoom());
}

QString MainWindow::viewKey() const
{
    switch (m_overlay) {
    case Overlay::Stats:      return QStringLiteral("stats");
    case Overlay::Activities: return QStringLiteral("activities");
    case Overlay::None:       break;
    }
    switch (m_grid->zoom()) {
    case GridWidget::Zoom::Week:  return QStringLiteral("week");
    case GridWidget::Zoom::Month: return QStringLiteral("month");
    default:                      return QStringLiteral("day");
    }
}

// Tamaño recordado de una vista (si lo cambiaste a mano) o el original.
QSize MainWindow::viewSize(const QString& key) const
{
    const QStringList parts = m_db->setting("size/" + key).toString().split(',');
    if (parts.size() == 2) {
        const QSize s(parts[0].toInt(), parts[1].toInt());
        if (s.width() >= minimumWidth() && s.height() >= minimumHeight()) return s;
    }
    return defaultSize(key);
}

void MainWindow::applyViewSize()
{
    resizeAnimated(viewSize(viewKey()), level());
}

void MainWindow::resetViewSize(bool allViews)
{
    const QStringList keys = allViews
        ? QStringList{"day", "week", "month", "stats", "activities"}
        : QStringList{viewKey()};
    for (const QString& k : keys) m_db->setSetting("size/" + k, QString());
    applyViewSize();
}

// Niveles de "tamaño": día < semana < mes < páginas superpuestas. Al agrandar se
// guarda dónde estaba la ventana; al achicar vuelve exactamente a ese lugar.
void MainWindow::resizeAnimated(const QSize& wanted, int newLevel)
{
    if (isFullScreen()) return;   // en pantalla completa las vistas usan toda la pantalla
    QScreen* scr = screen() ? screen() : QGuiApplication::primaryScreen();
    const QRect avail = scr->availableGeometry();
    const QSize size = wanted.boundedTo(avail.size() - QSize(16, 16));
    const QRect cur = (m_anim && m_anim->state() == QAbstractAnimation::Running)
                          ? m_anim->endValue().toRect() : geometry();

    const int oldLevel = m_level;
    m_level = newLevel;
    if (newLevel > oldLevel) {
        m_savedRects[oldLevel] = cur;
    } else if (newLevel < oldLevel && m_savedRects.contains(newLevel)) {
        QRect saved = m_savedRects.value(newLevel);
        for (int l = newLevel; l <= 3; ++l) m_savedRects.remove(l);
        if (avail.intersects(saved)) {
            saved.setSize(size);
            animateGeometry(cur, saved);
            return;
        }
    }

    // Crece hacia el lado donde hay lugar: si la ventana está a la derecha de la
    // pantalla, se agranda hacia la izquierda (y lo mismo en vertical).
    QRect target(QPoint(), size);
    if (cur.center().x() > avail.center().x()) target.moveRight(cur.right());
    else                                      target.moveLeft(cur.left());
    if (cur.center().y() > avail.center().y()) target.moveBottom(cur.bottom());
    else                                      target.moveTop(cur.top());
    if (target.left() < avail.left() + 8) target.moveLeft(avail.left() + 8);
    if (target.right() > avail.right() - 8) target.moveRight(avail.right() - 8);
    if (target.top() < avail.top() + 8) target.moveTop(avail.top() + 8);
    if (target.bottom() > avail.bottom() - 8) target.moveBottom(avail.bottom() - 8);

    animateGeometry(cur, target);
}

void MainWindow::animateGeometry(const QRect& from, const QRect& to)
{
    m_userResizing = false;   // los cambios que hace la app no se guardan como "tu tamaño"
    m_saveSizeTimer.stop();
    if (!isVisible()) {
        setGeometry(to);
        return;
    }
    if (m_anim) m_anim->stop();
    m_anim = new QPropertyAnimation(this, "geometry", this);
    m_anim->setDuration(160);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    m_anim->setStartValue(from);
    m_anim->setEndValue(to);
    m_anim->start(QAbstractAnimation::DeleteWhenStopped);
}

Qt::Edges MainWindow::edgesAt(const QPoint& p) const
{
    Qt::Edges e;
    if (p.x() < kResizeMargin)            e |= Qt::LeftEdge;
    if (p.x() >= width() - kResizeMargin) e |= Qt::RightEdge;
    if (p.y() < kResizeMargin)            e |= Qt::TopEdge;
    if (p.y() >= height() - kResizeMargin) e |= Qt::BottomEdge;
    return e;
}

void MainWindow::setEdgeCursor(Qt::Edges e)
{
    if (e == m_cursorEdges && (m_cursorOverridden == bool(e))) return;
    m_cursorEdges = e;
    if (!e) {
        if (m_cursorOverridden) QApplication::restoreOverrideCursor();
        m_cursorOverridden = false;
        return;
    }
    Qt::CursorShape shape = Qt::SizeHorCursor;
    const bool h = e & (Qt::LeftEdge | Qt::RightEdge);
    const bool v = e & (Qt::TopEdge | Qt::BottomEdge);
    if (h && v) {
        const bool mainDiag = (e & Qt::LeftEdge && e & Qt::TopEdge) || (e & Qt::RightEdge && e & Qt::BottomEdge);
        shape = mainDiag ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor;
    } else if (v) {
        shape = Qt::SizeVerCursor;
    }
    if (m_cursorOverridden) QApplication::changeOverrideCursor(shape);
    else QApplication::setOverrideCursor(shape);
    m_cursorOverridden = true;
}

// Detecta el mouse sobre los bordes de la ventana (aunque esté sobre un hijo)
// para mostrar el cursor de redimensión y arrancar el resize nativo de Windows.
bool MainWindow::eventFilter(QObject* obj, QEvent* ev)
{
    const QEvent::Type t = ev->type();
    if (t != QEvent::MouseMove && t != QEvent::MouseButtonPress && t != QEvent::Leave)
        return QWidget::eventFilter(obj, ev);
    auto* w = qobject_cast<QWidget*>(obj);
    if (!w || w->window() != this) return QWidget::eventFilter(obj, ev);

    if (!m_resizable || m_docked || isMinimized() || m_dragging || isFullScreen()) {
        setEdgeCursor({});
        return QWidget::eventFilter(obj, ev);
    }
    if (t == QEvent::Leave) {
        if (obj == this) setEdgeCursor({});
        return QWidget::eventFilter(obj, ev);
    }
    auto* me = static_cast<QMouseEvent*>(ev);
    const Qt::Edges edges = edgesAt(mapFromGlobal(me->globalPosition().toPoint()));
    if (t == QEvent::MouseMove && me->buttons() == Qt::NoButton) {
        setEdgeCursor(edges);
    } else if (t == QEvent::MouseButtonPress && me->button() == Qt::LeftButton && edges) {
        if (windowHandle() && windowHandle()->startSystemResize(edges)) {
            if (m_anim) m_anim->stop();
            m_userResizing = true;
            return true;
        }
    }
    return QWidget::eventFilter(obj, ev);
}

void MainWindow::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    if (m_dayCard) m_dayCard->setGeometry(rect());
    if (m_goalPanel && m_goalPanel->isVisible()) placeGoalPanel(true, false);
    if (m_notePad && m_notePad->isVisible()) placeNotePad(true, false);
    if (m_floatToast && m_floatToast->isVisible()) placeFloatToast();
    if (isFullScreen()) { updateDeckWidth(); return; }
    // Tamaño que dejaste a mano: se recuerda para siempre para esta vista.
    if (m_userResizing) m_saveSizeTimer.start();
}

// ---- Pantalla completa -------------------------------------------------------
void MainWindow::toggleFullScreen()
{
    if (m_docked) undock();
    if (m_anim) m_anim->stop();
    if (isFullScreen()) {
        win::setFullscreenChrome(this, false);
        m_rootLayout->setContentsMargins(1, 1, 1, 1);
        setProperty("fullscreen", false);
        style()->unpolish(this);
        style()->polish(this);
        showNormal();
        m_btnFull->hide();
        m_btnFull->setIcon(icons::get(icons::Id::FullScreen));
        m_btnFull->setToolTip(QStringLiteral("Pantalla completa (F11 · Esc para salir)"));
        updateDeckWidth();
        resize(viewSize(viewKey()));
    } else {
        m_rootLayout->setContentsMargins(0, 0, 0, 0);
        setProperty("fullscreen", true);
        style()->unpolish(this);
        style()->polish(this);
        win::setFullscreenChrome(this, true);
        showFullScreen();
        m_btnFull->show();
        m_btnFull->setIcon(icons::get(icons::Id::ExitFullScreen));
        m_btnFull->setToolTip(QStringLiteral("Salir de pantalla completa (Esc)"));
    }
}

// El reproductor crece con la ventana: un poco con el tamaño elegido y bastante
// en pantalla completa, donde los dígitos se ven desde lejos.
void MainWindow::updateDeckWidth()
{
    if (!m_deck) return;
    int w = int(282 * (1.0 + (g_sizeScale - 1.0) * 0.6));
    if (isFullScreen()) w = qBound(320, int(width() * 0.30), 560);
    m_deck->setFixedWidth(w);
}

void MainWindow::applySizePreset()
{
    const double s = scaleFor(m_db->setting("window_size", "medium").toString());
    if (qFuzzyCompare(s, g_sizeScale)) return;
    g_sizeScale = s;
    updateDeckWidth();
    resetViewSize(true);   // todas las vistas vuelven al tamaño original del nuevo preset
}

// ===========================================================================
// Vista
// ===========================================================================
void MainWindow::setZoom(GridWidget::Zoom z)
{
    if (m_overlay != Overlay::None) {
        m_overlay = Overlay::None;
        m_pages->setCurrentIndex(PageGrid);
    }
    m_grid->setZoom(z);
    m_btnZoomOut->setEnabled(z != GridWidget::Zoom::Month);
    m_btnZoomIn->setEnabled(z != GridWidget::Zoom::Day);
    refreshBand();
    reloadGrid();
    applyViewSize();
}

void MainWindow::showOverlay(Overlay o)
{
    if (o == m_overlay) return;
    fade::cross(m_pages);   // M36
    m_floatToast->hide();
    m_overlay = o;
    if (o != Overlay::Stats && m_stats->isEditing()) m_stats->setEditing(false);
    switch (o) {
    case Overlay::Stats:
        m_stats->resetToToday();
        m_stats->refresh();
        m_pages->setCurrentIndex(PageStats);
        break;
    case Overlay::Activities:
        m_activities->refresh();
        m_pages->setCurrentIndex(PageActivities);
        break;
    case Overlay::None:
        m_pages->setCurrentIndex(PageGrid);
        break;
    }
    m_btnZoomIn->setEnabled(o != Overlay::None || m_grid->zoom() != GridWidget::Zoom::Day);
    m_btnZoomIn->setToolTip(o != Overlay::None ? QStringLiteral("Volver a la vista principal") : QStringLiteral("Acercar la vista"));
    applyViewSize();
}

void MainWindow::navigate(int dir)
{
    QDate a = m_grid->anchor();
    switch (m_grid->zoom()) {
    case GridWidget::Zoom::Day:   a = a.addDays(dir); break;
    case GridWidget::Zoom::Week:  a = a.addDays(7 * dir); break;
    case GridWidget::Zoom::Month: a = a.addMonths(dir); break;
    }
    m_grid->setAnchor(a);
    refreshBand();
    reloadGrid();   // también refresca el reproductor (solo se arranca hoy)
}

void MainWindow::goToday()
{
    m_grid->setAnchor(m_today);
    refreshBand();
    reloadGrid();
}

void MainWindow::refreshBand()
{
    const QDate a = m_grid->anchor();
    bool showingToday = false;
    switch (m_grid->zoom()) {
    case GridWidget::Zoom::Day:
        m_dateLabel->setText(m_numericDate ? fmt::numericDate(a) : fmt::longDate(a));
        showingToday = a == m_today;
        break;
    case GridWidget::Zoom::Week:
        m_dateLabel->setText(m_numericDate ? fmt::numericWeekRange(fmt::mondayOf(a))
                                           : fmt::weekRange(fmt::mondayOf(a)));
        showingToday = fmt::mondayOf(a) == fmt::mondayOf(m_today);
        break;
    case GridWidget::Zoom::Month:
        m_dateLabel->setText(m_numericDate ? fmt::numericMonth(a) : fmt::monthYear(a));
        showingToday = a.year() == m_today.year() && a.month() == m_today.month();
        break;
    }
    const bool day = m_grid->zoom() == GridWidget::Zoom::Day;
    m_objectiveBtn->setVisible(day);
    updateObjectiveBand();
    m_btnToday->setVisible(!showingToday);
    m_btnRoutine->setVisible(!day);
}

void MainWindow::reloadRoutine()
{
    m_grid->setRoutine(routine::events(*m_db), m_btnRoutine && m_btnRoutine->isChecked() && m_grid->zoom() != GridWidget::Zoom::Day);
}

// Agregar o editar desde el calendario; al guardar, la capa se prende sola para que se vea.
void MainWindow::editRoutineEvent(qint64 id, const QDate& day)
{
    if (!routinedlg::edit(m_db, id, day, this)) return;
    if (!m_btnRoutine->isChecked()) m_btnRoutine->setChecked(true); else reloadRoutine();
}

void MainWindow::applyGroupStyle()
{
    int style = m_db->setting("group_style", m_db->setting("group_by_activity", 1).toBool() ? 1 : 0).toInt();
    if (m_liveFlat) style = 0;                                  // «junto»: sin separar
    else if (!m_liveActivityScope && style == 0) style = 1;     // «por actividad»: separado aunque en Ajustes esté sin agrupar
    m_grid->setGroupStyle(GridWidget::GroupStyle(style));
}

void MainWindow::reloadGrid()
{
    // "Ver esta actividad" filtra los cuadraditos (y su numeración); "todo el día" muestra todo.
    const QSet<qint64> scope = m_tree.subtree(m_session->folderId());
    QVector<Pomodoro> pomos;
    for (const Pomodoro& p : m_db->pomodorosBetween(m_grid->rangeStart(), m_grid->rangeEnd()))
        if (!m_liveActivityScope || scope.contains(p.folderId)) pomos.append(p);
    m_grid->setData(pomos, m_db->dayTitles(m_grid->rangeStart(), m_grid->rangeEnd()));
    m_grid->setLive(m_session->currentPomodoro(), m_session->progress());
    reloadRoutine();
    m_grid->setFirstUse(pomos.isEmpty() && !m_session->currentPomodoro() && m_db->studiedDays().isEmpty());   // M36
    m_msCfg = ms::Config::load(*m_db);   // M44
    m_weekBeforeToday = 0;
    if (m_msCfg.weekly && fmt::mondayOf(m_today) < m_today)
        for (qint64 v : stats::studyByDay(*m_db, fmt::mondayOf(m_today), m_today.addDays(-1), nullptr)) m_weekBeforeToday += v;
    refreshGoals();

    // Pomodoros de hoy ya guardados (para numerar y para las stats en vivo).
    const auto running = m_session->currentPomodoro();
    m_todayPomos.clear();
    for (const Pomodoro& p : m_db->pomodorosBetween(m_today, m_today))
        if (!running || p.id != running->id) m_todayPomos.append(p);
    refreshDeck();
    refreshLiveStats();
}

void MainWindow::reloadFolders()
{
    m_tree = FolderTree(m_db->folders());
    QHash<qint64, QString> paths;
    for (const Folder& f : m_tree.all()) paths.insert(f.id, m_tree.path(f.id));
    if (m_grid) {
        m_grid->setFolderPaths(paths);
        // M25: color elegido por vos, o uno automático; o ninguno si están apagados.
        QHash<qint64, QString> names;
        for (const Folder& f : m_tree.all()) names.insert(f.id, f.name);
        m_grid->setFolderLooks(names, ActivitiesWidget::colorsFor(m_db, m_tree));
    }
    if (m_session->folderId() && !m_tree.contains(m_session->folderId()))
        m_session->setFolderId(m_tree.children(0).isEmpty() ? 0 : m_tree.children(0).first());
    if (m_folderMenu) rebuildFolderMenu();
    if (m_stats && m_overlay == Overlay::Stats) m_stats->refresh();
    if (m_deck) {
        refreshDeck();
        refreshLiveStats();
    }
}

void MainWindow::chooseFolder(qint64 id)
{
    m_activityConfirmed = m_today;   // elegiste la actividad: deja de titilar
    if (m_session->switchWouldPark(id)) {
        const auto cur = m_session->currentPomodoro();
        QMessageBox box(this);
        box.setIcon(QMessageBox::Question);
        box.setWindowTitle(QStringLiteral("Cambiar de actividad"));
        box.setText(QStringLiteral("Tu pomodoro de «%1» (lleva %2) queda en pausa.")
                        .arg(m_tree.find(cur->folderId) ? m_tree.find(cur->folderId)->name : QStringLiteral("Sin actividad"),
                             fmt::duration(cur->studiedSec)));
        box.setInformativeText(QStringLiteral("Lo retomás cuando vuelvas a esa actividad. Si no lo retomás hoy, "
                                              "se cierra solo con el tiempo que lleve."));
        QPushButton* ok = box.addButton(QStringLiteral("Cambiar a «%1»").arg(m_tree.find(id) ? m_tree.find(id)->name : QString()),
                                        QMessageBox::AcceptRole);
        box.addButton(QStringLiteral("Cancelar"), QMessageBox::RejectRole);
        win::applyChrome(&box);
        box.exec();
        if (box.clickedButton() != ok) {
            rebuildFolderMenu();   // vuelve a marcar la actividad actual
            return;
        }
    }
    m_session->setFolderId(id);
    m_db->setSetting("last_folder", id);
    rebuildFolderMenu();
    reloadGrid();
}

// Menú de actividades con un ⏸ en las que tienen un pomodoro en pausa.
void MainWindow::rebuildFolderMenu()
{
    QHash<qint64, QString> badges;
    const auto parked = m_session->parkedSeconds();
    for (auto it = parked.cbegin(); it != parked.cend(); ++it)
        badges.insert(it.key(), QStringLiteral("⏸ %1").arg(fmt::duration(it.value())));
    m_folderMenu->rebuild(m_tree, m_session->folderId(), badges, ActivitiesWidget::colorsFor(m_db, m_tree));
}

// Pomodoros ya terminados hoy dentro de lo que se está mostrando (actividad o día).
int MainWindow::todayCount() const
{
    const QSet<qint64> scope = m_tree.subtree(m_session->folderId());
    int n = 0;
    for (const Pomodoro& p : m_todayPomos)
        if (!m_liveActivityScope || scope.contains(p.folderId)) n += p.doneUnits();   // Mejoras 3.0: por tramos
    if (const auto cur = m_session->currentPomodoro(); cur && (!m_liveActivityScope || scope.contains(cur->folderId)))
        n += cur->doneUnits();   // el que corre extendido ya trae tramos hechos
    return n;
}

void MainWindow::refreshDeck()
{
    using S = SessionController::State;
    using M = TimerDeck::Mode;
    TimerDeck::Model m;
    m.activity = m_tree.path(m_session->folderId());
    if (m_live && m_live->mirroring() && m_session->state() != SessionController::State::Idle)
        m.activity += QStringLiteral("  ·  en vivo desde %1").arg(m_live->remoteLabel());
    const auto cur = m_session->currentPomodoro();
    switch (m_session->state()) {
    case S::Idle:
    case S::Ready:     m.mode = M::Ready; break;
    case S::Running:   m.mode = M::Running; break;
    case S::Paused:    m.mode = M::Paused; break;
    case S::WorkDone:  m.mode = M::BreakReady; break;
    case S::Break:     m.mode = M::Break; break;
    case S::BreakOver: m.mode = M::BreakOver; break;
    }
    // Número: el que corre, o el próximo.
    m.number = todayCount() + 1;
    if (m.mode == M::BreakReady || m.mode == M::Break) m.number = todayCount();
    m.remainingSec = m_session->remainingSec();
    m.totalSec = m.mode == M::Break || m.mode == M::BreakOver ? qMax(1, m_session->breakPlannedSec())
               : cur ? cur->plannedSec : m_session->workSec();
    m.bankSec = m_session->breakBankSec();
    m.canTakeBreak = m_session->canTakeBreak();
    m.willExtend = m_session->state() == S::WorkDone && m_session->skipWouldExtend();
    m.midBreak = m_session->midBreak();
    m.breakPaused = m_session->breakPaused();
    m.durationMin = (m.mode == M::BreakReady ? m_session->breakSec() : m_session->workSec()) / 60;
    if (m_lbIdx >= 0 && !m_lbName.isEmpty()) m.breakLabel = m_lbName;   // beta 52: «ALMUERZO» en vez de «RECREO»
    // Los pomodoros se registran solo hoy: viendo otro día, el reproductor ofrece volver.
    m.canStart = m_grid->zoom() != GridWidget::Zoom::Day || m_grid->anchor() == m_today;
    m.canLeave = m_session->canEndSession();
    // Mejoras 2.0 · 11: primer pomodoro del día y no tocaste la actividad: que se note cuál es.
    m.activityHint = m_activityConfirmed != m_today && todayCount() == 0 && !m_session->currentPomodoro() &&
                     (m_session->state() == SessionController::State::Idle || m_session->state() == SessionController::State::Ready);
    m_deck->setModel(m);
    if (m_mini) m_mini->setModel(m);
}

void MainWindow::refreshLiveStats()
{
    // Mejoras 4.0 · 7: queda anotada la meta semanal de cada semana (para el historial).
    {
        static QElapsedTimer last;
        if (!last.isValid() || last.elapsed() > 30000) {
            last.start();
            const ms::Config c = ms::Config::load(*m_db);
            if (c.weekly && c.weeklyMin > 0) insights::recordWeekGoal(*m_db, fmt::mondayOf(m_today), c.weeklyMin);
        }
    }
    const auto cur = m_session->currentPomodoro();
    const qint64 folder = m_session->folderId();
    const QSet<qint64> scope = m_tree.subtree(folder);

    LiveStats::Data d;
    d.activityScope = m_liveActivityScope;
    d.flat = m_liveFlat;
    d.scopeName = m_tree.find(folder) ? m_tree.find(folder)->name : QStringLiteral("Sin actividad");
    QSet<qint64> activities;
    for (const Pomodoro& p : m_todayPomos) {
        if (m_liveActivityScope && !scope.contains(p.folderId)) continue;
        d.pomos += p.doneUnits();
        d.seconds += p.studiedSec;          // los que están en pausa suman minutos
        activities.insert(p.folderId);
    }
    if (cur && (!m_liveActivityScope || scope.contains(cur->folderId))) {
        d.pomos += cur->doneUnits();
        activities.insert(cur->folderId);
        d.seconds += cur->studiedSec;       // el que corre suma minutos en vivo
        activities.insert(cur->folderId);
    }
    d.activities = int(activities.size());
    d.doneWord = (m_liveActivityScope ? kinds::of(m_tree, folder) : kinds::common(m_tree, activities)).done;
    if (m_liveActivityScope) {
        // Total histórico de la actividad (lo que corre ya está guardado cada 5 s).
        d.activityTotalSec = m_tree.rollUp(m_db->studyByFolder()).value(folder);
    }
    // M44: marca del día (sobre todo el día) y meta semanal.
    qint64 dayTotal = cur ? cur->studiedSec : 0;
    for (const Pomodoro& p : m_todayPomos) dayTotal += p.studiedSec;
    d.daySeconds = dayTotal;
    if (m_msCfg.dayMark && !m_liveActivityScope) d.dayLevel = ms::dayMark(dayTotal, m_msCfg.markMin);
    if (m_msCfg.weekly && m_msCfg.weeklyMin > 0) {
        const qint64 week = m_weekBeforeToday + dayTotal;
        d.weekFrac = double(week) / (m_msCfg.weeklyMin * 60.0);
        d.weekText = QStringLiteral("Meta semanal: %1 de %2").arg(fmt::hours(week), fmt::hours(qint64(m_msCfg.weeklyMin) * 60));
    }
    m_liveStats->setData(d);
}

void MainWindow::onTick()
{
    m_grid->setLive(m_session->currentPomodoro(), m_session->progress());
    refreshDeck();
    // Las stats en vivo cambian de a minutos: alcanza con refrescarlas cada 5 s.
    static int n = 0;
    if (++n % 20 == 0) refreshLiveStats();
}

// ===========================================================================
// Jornada
// ===========================================================================
// Beta 51: recreo largo de la meta de hoy («|60», «|almuerzo 60»). Devuelve los minutos a sugerir
// al terminar un pomodoro (0 = el recreo normal) y deja en `idx` qué separador es.
// «Almuerzo · 1h» (o «Recreo largo · 1h») para el tooltip de la barrita; vacío si el separador es solo visual.
QString MainWindow::longBreakText(const goals::Parsed& p, int i) const
{
    const int dur = p.sepBreakMin.value(i);
    const QString label = p.sepLabel.value(i);
    if (dur <= 0 && label.isEmpty()) return {};
    const QString name = label.isEmpty() ? QStringLiteral("Recreo largo") : label.left(1).toUpper() + label.mid(1);
    return name + QStringLiteral(" · ") + fmt::duration((dur > 0 ? dur : goals::kDefaultLongBreakMin) * 60);
}

int MainWindow::longBreakSuggestion(int* idx, QString* name) const
{
    if (idx) *idx = -1;
    const auto rule = goals::resolve(m_db->goals(), m_today);
    if (!rule) return 0;
    const int pomoMin = m_db->setting("work_min", 25).toInt();
    const auto parsed = goals::parse(rule->spec, pomoMin);
    if (!parsed.ok || parsed.timeMode) return 0;
    const auto fills = goals::fillByActivity(parsed, studiedByFolder(m_db->pomodorosBetween(m_today, m_today), false), m_tree);
    const QVector<int> rem = goals::remainingBlocks(parsed, fills);
    bool first = true;
    for (int i = 0; i < parsed.blocks.size(); ++i) {
        if (rem.value(i) < 3) continue;
        const bool isFirst = first;
        first = false;
        if (!parsed.sepBefore.value(i)) continue;
        const int dur = parsed.sepBreakMin.value(i);
        if (dur <= 0 && parsed.sepLabel.value(i).isEmpty()) continue;        // separador solo visual
        if (m_db->setting(QStringLiteral("lb_%1_%2").arg(m_today.toString(Qt::ISODate)).arg(i), 0).toInt()) continue;   // ya se tomó
        if (!isFirst) continue;                                              // se ofrece al terminar el grupo anterior
        if (idx) *idx = i;
        if (name) *name = parsed.sepLabel.value(i);
        return dur > 0 ? dur : goals::kDefaultLongBreakMin;
    }
    return 0;
}

void MainWindow::onStateChanged(SessionController::State s)
{
    using S = SessionController::State;
    // Recreo largo programado: se ofrece al terminar el pomodoro y se vuelve al recreo normal después.
    if (s == S::WorkDone) {
        int idx = -1;
        QString name;
        const int min = longBreakSuggestion(&idx, &name);
        if (min > 0) { m_lbIdx = idx; m_lbName = name; m_session->setBreakSec(min * 60); refreshDeck(); }
    } else if (s == S::Break) {
        if (m_lbIdx >= 0) m_db->setSetting(QStringLiteral("lb_%1_%2").arg(m_today.toString(Qt::ISODate)).arg(m_lbIdx), 1);
    } else if (s != S::BreakOver && m_lbIdx >= 0) {
        m_lbIdx = -1;
        m_lbName.clear();
        m_session->setBreakSec(m_db->setting("break_min", 10).toInt() * 60);
    }
    if (s != S::BreakOver) m_sounds->stopAlarm();
    // Mientras hay algo en marcha, el último pomodoro de hoy no es el final del día.
    m_grid->setTodayActive(s == S::Running || s == S::Paused || s == S::Break);
    // Al arrancar un pomodoro, la grilla vuelve a mostrar hoy.
    if (s == S::Running && m_grid->zoom() == GridWidget::Zoom::Day && m_grid->anchor() != m_today) goToday();
    reloadGrid();
}

void MainWindow::togglePlay()
{
    if (m_overlay != Overlay::None) return;
    using S = SessionController::State;
    switch (m_session->state()) {
    case S::Idle:
    case S::Ready:
        if (m_grid->zoom() == GridWidget::Zoom::Day && m_grid->anchor() != m_today) goToday();
        else m_session->start();
        break;
    case S::BreakOver: m_session->start(); break;
    case S::Running:   m_session->pause(); break;
    case S::Paused:    m_session->resume(); break;
    case S::WorkDone:  m_session->startBreak(); break;
    case S::Break:     if (m_session->breakPaused()) m_session->resumeBreak(); else m_session->pauseBreak(); break;
    }
}

void MainWindow::onStudyRecorded(qint64 folderId, qint64 seconds)
{
    if (seconds <= 0) return;
    const ms::Config cfg = ms::Config::load(*m_db);
    if (!cfg.hours && !cfg.stages) return;
    const auto direct = m_db->studyByFolder();
    const auto totals = m_tree.rollUp(direct);
    QStringList notes;
    // M44 · largo plazo primero (si coinciden, se festeja la etapa).
    if (cfg.stages) {
        for (qint64 id : m_tree.ancestorsAndSelf(folderId)) {
            const qint64 after = totals.value(id);
            const ms::Stage a = ms::stageFor(after - seconds), b = ms::stageFor(after);
            if (a.label == b.label || !m_db->markMilestone(id, -(b.index * 10 + b.sub))) continue;
            const QString name = m_tree.find(id)->name;
            const bool newStage = a.index != b.index;
            notes << QStringLiteral("%1: %2").arg(name, b.label);
            celebrate(int(Celebration::Kind::Milestone), newStage ? QStringLiteral("Nueva etapa") : QStringLiteral("Subiste de nivel"),
                      b.label, name);
        }
        qint64 all = 0;
        for (qint64 v : direct) all += v;
        const ms::Stage a = ms::stageFor(all - seconds), b = ms::stageFor(all);
        if (a.label != b.label && m_db->markMilestone(-1, -(b.index * 10 + b.sub))) {
            notes << QStringLiteral("Nivel global: %1").arg(b.label);
            celebrate(int(Celebration::Kind::Milestone), QStringLiteral("Nivel global"), b.label,
                      QStringLiteral("%1 en total").arg(fmt::hours(all)));
        }
    }
    // Mediano plazo: horas por actividad (1, 5, 10, 25, 50, 100, 150, …).
    if (cfg.hours) {
        for (qint64 id : m_tree.ancestorsAndSelf(folderId)) {
            const qint64 after = totals.value(id);
            for (int h : ms::hoursCrossed(after - seconds, after)) {
                if (!m_db->markMilestone(id, h)) continue;
                const QString name = m_tree.find(id)->name;
                notes << QStringLiteral("%1: %2 %3").arg(name).arg(h).arg(h == 1 ? "hora" : "horas");
                celebrate(int(Celebration::Kind::Milestone), QStringLiteral("Hito alcanzado"),
                          QStringLiteral("%1 %2").arg(h).arg(h == 1 ? "hora" : "horas"), name);
            }
        }
    }
    if (notes.isEmpty()) return;
    queueNotes(notes);
    if (m_tray) m_tray->showMessage(QStringLiteral("UltimateTracker"), notes.join(QStringLiteral("  ·  ")),
                                    QSystemTrayIcon::Information, 5000);
}

// Los hitos que saltan con el mismo pomodoro salen juntos en un solo aviso.
void MainWindow::queueNotes(const QStringList& notes)
{
    const bool scheduled = !m_pendingNotes.isEmpty();
    m_pendingNotes += notes;
    if (scheduled) return;
    QTimer::singleShot(0, this, [this] {
        const QStringList n = m_pendingNotes;
        m_pendingNotes.clear();
        if (!n.isEmpty()) toast(n.join(QStringLiteral("  ·  ")));
    });
}

// M44 · corto plazo. Se revisa cada vez que se guarda un pomodoro terminado; cada
// cosa se avisa una sola vez (por día o por semana) y el festejo es el minimalista
// del "objetivo" (las semanas seguidas, el de los hitos).
void MainWindow::checkShortTermMilestones()
{
    const ms::Config cfg = ms::Config::load(*m_db);
    if (!cfg.dayMark && !cfg.streaks && !cfg.weekly) return;
    const auto byDay = stats::studyByDay(*m_db, QDate(2000, 1, 1), m_today, nullptr);
    const qint64 today = byDay.value(m_today);
    const QString dk = fmt::dayKey(m_today);
    const QString wk = fmt::dayKey(fmt::mondayOf(m_today));
    QStringList notes;
    auto once = [this](const QString& key) {
        if (!m_db->setting(key).toString().isEmpty()) return false;
        m_db->setSetting(key, 1);
        return true;
    };

    if (cfg.weekly) {
        const qint64 week = ms::weekTotal(byDay, m_today);
        const qint64 goal = qint64(cfg.weeklyMin) * 60;
        if (goal > 0 && week >= goal && once("ms/week/" + wk)) {
            const int row = ms::weeksInARow(byDay, m_today, goal);
            if (ms::weekStreakMarks().contains(row)) {
                notes << QStringLiteral("%1 semanas seguidas cumpliendo la meta").arg(row);
                celebrate(int(Celebration::Kind::Milestone), QStringLiteral("Constancia"),
                          QStringLiteral("%1 semanas seguidas").arg(row), QStringLiteral("cumpliendo la meta semanal"));
            } else {
                notes << QStringLiteral("Meta semanal cumplida (%1)").arg(fmt::duration(int(goal)));
            }
            celebrate(int(Celebration::Kind::Goal), QStringLiteral("Meta semanal"), QStringLiteral("¡Cumplida!"),
                      QStringLiteral("%1 esta semana").arg(fmt::hours(week)));
        }
    }
    if (cfg.streaks) {
        const ms::Records rec = ms::records(byDay, m_today);
        int priorDays = 0;
        for (auto it = byDay.cbegin(); it != byDay.cend(); ++it) if (it.key() < m_today && it.value() > 0) ++priorDays;
        if (priorDays >= 3 && rec.bestDay >= 3600 && today > rec.bestDay && once("ms/rec_day/" + dk)) {
            notes << QStringLiteral("Récord: tu mejor día");
            celebrate(int(Celebration::Kind::Record), QStringLiteral("¡Récord personal!"), QStringLiteral("Tu mejor día"),
                      QStringLiteral("%1 (antes %2)").arg(fmt::hours(today), fmt::hours(rec.bestDay)));
        }
        const qint64 week = ms::weekTotal(byDay, m_today);
        if (rec.bestWeek >= 2 * 3600 && week > rec.bestWeek && once("ms/rec_week/" + wk)) {
            notes << QStringLiteral("Récord: tu mejor semana");
            celebrate(int(Celebration::Kind::Record), QStringLiteral("¡Récord personal!"), QStringLiteral("Tu mejor semana"),
                      QStringLiteral("%1 (antes %2)").arg(fmt::hours(week), fmt::hours(rec.bestWeek)));
        }
        const auto streak = stats::streak(m_db->studiedDays(), m_today, stats::StreakRules::load(*m_db));
        const int best = m_db->setting("ms/best_streak", 0).toInt();
        if (streak.days > best) {
            m_db->setSetting("ms/best_streak", streak.days);
            if (best >= 3 && once("ms/rec_streak/" + dk)) {
                notes << QStringLiteral("Récord de racha: %1 días").arg(streak.days);
                celebrate(int(Celebration::Kind::Record), QStringLiteral("¡Récord personal!"), QStringLiteral("Tu racha más larga"),
                          QStringLiteral("%1 días (antes %2)").arg(streak.days).arg(best));
            }
        }
        if (ms::streakMarks().contains(streak.days) && once("ms/streak/" + dk)) {
            notes << QStringLiteral("Racha de %1 días").arg(streak.days);
            celebrate(int(Celebration::Kind::Goal), QStringLiteral("Racha"), QStringLiteral("%1 días").arg(streak.days),
                      QStringLiteral("seguidos estudiando"));
        }
    }
    if (cfg.dayMark) {
        const int level = ms::dayMark(today, cfg.markMin);
        if (level > m_db->setting("ms/day/" + dk, 0).toInt()) {
            m_db->setSetting("ms/day/" + dk, level);
            const QString name = ms::dayMarkName(level);
            notes << QStringLiteral("Marca de %1 del día (%2)").arg(name, fmt::hours(today));
            celebrate(int(Celebration::Kind::Goal), QStringLiteral("Marca del día"),
                      name.left(1).toUpper() + name.mid(1), QStringLiteral("%1 hoy").arg(fmt::hours(today)));
        }
    }
    if (notes.isEmpty()) return;
    queueNotes(notes);
    refreshLiveStats();
}

void MainWindow::showPomodoroMenu(qint64 id, const QPoint& globalPos)
{
    const auto p = m_db->pomodoro(id);
    if (!p) return;
    const bool running = p->status == PomoStatus::Running;
    const bool parked = p->status == PomoStatus::Parked;

    QMenu menu(this);
    auto* move = new FolderMenu(&menu);
    move->setTitle(QStringLiteral("Mover a actividad"));
    move->rebuild(m_tree, p->folderId);
    connect(move, &FolderMenu::folderChosen, this, [this, id, running, parked](qint64 folder) {
        if (running) {
            m_session->moveCurrentTo(folder);  // el actual (corriendo o pausado): se corrige su actividad
            m_db->setSetting("last_folder", folder);
            rebuildFolderMenu();
            reloadGrid();
        } else if (parked) {
            if (!m_session->moveParked(id, folder))
                toast(QStringLiteral("%1 ya tiene un pomodoro en pausa").arg(m_tree.path(folder)));
            else
                toast(QStringLiteral("Pomodoro en pausa movido a %1").arg(m_tree.path(folder)));
        } else {
            const qint64 from = m_db->pomodoro(id) ? m_db->pomodoro(id)->folderId : 0;
            m_db->setPomodoroFolder(id, folder);
            reloadGrid();
            toastAction(QStringLiteral("Pomodoro movido a %1").arg(m_tree.path(folder)), QStringLiteral("Deshacer"),
                        [this, id, from] { m_db->setPomodoroFolder(id, from); reloadGrid(); });   // M40
        }
    });
    connect(move, &FolderMenu::manageRequested, this, [this] { showOverlay(Overlay::Activities); });
    menu.addMenu(move);
    // Mejoras 2.0: todos los de esta actividad en ese día, de una.
    if (!running && !parked) {
        QList<qint64> same;
        for (const Pomodoro& q : m_db->pomodorosBetween(p->day, p->day))
            if (q.folderId == p->folderId && q.status != PomoStatus::Running && q.status != PomoStatus::Parked) same.append(q.id);
        if (same.size() > 1) {
            auto* moveAll = new FolderMenu(&menu);
            moveAll->setTitle(QStringLiteral("Mover los %1 de %2 de ese día a").arg(same.size())
                                  .arg(m_tree.find(p->folderId) ? m_tree.find(p->folderId)->name : QStringLiteral("«sin actividad»")));
            moveAll->rebuild(m_tree, p->folderId);
            connect(moveAll, &FolderMenu::folderChosen, this, [this, same](qint64 folder) { moveMany(same, folder); });
            menu.addMenu(moveAll);
        }
        menu.addAction(QStringLiteral("Elegir varios… (Ctrl + click)"), this, [this] {
            toast(QStringLiteral("Ctrl + click elige uno por uno · Shift + click elige los del medio"));
        });
    }
    // M6: nota y duración
    menu.addAction(p->note.isEmpty() ? QStringLiteral("Agregar nota…") : QStringLiteral("Editar nota…"), this, [this, id] { editNote(id); });
    if (!running && !parked) {
        menu.addAction(QStringLiteral("Corregir duración…"), this, [this, id] {
            const auto cur = m_db->pomodoro(id);
            if (!cur) return;
            QInputDialog dlg(this);
            dlg.setWindowTitle(QStringLiteral("Corregir duración"));
            dlg.setLabelText(QStringLiteral("¿Cuántos minutos duró en realidad?"));
            dlg.setInputMode(QInputDialog::IntInput);
            dlg.setIntRange(1, 600);
            dlg.setIntValue(qMax(1, (cur->studiedSec + 30) / 60));
            win::applyChrome(&dlg);
            if (dlg.exec() != QDialog::Accepted) return;
            const int before = cur->studiedSec;
            m_db->setPomodoroDuration(id, dlg.intValue() * 60);
            reloadGrid();
            toastAction(QStringLiteral("Duración corregida a %1").arg(fmt::duration(dlg.intValue() * 60)),
                        QStringLiteral("Deshacer"), [this, id, before, planned = cur->plannedSec, ended = cur->endedAt] {
                            auto p = m_db->pomodoro(id);
                            if (!p) return;
                            p->studiedSec = before; p->plannedSec = planned; p->endedAt = ended;
                            m_db->updatePomodoro(*p);
                            reloadGrid();
                        });
        });
    }
    menu.addSeparator();
    QAction* del = menu.addAction(running || parked ? QStringLiteral("Borrar pomodoro…") : QStringLiteral("Borrar pomodoro"));
    connect(del, &QAction::triggered, this, [this, id] { deletePomodoro(id); });
    menu.exec(globalPos);
}

// Mejoras 2.0: mover varios cuadraditos a otra actividad de una (con deshacer).
void MainWindow::moveMany(const QList<qint64>& ids, qint64 folder)
{
    QList<QPair<qint64, qint64>> before;   // id, actividad anterior
    for (qint64 id : ids) {
        const auto p = m_db->pomodoro(id);
        if (!p || p->status == PomoStatus::Running || p->status == PomoStatus::Parked || p->folderId == folder) continue;
        before.append({id, p->folderId});
        m_db->setPomodoroFolder(id, folder);
    }
    m_grid->clearSelection();
    reloadGrid();
    if (before.isEmpty()) return;
    toastAction(QStringLiteral("%1 %2 a %3").arg(before.size()).arg(before.size() == 1 ? "pomodoro movido" : "pomodoros movidos", m_tree.path(folder)),
                QStringLiteral("Deshacer"), [this, before] {
                    for (const auto& [id, from] : before) m_db->setPomodoroFolder(id, from);
                    reloadGrid();
                });
}

void MainWindow::showSelectionMenu(const QList<qint64>& ids, const QPoint& globalPos)
{
    QMenu menu(this);
    auto* move = new FolderMenu(&menu);
    move->setTitle(QStringLiteral("Mover los %1 a actividad").arg(ids.size()));
    move->rebuild(m_tree, 0);
    connect(move, &FolderMenu::folderChosen, this, [this, ids](qint64 folder) { moveMany(ids, folder); });
    connect(move, &FolderMenu::manageRequested, this, [this] { showOverlay(Overlay::Activities); });
    menu.addMenu(move);
    menu.addSeparator();
    menu.addAction(QStringLiteral("Soltar la selección (Esc)"), m_grid, &GridWidget::clearSelection);
    menu.exec(globalPos);
}

void MainWindow::deletePomodoro(qint64 id)
{
    const auto p = m_db->pomodoro(id);
    if (!p) return;
    const bool running = p->status == PomoStatus::Running;
    const bool parked = p->status == PomoStatus::Parked;

    // Uno terminado se borra al toque y se puede deshacer (M6). El que está en
    // marcha o en pausa es estado vivo: ese sí pide confirmación.
    if (!running && !parked) {
        const Pomodoro copy = *p;
        m_db->deletePomodoro(id);
        reloadGrid();
        toastAction(QStringLiteral("Pomodoro borrado"), QStringLiteral("Deshacer"), [this, copy] {
            m_db->insertPomodoro(copy);   // vuelve con el mismo id
            reloadGrid();
        });
        return;
    }

    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(QStringLiteral("Borrar pomodoro"));
    box.setText(QStringLiteral("¿Borrar este pomodoro?"));
    box.setInformativeText(
        QStringLiteral("%1 · %2, empezado el %3 a las %4.\n\n"
                       "Está %5: se descarta y no se puede deshacer.")
            .arg(m_tree.path(p->folderId), fmt::duration(p->studiedSec), fmt::shortDate(p->day),
                 QDateTime::fromSecsSinceEpoch(p->startedAt).time().toString("HH:mm"),
                 running ? QStringLiteral("en curso") : QStringLiteral("en pausa")));
    QPushButton* del = box.addButton(QStringLiteral("Borrar"), QMessageBox::DestructiveRole);
    box.addButton(QStringLiteral("Cancelar"), QMessageBox::RejectRole);
    win::applyChrome(&box);
    box.exec();
    if (box.clickedButton() != del) return;

    if (running) m_session->discardCurrent();        // el actual (corriendo o pausado)
    else m_session->deleteParked(id);                 // en pausa por cambio de actividad
    reloadGrid();
    toast(QStringLiteral("Pomodoro borrado"));
}

// La jornada termina con el día: pasada la medianoche, cuando no hay nada en
// marcha, se cierra sola y lo que quedó pendiente pasa a ser tiempo inactivo.
void MainWindow::checkDayRollover()
{
    const QDate now = dayclock::today();
    // Si hay algo en marcha se espera a que termine (el pomodoro cuenta para el día en que empezó).
    if (m_sessionDay < now && !m_session->inProgress()) {
        m_session->closeDay(true);
        m_sessionDay = now;
        runDailyBackup();
        rebuildFolderMenu();
    }
    if (now != m_today) {
        const bool wasOnToday = m_grid->anchor() == m_today;
        m_today = now;
        m_grid->setToday(now);
        if (wasOnToday) m_grid->setAnchor(now);
        refreshBand();
        reloadGrid();
    }
    maybeShowDaySummary();
}

// Al terminar el día te cuenta cómo te fue (y cuántos recreos indebidos tomaste).
// Aparece la próxima vez que mirás la ventana, una sola vez por día.
void MainWindow::maybeShowDaySummary()
{
    if (m_dayCard && m_dayCard->isVisible()) return;   // primero la tarjeta del día
    showDayCard(false, false);        // Mejoras 2.0: el resumen va en la tarjeta del día (sobre la app)
    if (!m_dayCard || !m_dayCard->isVisible()) maybeShowMonthSummary();   // M44
}

// Mejoras 2.0: la tarjeta del día, sobre la ventana (saludo y/o resumen del
// día anterior, racha y comodines, objetivo y con qué actividad arrancás).
void MainWindow::showDayCard(bool startup, bool force)
{
    if ((m_dayCard && m_dayCard->isVisible()) || m_docked || isMinimized()) return;
    if (!isVisible() && !startup) return;
    const bool full = force || Greeting::shouldShow(*m_db);
    if (!full && !Greeting::summaryPending(*m_db)) return;
    if (m_overlay != Overlay::None) showOverlay(Overlay::None);
    m_dayCard = new Greeting(m_db, full, this);
    auto setAct = [this] {
        if (!m_dayCard) return;
        const qint64 f = m_session->folderId();
        m_dayCard->setActivity(m_tree.find(f) ? m_tree.path(f) : QString(), ActivitiesWidget::colorsFor(m_db, m_tree).value(f));
    };
    setAct();
    connect(m_dayCard, &Greeting::activityMenuRequested, this, [this, setAct](const QPoint& pos) {
        FolderMenu menu(this);
        menu.rebuild(m_tree, m_session->folderId(), {}, ActivitiesWidget::colorsFor(m_db, m_tree));
        connect(&menu, &FolderMenu::folderChosen, this, [this, setAct](qint64 f) {
            m_session->setFolderId(f);
            m_db->setSetting("last_folder", f);
            m_activityConfirmed = m_today;
            rebuildFolderMenu();
            refreshDeck();
            setAct();
        });
        menu.exec(pos);
    });
    connect(m_dayCard, &Greeting::accepted, this, [this, full] {
        m_activityConfirmed = m_today;
        refreshDeck();
        if (full) QTimer::singleShot(80, this, [this] { openGoalPanel(m_today); });
        QTimer::singleShot(400, this, &MainWindow::maybeShowMonthSummary);
    });
    connect(m_dayCard, &Greeting::declined, this, [this, startup, full] {
        // Al prender la PC, "Ahora no" cierra el programa (como antes); si no, solo la tarjeta.
        if (startup && full) { quitApp(); return; }
        QTimer::singleShot(400, this, &MainWindow::maybeShowMonthSummary);
    });
    if (!isVisible()) show();
    m_dayCard->popIn();
    logStart(full ? QStringLiteral("tarjeta del día: saludo mostrado") : QStringLiteral("tarjeta del día: resumen mostrado"));
}

// M44: al empezar un mes nuevo, una tarjetita con cómo te fue en el anterior.
void MainWindow::maybeShowMonthSummary()
{
    if (!isVisible() || m_docked || isMinimized()) return;
    if (!m_db->setting("ms_month", 1).toBool()) return;
    const QDate prevStart = QDate(m_today.year(), m_today.month(), 1).addMonths(-1);
    const QString key = prevStart.toString(QStringLiteral("yyyy-MM"));
    if (m_db->setting("summary/month_shown").toString() >= key) return;
    m_db->setSetting("summary/month_shown", key);
    const QDate prevEnd = prevStart.addMonths(1).addDays(-1);
    const auto byDay = stats::studyByDay(*m_db, prevStart, prevEnd, nullptr);
    qint64 total = 0, best = 0;
    int days = 0;
    QDate bestDay;
    for (auto it = byDay.cbegin(); it != byDay.cend(); ++it) {
        total += it.value();
        if (it.value() > 0) ++days;
        if (it.value() > best) { best = it.value(); bestDay = it.key(); }
    }
    if (total <= 0) return;   // el mes pasado no usaste la app: nada que contar
    qint64 before = 0;
    for (qint64 v : stats::studyByDay(*m_db, prevStart.addMonths(-1), prevStart.addDays(-1), nullptr)) before += v;
    const auto perFolder = m_tree.rollUp(m_db->studyByFolder(prevStart, prevEnd));
    qint64 topId = 0, topSec = 0;
    for (qint64 id : m_tree.children(0))
        if (perFolder.value(id) > topSec) { topSec = perFolder.value(id); topId = id; }

    QStringList lines;
    lines << QStringLiteral("Sumaste %1 en %2 %3").arg(fmt::hours(total)).arg(days).arg(days == 1 ? "día" : "días");
    if (before > 0) {
        const int pct = int(std::lround(100.0 * (total - before) / before));
        lines << (pct >= 0 ? QStringLiteral("%1 % más que el mes anterior").arg(pct)
                           : QStringLiteral("%1 % menos que el mes anterior").arg(-pct));
    }
    if (topId && m_tree.find(topId))
        lines << QStringLiteral("Lo que más %1: %2 (%3)").arg(kinds::of(m_tree, topId).past, m_tree.find(topId)->name, fmt::hours(topSec));
    if (bestDay.isValid()) lines << QStringLiteral("Tu mejor día: %1 (%2)").arg(fmt::hours(best), fmt::shortDate(bestDay));
    QMessageBox box(this);
    box.setWindowTitle(QStringLiteral("Resumen del mes"));
    box.setText(QStringLiteral("<b>%1</b>").arg(fmt::monthYear(prevStart)));
    box.setInformativeText(lines.join(QLatin1Char('\n')));
    box.setStandardButtons(QMessageBox::Ok);
    win::applyChrome(&box);
    box.exec();
}

// ===========================================================================
// Ventana: arrastre, borde, bandeja
// ===========================================================================
void MainWindow::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton && !isFullScreen()) {
        m_dragging = true;
        m_dragOffset = e->globalPosition().toPoint() - frameGeometry().topLeft();
    }
}

void MainWindow::mouseMoveEvent(QMouseEvent* e)
{
    if (m_dragging) move(e->globalPosition().toPoint() - m_dragOffset);
}

void MainWindow::mouseReleaseEvent(QMouseEvent* e)
{
    if (!m_dragging) return;
    m_dragging = false;
    m_db->setSetting("window_pos", pos());

    // Si soltaste la ventana contra un borde de la pantalla, se esconde ahí.
    QScreen* scr = QGuiApplication::screenAt(e->globalPosition().toPoint());
    if (!scr) return;
    const QRect s = scr->geometry();
    const QPoint c = e->globalPosition().toPoint();
    constexpr int kEdge = 3;
    if (c.x() <= s.left() + kEdge)        dockTo(EdgeTab::Edge::Left);
    else if (c.x() >= s.right() - kEdge)  dockTo(EdgeTab::Edge::Right);
    else if (c.y() <= s.top() + kEdge)    dockTo(EdgeTab::Edge::Top);
    else if (c.y() >= s.bottom() - kEdge) dockTo(EdgeTab::Edge::Bottom);
}

void MainWindow::wheelEvent(QWheelEvent* e)
{
    if (!(e->modifiers() & Qt::ControlModifier) || m_overlay != Overlay::None) return;
    const int dir = e->angleDelta().y() < 0 ? 1 : -1;
    setZoom(GridWidget::Zoom(qBound(0, int(m_grid->zoom()) + dir, 2)));
}

void MainWindow::dockToNearestEdge()
{
    if (isFullScreen()) toggleFullScreen();
    QScreen* scr = screen() ? screen() : QGuiApplication::primaryScreen();
    const QRect s = scr->availableGeometry();
    const QRect g = frameGeometry();
    const int dl = g.left() - s.left(), dr = s.right() - g.right();
    const int dt = g.top() - s.top(), db = s.bottom() - g.bottom();
    const int m = qMin(qMin(dl, dr), qMin(dt, db));
    if (m == dl)      dockTo(EdgeTab::Edge::Left);
    else if (m == dr) dockTo(EdgeTab::Edge::Right);
    else if (m == dt) dockTo(EdgeTab::Edge::Top);
    else              dockTo(EdgeTab::Edge::Bottom);
}

void MainWindow::dockTo(EdgeTab::Edge edge)
{
    QScreen* scr = screen() ? screen() : QGuiApplication::primaryScreen();
    const QRect s = scr->geometry();
    const QPoint c = frameGeometry().center();
    const bool vertical = edge == EdgeTab::Edge::Left || edge == EdgeTab::Edge::Right;
    m_edgeTab->attach(edge, s, vertical ? c.y() : c.x());
    m_docked = true;
    setEdgeCursor({});

    // Se desliza hacia el borde mientras se desvanece; recién ahí aparece la pestañita.
    if (m_anim) m_anim->stop();
    if (m_dockAnim) m_dockAnim->stop();
    const QRect from = geometry();
    auto* group = new QParallelAnimationGroup(this);
    auto* slide = new QPropertyAnimation(this, "geometry", group);
    slide->setDuration(190);
    slide->setEasingCurve(QEasingCurve::InCubic);
    slide->setStartValue(from);
    slide->setEndValue(offscreenRect(from, edge, s));
    auto* fade = new QPropertyAnimation(this, "windowOpacity", group);
    fade->setDuration(190);
    fade->setStartValue(1.0);
    fade->setEndValue(0.0);
    group->addAnimation(slide);
    group->addAnimation(fade);
    connect(group, &QAbstractAnimation::finished, this, [this, from] {
        hide();
        setWindowOpacity(1.0);
        setGeometry(from);
        m_edgeTab->show();
        m_edgeTab->raise();
    });
    m_dockAnim = group;
    group->start(QAbstractAnimation::DeleteWhenStopped);
}

QRect MainWindow::offscreenRect(const QRect& r, EdgeTab::Edge edge, const QRect& screen) const
{
    QRect out = r;
    switch (edge) {
    case EdgeTab::Edge::Left:   out.moveRight(screen.left() - 1); break;
    case EdgeTab::Edge::Right:  out.moveLeft(screen.right() + 1); break;
    case EdgeTab::Edge::Top:    out.moveBottom(screen.top() - 1); break;
    case EdgeTab::Edge::Bottom: out.moveTop(screen.bottom() + 1); break;
    }
    return out;
}

void MainWindow::undock()
{
    if (!m_docked) return;
    m_docked = false;
    m_edgeTab->hide();

    QScreen* scr = m_edgeTab->screen() ? m_edgeTab->screen() : QGuiApplication::primaryScreen();
    const QRect s = scr->availableGeometry();
    const QPoint tab = m_edgeTab->geometry().center();
    QRect g(QPoint(), size());
    constexpr int m = 8;
    switch (m_edgeTab->edge()) {
    case EdgeTab::Edge::Left:   g.moveLeft(s.left() + m);    g.moveTop(tab.y() - g.height() / 2); break;
    case EdgeTab::Edge::Right:  g.moveRight(s.right() - m);  g.moveTop(tab.y() - g.height() / 2); break;
    case EdgeTab::Edge::Top:    g.moveTop(s.top() + m);      g.moveLeft(tab.x() - g.width() / 2); break;
    case EdgeTab::Edge::Bottom: g.moveBottom(s.bottom() - m); g.moveLeft(tab.x() - g.width() / 2); break;
    }
    g.moveLeft(qBound(s.left() + m, g.left(), s.right() - g.width() - m));
    g.moveTop(qBound(s.top() + m, g.top(), s.bottom() - g.height() - m));

    // Sale desde el borde, apareciendo.
    if (m_dockAnim) m_dockAnim->stop();
    const QRect from = offscreenRect(g, m_edgeTab->edge(), scr->geometry());
    setWindowOpacity(0.0);
    setGeometry(from);
    show();
    win::forceForeground(this, m_btnPin->isChecked());
    auto* group = new QParallelAnimationGroup(this);
    auto* slide = new QPropertyAnimation(this, "geometry", group);
    slide->setDuration(230);
    slide->setEasingCurve(QEasingCurve::OutCubic);
    slide->setStartValue(from);
    slide->setEndValue(g);
    auto* fade = new QPropertyAnimation(this, "windowOpacity", group);
    fade->setDuration(200);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    group->addAnimation(slide);
    group->addAnimation(fade);
    connect(group, &QAbstractAnimation::finished, this, [this, g] {
        setWindowOpacity(1.0);
        setGeometry(g);
        maybeShowDaySummary();
    });
    m_dockAnim = group;
    group->start(QAbstractAnimation::DeleteWhenStopped);
}

// Mejoras 2.0: notificación de Windows (con su propio sonido) de respaldo.
void MainWindow::notifyWindows(const QString& title, const QString& text)
{
    if (!m_tray || !m_db->setting("notify_toast", 1).toBool()) return;
    m_tray->showMessage(title, text, QSystemTrayIcon::Information, 6000);
}

void MainWindow::bringToFront(bool takeFocus)
{
    if (!takeFocus) m_keyGuardUntil = QDateTime::currentMSecsSinceEpoch() + 4000;   // Mejoras 5.0: las teclas sueltas no valen justo después de un aviso automático
    // M9: si estás en pantalla completa (juego, presentación, video), no se
    // mete adelante: avisa en la bandeja y titila en la barra de tareas.
    if (m_db->setting("quiet_fullscreen", 1).toBool() && sysint::userBusy() && !isActiveWindow()) {
        if (m_tray) m_tray->showMessage(QStringLiteral("UltimateTracker"),
                                        m_session->state() == SessionController::State::BreakOver
                                            ? QStringLiteral("Terminó el recreo")
                                            : QStringLiteral("Terminó el pomodoro"),
                                        QSystemTrayIcon::Information, 4000);
        QApplication::alert(this);
        return;
    }
    if (m_docked) {
        undock();
        return;
    }
    if (isMinimized()) showNormal();
    show();
    win::forceForeground(this, m_btnPin->isChecked(), takeFocus);
    QApplication::alert(this);
}

// M16: tamaño de los cuadraditos (uniforme / solo ancho / proporcional completo)
void MainWindow::applySizeMode(GridWidget::SizeMode mode, bool announce)
{
    static const char* names[] = {"Tamaño: todos iguales", "Tamaño: proporcional solo a lo ancho",
                                  "Tamaño: proporcional completo"};
    m_grid->setSizeMode(mode);
    m_db->setSetting("size_mode", int(mode));
    m_btnProportional->setVisible(false);   // Mejoras 5.0: ya no va en la barra
    m_btnProportional->setChecked(mode != GridWidget::SizeMode::Uniform);
    if (announce) toast(QString::fromUtf8(names[int(mode)]));
}

// M19: mini reproductor flotante (recuerda dónde lo dejaste y si estaba abierto).
void MainWindow::toggleMini()
{
    if (!m_mini) {
        m_mini = new MiniPlayer(nullptr);
        connect(this, &QObject::destroyed, m_mini, &QObject::deleteLater);
        connect(m_mini, &MiniPlayer::playClicked, this, [this] {
            if (m_session->state() == SessionController::State::Paused) m_session->resume();
            else m_session->start();
        });
        connect(m_mini, &MiniPlayer::pauseClicked, m_session, &SessionController::pause);
        connect(m_mini, &MiniPlayer::endPomodoroClicked, m_session, &SessionController::endPomodoro);
        connect(m_mini, &MiniPlayer::startBreakClicked, m_session, &SessionController::startBreak);
        connect(m_mini, &MiniPlayer::skipBreakClicked, m_session, &SessionController::skipBreak);
        connect(m_mini, &MiniPlayer::endBreakClicked, m_session, &SessionController::endBreakEarly);
        connect(m_mini, &MiniPlayer::silenceClicked, m_session, &SessionController::silenceAlarm);
        connect(m_mini, &MiniPlayer::openAppClicked, this, [this] { bringToFront(); });
        connect(m_mini, &MiniPlayer::moved, this, [this](const QPoint& pos) { m_db->setSetting("mini_pos", pos); });
        connect(m_mini, &MiniPlayer::closed, this, [this] { m_db->setSetting("mini_open", 0); });
        const QPoint saved = m_db->setting("mini_pos").toPoint();
        if (!saved.isNull() && QGuiApplication::screenAt(saved + QPoint(20, 20))) {
            m_mini->move(saved);
        } else {
            QScreen* scr = screen() ? screen() : QGuiApplication::primaryScreen();
            const QRect a = scr->availableGeometry();
            m_mini->move(a.right() - m_mini->width() - 24, a.bottom() - m_mini->height() - 24);
        }
    }
    if (m_mini->isVisible()) {
        m_mini->hide();
        m_db->setSetting("mini_open", 0);
        return;
    }
    refreshDeck();
    m_mini->show();
    m_mini->raise();
    m_db->setSetting("mini_open", 1);
}

// M20: menú de pruebas (solo en modo desarrollador). Todo pasa en la copia.
QToolButton* MainWindow::buildDevButton(QWidget* bar)
{
    if (!devmode::active()) return nullptr;
    auto* b = new QToolButton(bar);
    b->setObjectName("DevButton");
    b->setText(QStringLiteral("🧪"));
    b->setToolTip(QStringLiteral("Modo desarrollador: herramientas de prueba (tus datos reales no se tocan)"));
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    auto* menu = new QMenu(b);
    menu->addAction(QStringLiteral("Completar pomodoro / recreo ya"), this, [this] {
        devmode::jump(qint64(m_session->remainingSec()) * 1000 + 300);
        m_session->tick();
    });
    menu->addAction(QStringLiteral("Arrancar y completar uno (5 s)"), this, [this] {
        if (!m_session->inProgress()) m_session->start();
        QTimer::singleShot(5000, this, [this] {
            if (m_session->state() == SessionController::State::Running) {
                devmode::jump(qint64(m_session->remainingSec()) * 1000 + 300);
                m_session->tick();
            }
        });
    });
    auto* speed = menu->addMenu(QStringLiteral("Velocidad del tiempo"));
    for (int x : {1, 10, 60, 300}) {
        QAction* a = speed->addAction(QStringLiteral("×%1").arg(x), this, [x] { devmode::setSpeed(x); });
        a->setCheckable(true);
        a->setChecked(int(devmode::speed()) == x);
        connect(speed, &QMenu::aboutToShow, a, [a, x] { a->setChecked(int(devmode::speed()) == x); });
    }
    menu->addSeparator();
    menu->addAction(QStringLiteral("Festejo: pomodoro"), this, [this] {
        celebrate(int(Celebration::Kind::Pomodoro), QStringLiteral("Pomodoro 08 completo"), QStringLiteral("25m"),
                  QStringLiteral("Prueba · 41h20 en total"));
    });
    menu->addAction(QStringLiteral("Festejo: objetivo cumplido"), this, [this] {
        celebrate(int(Celebration::Kind::Goal), QStringLiteral("Objetivo del día"), QStringLiteral("¡Cumplido!"),
                  QStringLiteral("3h20 estudiadas hoy"));
    });
    menu->addAction(QStringLiteral("Festejo: hito de horas"), this, [this] {
        celebrate(int(Celebration::Kind::Milestone), QStringLiteral("Hito alcanzado"), QStringLiteral("50 horas"),
                  QStringLiteral("Prueba"));
    });
    menu->addAction(QStringLiteral("Animación de completado en el último cuadradito"), this, [this] {
        const auto today = m_db->pomodorosBetween(m_today, m_today);
        if (today.isEmpty()) { toast(QStringLiteral("Hoy no hay pomodoros para animar")); return; }
        m_grid->markCompleted(today.last().id, 0);
    });
    menu->addAction(QStringLiteral("Sonidos: fin de pomodoro / logro / alarma 3 s"), this, [this] {
        m_sounds->playChime();
        QTimer::singleShot(1500, this, [this] { m_sounds->playAchievement(); });
        QTimer::singleShot(3500, this, [this] {
            m_sounds->startAlarm();
            QTimer::singleShot(3000, this, [this] { m_sounds->stopAlarm(); });
        });
    });
    menu->addAction(QStringLiteral("Ver el saludo de inicio"), this, [this] { showDayCard(false, true); });
    menu->addSeparator();
    menu->addAction(QStringLiteral("Volver a copiar mis datos reales (reinicia)"), this, &MainWindow::restartInPlace);
    menu->addAction(QStringLiteral("Salir del modo desarrollador (reinicia)"), this, [this] {
        devmode::setEnabledFlag(qApp->property("dataDir").toString(), false);
        restartInPlace();
    });
    connect(b, &QToolButton::clicked, this, [b, menu] { menu->popup(b->mapToGlobal(QPoint(0, b->height()))); });
    return b;
}

void MainWindow::applySoundSettings()
{
    m_sounds->configure(m_db->setting("sound_chime", 0).toInt(), m_db->setting("sound_achievement", 0).toInt(),
                        m_db->setting("sound_alarm", 0).toInt(), m_db->setting("sound_volume", 100).toInt());
}

void MainWindow::applySystemSettings()
{
    sysint::setAutostart(m_db->setting("autostart", 0).toBool());   // B2: apagado para la gente nueva
    // B2-4: la tarea que la abre al desbloquear o despertar la PC va con el saludo.
    // Solo se toca si cambió algo (prendido/apagado o dónde está el .exe).
    if (!devmode::active()) {
        const bool wantWake = m_db->setting("greeting", 0).toBool();
        const QString want = wantWake ? QCoreApplication::applicationFilePath() : QString();
        if (m_db->setting("wake_task").toString() != want) {
            if (sysint::setWakeTask(wantWake) || !wantWake) m_db->setSetting("wake_task", want);
        }
    }
    const bool wantHotkey = m_db->setting("hotkey", 1).toBool();
    const bool ok = m_hotkey->setEnabled(wantHotkey);
#ifdef Q_OS_WIN
    if (!ok && wantHotkey) toast(QStringLiteral("Otra app ya usa Ctrl + Alt + P: el atajo global no está activo"));
#else
    Q_UNUSED(ok);
#endif
}

void MainWindow::runDailyBackup()
{
    if (!m_db->setting("backup", 1).toBool() || devmode::active()) return;   // la copia de prueba no se respalda
    sysint::dailyBackup(*m_db, qApp->property("dataDir").toString(), m_db->setting("backup_dir").toString());
}

// Mejoras 3.0: registro de por qué se abrió (o no) al despertar la PC: arranque.log,
// junto a la base. Sirve para ver qué pasó si un día no saluda.
void MainWindow::logStart(const QString& line)
{
    QFile f(QDir(QFileInfo(m_db->handle().databaseName()).absolutePath()).filePath(QStringLiteral("arranque.log")));
    if (f.size() > 200 * 1024) f.remove();
    if (!f.open(QIODevice::Append | QIODevice::Text)) return;
    QTextStream(&f) << QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")) << "  " << line << "\n";
}

void MainWindow::onWake()
{
    checkDayRollover();   // por si el día cambió mientras dormía
    if (m_dayCard && m_dayCard->isVisible()) { logStart(QStringLiteral("despertar: la tarjeta ya está a la vista")); return; }
    if (!Greeting::shouldShow(*m_db)) {
        logStart(m_db->setting("greeting", 0).toBool() ? QStringLiteral("despertar: hoy ya saludó, no hace nada")
                                                       : QStringLiteral("despertar: el saludo está apagado en Ajustes › Sistema"));
        return;
    }
    // Con la sesión bloqueada no tiene sentido mostrarse: al desbloquear llega otro aviso.
    if (m_wake->locked()) { logStart(QStringLiteral("despertar: sesión bloqueada, espera al desbloqueo")); return; }
    // Se muestra sí o sí: aunque esté minimizada, en la bandeja, escondida contra
    // el borde o haya algo en pantalla completa (es el saludo del día).
    if (m_docked) undock();
    if (isMinimized()) showNormal();
    show();
    win::forceForeground(this, m_btnPin->isChecked());
    showDayCard(false, false);
    logStart(m_dayCard && m_dayCard->isVisible() ? QStringLiteral("despertar: saludo mostrado")
                                                 : QStringLiteral("despertar: NO se pudo mostrar el saludo"));
}

void MainWindow::togglePin(bool on)
{
    win::setTopmost(this, on);
    m_db->setSetting("pinned", on ? 1 : 0);
}

// ===========================================================================
// Meta del día (M7)
// ===========================================================================
void MainWindow::openGoalPanel(const QDate& day)
{
    if (!m_goalPanel) {
        m_goalPanel = new GoalPanel(this);
        m_goalPanel->hide();
        m_goalPanel->setComboStyle(m_db->setting("goal_input", "buttons").toString()); m_goalPanel->setGoalStyle(m_db->setting("goal_style", "pomodoros").toString());
        connect(m_goalPanel, &GoalPanel::closeRequested, this, &MainWindow::closeGoalPanel);
        connect(m_goalPanel, &GoalPanel::notepadRequested, this, [this] {
            if (m_notePadOpen) closeNotePad(); else { openNotePad(m_goalPanel->day()); m_notePad->showTab(0); m_notePad->focusNote(); }
        });
        connect(m_goalPanel, &GoalPanel::libretaRequested, this, [this] { toggleLibreta(); });
        connect(m_goalPanel, &GoalPanel::dayTitleEdited, this, [this](const QDate& d, const QString& t) {
            m_db->setDayTitle(d, t);
            refreshBand();
            reloadGrid();
        });
        connect(m_goalPanel, &GoalPanel::dayNoteEdited, this, [this](const QDate& d, const QString& t) { m_db->setDayNote(d, t); });
        connect(m_goalPanel, &GoalPanel::dayMoodChanged, this, [this](const QDate& d, int v) { m_db->setDayMood(d, v); });
        connect(m_goalPanel, &GoalPanel::saveRequested, this,
                [this](const QDate& d, const QString& title, const QString& spec, int weekdays) {
            const auto before = m_db->goals();   // M40: para deshacer
            goals::save(*m_db, d, title, spec, weekdays);
            if (d == m_today) m_db->setSetting("goal_done/" + fmt::dayKey(d), QString());
            preloadFromGoal();
            reloadGrid();
            openGoalPanel(d);   // recarga el panel con lo guardado
            toastAction(weekdays ? QStringLiteral("Objetivo guardado (se repite)") : QStringLiteral("Objetivo guardado"),
                        QStringLiteral("Deshacer"), [this, before, d] { undoGoals(before, d); });
        });
        connect(m_goalPanel, &GoalPanel::removeDayRequested, this, [this](const QDate& d) {
            const auto before = m_db->goals();
            goals::removeDay(*m_db, d);
            reloadGrid();
            openGoalPanel(d);
            toastAction(QStringLiteral("Objetivo quitado de este día"), QStringLiteral("Deshacer"),
                        [this, before, d] { undoGoals(before, d); });
        });
        connect(m_goalPanel, &GoalPanel::removeFromDayRequested, this, [this](const QDate& d) {
            const auto before = m_db->goals();
            goals::removeFromDay(*m_db, d);
            reloadGrid();
            openGoalPanel(d);
            toastAction(QStringLiteral("Objetivo quitado desde este día"), QStringLiteral("Deshacer"),
                        [this, before, d] { undoGoals(before, d); });
        });
    }
    const bool wasOpen = m_goalPanel->isVisible();
    m_goalPanel->setActivities(m_tree, ActivitiesWidget::colorsFor(m_db, m_tree));   // B2
    m_goalPanel->setBreakSec(goals::breakSecFor(*m_db, m_session->breakSec()), m_db->setting("goal_break_source", 0).toInt() == 1);
    m_goalPanel->load(day, goals::resolve(m_db->goals(), day), m_db->dayTitle(day),
                      m_db->setting("work_min", 25).toInt(), day == m_today);
    { const auto prev = goals::resolve(m_db->goals(), day.addDays(-1)); m_goalPanel->setPreviousSpec(prev ? prev->spec : QString()); }
    { const auto dy = m_db->dayDiary(day); m_goalPanel->setDiary(dy.note, dy.mood); }
    m_goalPanel->setNotepadMode(m_db->setting("notepad_on", 1).toBool());
    if (m_notePadOpen) {
        if (m_notePad && m_notePad->tab() == 1) { /* la libreta no depende del día */ }
        else if (m_db->setting("notepad_on", 1).toBool()) openNotePad(day); else closeNotePad(false);
    }
    if (!wasOpen) placeGoalPanel(true, true);
    refreshGoals();   // con el panel visible, también carga su progreso
}

void MainWindow::closeGoalPanel()
{
    if (m_goalPanel && m_goalPanel->isVisible()) { m_goalPanel->flushDiary(); closeNotePad(); placeGoalPanel(false, true); }
}

// Mejoras 4.1: el anotador se despliega a la izquierda del panel del objetivo (sale de atrás).
void MainWindow::openNotePad(const QDate& day)
{
    if (!m_notePad) {
        m_notePad = new NotePad(m_db, this);   // ventanita propia (aleta), con la principal de dueña
        m_notePad->hide();
        connect(m_notePad, &NotePad::closeRequested, this, [this] { closeNotePad(); });
        m_notePad->setExpanded(m_db->setting("notepad_expanded", 0).toBool());   // Mejoras 7.0
        connect(m_notePad, &NotePad::expandedChanged, this, [this](bool on) {
            m_db->setSetting("notepad_expanded", on ? 1 : 0);
            if (m_notePadOpen) placeNotePad(true, true);
        });
        connect(m_notePad, &NotePad::noteEdited, this, [this](const QDate& d, const QString& t) { m_db->setDayNote(d, t); });
        connect(m_notePad, &NotePad::moodChanged, this, [this](const QDate& d, int v) { m_db->setDayMood(d, v); });
    }
    const auto dy = m_db->dayDiary(day);
    m_notePad->setDay(day, dy.note, dy.mood, day == m_today);
    const bool wasOpen = m_notePadOpen;
    m_notePadOpen = true;
    if (m_goalPanel) m_goalPanel->setNotepadOpen(true);
    if (!wasOpen) { placeNotePad(true, true); m_notePad->focusNote(); }
}

// Mejoras 6.0: la libreta (páginas permanentes) vive en la misma aleta, solapa «Libreta».
void MainWindow::toggleLibreta()
{
    if (m_notePadOpen && m_notePad && m_notePad->tab() == 1) { closeNotePad(); return; }
    openNotePad(m_grid->anchor());
    m_notePad->showTab(1);
    m_notePad->focusCurrent();
}

// El anotador del día (solapa «Diario») sin pasar por el panel del objetivo.
void MainWindow::toggleDiary()
{
    if (m_notePadOpen && m_notePad && m_notePad->tab() == 0) { closeNotePad(); return; }
    openNotePad(m_goalPanel && m_goalPanel->isVisible() ? m_goalPanel->day() : m_grid->anchor());
    m_notePad->showTab(0);
    m_notePad->focusNote();
}

void MainWindow::closeNotePad(bool animate)
{
    if (!m_notePad || !m_notePadOpen) return;
    m_notePad->flush();
    m_notePadOpen = false;
    if (m_goalPanel) m_goalPanel->setNotepadOpen(false);
    placeNotePad(false, animate);
}

// El anotador es una aleta: una ventanita pegada al borde derecho de la ventana que crece hacia
// afuera. Si la pantalla no deja lugar a la derecha, corre la ventana principal hacia la izquierda.
QRect MainWindow::notePadRect(int w) const
{
    const QRect g = geometry();
    // Mejoras 7.0: ampliada, la aleta también crece hacia abajo (como un bloc de notas)
    const QScreen* scr = screen();
    const QRect avail = scr ? scr->availableGeometry() : QRect(0, 0, 1920, 1080);
    int h = g.height();
    int top = g.top();
    if (m_notePad && m_notePad->expanded()) {
        h = qMin(avail.height(), qMax(h, 640));
        top = qBound(avail.top(), top, avail.bottom() + 1 - h);
    }
    return QRect(g.right() + 1, top, w, h);
}

void MainWindow::placeNotePad(bool open, bool animate)
{
    const int want = m_notePad && m_notePad->expanded() ? 680 : 300;
    const QScreen* scr = screen();
    const QRect avail = scr ? scr->availableGeometry() : QRect(0, 0, 1920, 1080);
    if (open && !m_notePad->isVisible() && !isFullScreen() && !isMaximized()) {
        const int overflow = geometry().right() + 1 + want - (avail.right() + 1);
        if (overflow > 0) move(qMax(avail.left(), x() - overflow), y());
    }
    int w = want;
    if (isFullScreen() || isMaximized() || geometry().right() + 1 + 200 > avail.right() + 1) {
        // sin lugar a la derecha: se apoya sobre la ventana, al lado del panel del objetivo
        const int gw = qMin(320, width() - 40);
        w = qMin(want, qMax(200, width() - gw - 120));
        const QPoint tl = mapToGlobal(QPoint(width() - 1 - gw - w + 1, m_titleBar ? m_titleBar->geometry().bottom() + 1 : 0));
        const QRect shown(tl, QSize(w, height() - (m_titleBar ? m_titleBar->geometry().bottom() + 1 : 0) - 1));
        if (m_noteAnim) m_noteAnim->stop();
        m_notePad->setGeometry(shown);
        m_notePad->setVisible(open);
        return;
    }
    w = qMin(want, avail.right() + 1 - (geometry().right() + 1));
    const QRect shown = notePadRect(w);
    QRect closed = shown; closed.setWidth(0);
    if (m_noteAnim) m_noteAnim->stop();
    if (!animate) {
        m_notePad->setGeometry(open ? shown : closed);
        m_notePad->setVisible(open);
        return;
    }
    if (open) { m_notePad->setGeometry(closed); m_notePad->show(); }
    m_noteAnim = new QPropertyAnimation(m_notePad, "geometry", this);
    m_noteAnim->setDuration(open ? 240 : 180);
    m_noteAnim->setEasingCurve(open ? QEasingCurve::OutCubic : QEasingCurve::InCubic);
    m_noteAnim->setStartValue(m_notePad->geometry());
    m_noteAnim->setEndValue(open ? shown : closed);
    if (!open) connect(m_noteAnim, &QPropertyAnimation::finished, m_notePad, &QWidget::hide);
    m_noteAnim->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::moveEvent(QMoveEvent* e)
{
    QWidget::moveEvent(e);
    if (m_notePad && m_notePadOpen && m_notePad->isVisible()) placeNotePad(true, false);
}

void MainWindow::hideEvent(QHideEvent* e)
{
    QWidget::hideEvent(e);
    if (m_notePad && m_notePad->isVisible()) m_notePad->hide();   // la aleta se va con la ventana (modo edge, minimizar…)
}

// Mejoras 4.1: al terminar la sesión se ofrece cargar cómo te fue (una vez; si ya lo cargaste, no).
void MainWindow::offerMood()
{
    if (!m_db->setting("mood_offer", 1).toBool()) return;
    if (m_db->dayDiary(m_today).mood > 0) return;
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("¿Cómo te fue hoy?"));
    auto* lay = new QVBoxLayout(&dlg);
    lay->setSpacing(10);
    lay->addWidget(new QLabel(QStringLiteral("¿Cómo te fue hoy? (1 mal · 5 excelente)"), &dlg));
    auto* mood = new MoodBar(&dlg);
    lay->addWidget(mood);
    auto* skip = new QPushButton(QStringLiteral("Ahora no"), &dlg);
    skip->setObjectName("GreetLater");
    skip->setAutoDefault(false);
    lay->addWidget(skip, 0, Qt::AlignRight);
    connect(skip, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(mood, &MoodBar::moodChanged, &dlg, [this, &dlg](int v) {
        m_db->setDayMood(m_today, v);
        QTimer::singleShot(350, &dlg, &QDialog::accept);
    });
    dlg.exec();
}

// El panel tapa la parte derecha (el reproductor) y entra deslizándose.
void MainWindow::placeGoalPanel(bool open, bool animate)
{
    const int w = qMin(320, width() - 40);
    const int top = m_titleBar ? m_titleBar->geometry().bottom() + 1 : 0;
    const QRect shown(width() - 1 - w, top, w, height() - top - 1);
    const QRect hidden = shown.translated(w + 2, 0);
    if (m_goalAnim) m_goalAnim->stop();
    m_goalPanel->raise();
    if (!animate) {
        m_goalPanel->setGeometry(open ? shown : hidden);
        m_goalPanel->setVisible(open);
        return;
    }
    if (open) {
        m_goalPanel->setGeometry(hidden);
        m_goalPanel->show();
    }
    m_goalAnim = new QPropertyAnimation(m_goalPanel, "geometry", this);
    m_goalAnim->setDuration(open ? 220 : 170);
    m_goalAnim->setEasingCurve(open ? QEasingCurve::OutCubic : QEasingCurve::InCubic);
    m_goalAnim->setStartValue(m_goalPanel->geometry());
    m_goalAnim->setEndValue(open ? shown : hidden);
    if (!open) connect(m_goalAnim, &QPropertyAnimation::finished, m_goalPanel, &QWidget::hide);
    m_goalAnim->start(QAbstractAnimation::DeleteWhenStopped);
}

// B2: lo estudiado ese día por actividad. Con `reserve`, el pomodoro que está
// corriendo cuenta como si ya estuviera hecho (B2-1 "reemplaza": ocupa su fantasma).
QHash<qint64, qint64> MainWindow::studiedByFolder(const QVector<Pomodoro>& dayPomos, bool reserve) const
{
    QHash<qint64, qint64> by;
    const auto cur = m_session->currentPomodoro();
    for (const Pomodoro& p : dayPomos) {
        qint64 sec = p.studiedSec;
        if (cur && p.id == cur->id) {
            sec = cur->studiedSec;
            if (reserve) sec = qMax<qint64>(sec, cur->plannedSec);
        }
        by[p.folderId] += sec;
    }
    return by;
}

void MainWindow::refreshGoals()
{
    const QVector<GoalRule> rules = m_db->goals();
    const int pomoMin = m_db->setting("work_min", 25).toInt();
    const bool merge = m_db->setting("goal_running", 0).toInt() == 1;   // B2-1
    m_grid->setGhostMerge(merge);
    const QDate from = m_grid->rangeStart(), to = m_grid->rangeEnd();
    QHash<QDate, QVector<Pomodoro>> byDay;
    for (const Pomodoro& p : m_db->pomodorosBetween(qMin(from, m_today), qMax(to, m_today))) byDay[p.day].append(p);
    QHash<QDate, QVector<GridWidget::Ghost>> ghosts;
    QHash<qint64, QString> realSeps;
    for (QDate d = from; d <= to; d = d.addDays(1)) {
        const auto r = goals::resolve(rules, d);
        if (!r) continue;
        const auto parsed = goals::parse(r->spec, pomoMin);
        if (!parsed.ok) continue;
        // M21 → B2: por tiempo acumulado y por actividad.
        const auto fills = goals::fillByActivity(parsed, studiedByFolder(byDay.value(d), d == m_today && !merge), m_tree);
        QVector<GridWidget::Ghost> left;
        // Mejoras 4.0 · 3: bolsa de minutos. Lo que ya se hizo "se come" el fantasma
        // que sigue: en vez de un pedazo gris tapado, el fantasma queda más corto
        // (8×25 con un primero de 30 → el segundo pasa a 20). Si lo que queda es
        // menos de 3 minutos no vale la pena un cuadradito y se descarta.
        // Mejoras 7.0: el resto se descuenta del final de la cola (4×25 con un primero de 40 → 25, 25, 10).
        const QVector<int> rem = goals::remainingBlocks(parsed, fills);
        // Barritas entre los ya hechos: cae antes del primer pomodoro que arranca con la meta
        // acumulada ≥ al borde del grupo (los de 29' o 22' no rompen la cuenta).
        QVector<bool> realBar(parsed.blocks.size(), false);
        if (!parsed.timeMode) {
            QVector<Pomodoro> real = byDay.value(d);
            std::sort(real.begin(), real.end(), [](const Pomodoro& a, const Pomodoro& b) { return a.startedAt < b.startedAt; });
            int edge = 0;                        // minutos acumulados al inicio del bloque i
            QVector<int> edgeAt(parsed.blocks.size(), 0);
            for (int i = 0; i < parsed.blocks.size(); ++i) { edgeAt[i] = edge; edge += parsed.blocks[i]; }
            double cum = 0;
            int nextBlock = 0;
            for (const Pomodoro& p : real) {
                while (nextBlock < parsed.blocks.size() && !parsed.sepBefore.value(nextBlock)) ++nextBlock;
                if (nextBlock >= parsed.blocks.size()) break;
                if (cum > 0 && cum + 0.5 >= edgeAt[nextBlock]) {
                    realBar[nextBlock] = true;
                    realSeps.insert(p.id, longBreakText(parsed, nextBlock));
                    ++nextBlock;
                }
                cum += p.studiedSec / 60.0;
            }
        }
        for (int i = 0; i < parsed.blocks.size(); ++i) {
            const int rest = rem[i];
            if (rest < 3) continue;
            const bool sp = parsed.sepBefore.value(i) && i > 0 && (!left.isEmpty() || !realBar[i]);
            left.append({rest, parsed.folders.value(i), 0.0, i, sp, sp ? longBreakText(parsed, i) : QString()});
        }
        if (!left.isEmpty()) ghosts.insert(d, left);
    }
    m_grid->setRealSeps(realSeps);
    m_grid->setGoalBlocks(ghosts);
    if (m_goalPanel && m_goalPanel->isVisible()) {
        const QDate d = m_goalPanel->day();
        QVector<Pomodoro> dp = byDay.value(d);
        if (d < qMin(from, m_today) || d > qMax(to, m_today)) dp = m_db->pomodorosBetween(d, d);
        GoalPanel::Progress pr;
        pr.done = int(dp.size());
        for (const Pomodoro& p : dp) pr.studiedSec += p.studiedSec;
        pr.byFolder = studiedByFolder(dp, d == m_today && !merge);   // igual que la grilla
        m_goalPanel->setProgress(pr);
    }
    updateObjectiveBand();
}

// M21: la barra muestra solo lo que escribiste en "¿Qué querés lograr hoy?" (o nada).
void MainWindow::updateObjectiveBand()
{
    if (!m_objectiveBtn || !m_grid) return;
    const QString title = m_db->dayTitle(m_grid->anchor());
    m_objectiveBtn->setProperty("empty", title.isEmpty());
    m_objectiveBtn->setIcon(title.isEmpty() ? QIcon() : icons::get(icons::Id::Goal, icons::Ink::Dim));
    m_objectiveBtn->style()->unpolish(m_objectiveBtn);
    m_objectiveBtn->style()->polish(m_objectiveBtn);
    m_objectiveBtn->setText(QFontMetrics(m_objectiveBtn->font())
                                .elidedText(title, Qt::ElideRight, qMax(80, m_objectiveBtn->width() - 30)));
}

void MainWindow::checkGoalReached()
{
    const QString key = "goal_done/" + fmt::dayKey(m_today);
    if (!m_db->setting(key).toString().isEmpty()) return;
    const auto r = goals::resolve(m_db->goals(), m_today);
    if (!r) return;
    const auto parsed = goals::parse(r->spec, m_db->setting("work_min", 25).toInt());
    if (!parsed.ok) return;
    QVector<Pomodoro> done;
    qint64 sec = 0;
    for (const Pomodoro& p : m_db->pomodorosBetween(m_today, m_today))
        if (p.status != PomoStatus::Running && p.status != PomoStatus::Parked) { done.append(p); sec += p.studiedSec; }
    // B2: con actividades, cada bloque tiene que estar hecho en la suya.
    if (!goals::allDone(goals::fillByActivity(parsed, studiedByFolder(done, false), m_tree))) return;
    m_db->setSetting(key, QDateTime::currentDateTime().toString(Qt::ISODate));
    toast(QStringLiteral("🎯 ¡Objetivo del día cumplido! %1").arg(fmt::duration(int(sec))));
    celebrate(int(Celebration::Kind::Goal), QStringLiteral("Objetivo del día"), QStringLiteral("¡Cumplido!"),
              QStringLiteral("%1 %2 hoy").arg(fmt::duration(int(sec)), todayKind().doneFem));
}

// Mejoras 3.0: el tipo (estudio, trabajo…) de lo que hiciste hoy; si hay mezcla, el neutro.
kinds::Kind MainWindow::todayKind() const
{
    QSet<qint64> ids;
    for (const Pomodoro& p : m_todayPomos) ids.insert(p.folderId);
    if (const auto cur = m_session->currentPomodoro()) ids.insert(cur->folderId);
    if (ids.isEmpty()) ids.insert(m_session->folderId());
    return kinds::common(m_tree, ids);
}

// M17: el próximo pomodoro viene cargado con la duración que pide el objetivo
// ("3x30 + 2x50" → los tres primeros de 30, después de 50).
void MainWindow::preloadFromGoal()
{
    if (m_session->state() == SessionController::State::Running ||
        m_session->state() == SessionController::State::Paused) return;
    const auto r = goals::resolve(m_db->goals(), m_today);
    if (!r) return;
    const auto parsed = goals::parse(r->spec, m_db->setting("work_min", 25).toInt());
    if (!parsed.ok || parsed.timeMode) return;   // por tiempo: queda la duración que uses
    const auto fills = goals::fillByActivity(parsed, studiedByFolder(m_db->pomodorosBetween(m_today, m_today), false), m_tree);
    // Mejoras 7.0: lo mismo que muestran los fantasmas (el resto se come el final de la cola),
    // así el próximo pomodoro dura lo que dura el próximo cuadradito punteado.
    const QVector<int> rem = goals::remainingBlocks(parsed, fills);
    // El próximo bloque: primero uno de la actividad elegida; si no, el primero que falte.
    int next = -1;
    for (int i = 0; i < rem.size(); ++i)
        if (rem[i] >= 3 && parsed.folders.value(i) > 0 && m_tree.subtree(parsed.folders[i]).contains(m_session->folderId())) { next = i; break; }
    if (next < 0)
        for (int i = 0; i < rem.size(); ++i) if (rem[i] >= 3) { next = i; break; }
    if (next < 0) return;
    const int left = rem[next];
    m_session->setWorkSec(left * 60);
    // B2: si el bloque es de una actividad, también la deja elegida (sin dejar nada en pausa).
    const qint64 f = parsed.folders.value(next);
    if (f > 0 && m_tree.contains(f) && !m_tree.subtree(f).contains(m_session->folderId()) && !m_session->switchWouldPark(f)) {
        m_session->setFolderId(f);
        m_db->setSetting("last_folder", f);
        rebuildFolderMenu();
    }
    refreshDeck();
}

void MainWindow::showDayMenu(const QDate& day, const QPoint& globalPos, int ghostMinutes, qint64 ghostFolder)
{
    QMenu menu(this);
    const auto r = goals::resolve(m_db->goals(), day);
    const bool has = r && !r->spec.isEmpty();
    menu.addAction(icons::get(icons::Id::Goal),
                   has ? QStringLiteral("Objetivo: %1…").arg(goals::describe(r->spec)) : QStringLiteral("Poner objetivo…"),
                   this, [this, day] { openGoalPanel(day); });
    if (m_grid->zoom() != GridWidget::Zoom::Day)
        menu.addAction(QStringLiteral("Ver día"), this, [this, day] {
            m_grid->setAnchor(day);
            setZoom(GridWidget::Zoom::Day);
        });
    menu.addAction(QStringLiteral("Agregar a la rutina…"), this, [this, day] { editRoutineEvent(0, day); });   // Mejoras 6.0
    if (day <= m_today)
        menu.addAction(ghostMinutes > 0 ? QStringLiteral("Marcar este pomodoro (%1) como hecho…").arg(fmt::duration(ghostMinutes * 60))
                                        : QStringLiteral("Marcar un pomodoro como hecho…"),
                       this, [this, day, ghostMinutes, ghostFolder] { markManual(day, ghostMinutes, ghostFolder); });
    menu.exec(globalPos);
}

// Mejoras 4.0 · 1: un pomodoro que se hizo pero no se cronometró. Cuenta igual
// que los demás (horas y racha) y se distingue con una marquita "manual".
void MainWindow::markManual(const QDate& day, int minutes, qint64 folder)
{
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Marcar pomodoro como hecho"));
    auto* form = new QFormLayout(&dlg);
    auto* who = new QComboBox(&dlg);
    int cur = 0;
    for (const Folder& f : m_tree.all()) {
        who->addItem(m_tree.path(f.id), f.id);
        if (f.id == (folder > 0 ? folder : m_session->folderId())) cur = who->count() - 1;
    }
    who->setCurrentIndex(cur);
    auto* mins = new QSpinBox(&dlg);
    mins->setRange(1, 600);
    mins->setSuffix(QStringLiteral(" min"));
    mins->setValue(minutes > 0 ? minutes : m_db->setting("work_min", 25).toInt());   // Mejoras 5.0: la duración del fantasma tocado
    auto* at = new QTimeEdit(&dlg);
    at->setDisplayFormat(QStringLiteral("HH:mm"));
    // Hoy: termina ahora. Otro día: a media mañana, que se puede cambiar.
    at->setTime(day == m_today ? QTime::currentTime().addSecs(-mins->value() * 60) : QTime(10, 0));
    form->addRow(QStringLiteral("Actividad"), who);
    form->addRow(QStringLiteral("Duración"), mins);
    form->addRow(QStringLiteral("Empezó a las"), at);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    bb->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Marcar"));
    bb->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Cancelar"));
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);
    win::applyChrome(&dlg);
    if (dlg.exec() != QDialog::Accepted) return;

    Pomodoro p;
    p.folderId = who->currentData().toLongLong();
    p.day = day;
    p.startedAt = QDateTime(day, at->time()).toSecsSinceEpoch();
    p.plannedSec = p.studiedSec = mins->value() * 60;
    p.endedAt = p.startedAt + p.studiedSec;
    p.status = PomoStatus::Completed;
    p.manual = true;
    const qint64 id = m_db->insertPomodoro(p);
    if (id <= 0) { toast(QStringLiteral("No se pudo guardar el pomodoro")); return; }
    reloadGrid();
    toastAction(QStringLiteral("Pomodoro marcado: %1 · %2").arg(m_tree.path(p.folderId), fmt::duration(p.studiedSec)),
                QStringLiteral("Deshacer"), [this, id] { m_db->deletePomodoro(id); reloadGrid(); });
}

void MainWindow::celebrate(int kind, const QString& kicker, const QString& title, const QString& subtitle)
{
    if (!m_db->setting("celebrations", 1).toBool()) {
        if (kind != int(Celebration::Kind::Pomodoro)) m_sounds->playAchievement();
        return;
    }
    const bool scheduled = m_pendingCelebration.kind >= 0;
    if (kind > m_pendingCelebration.kind) m_pendingCelebration = {kind, kicker, title, subtitle};
    if (scheduled) return;
    QTimer::singleShot(60, this, [this] {
        const PendingCelebration c = m_pendingCelebration;
        m_pendingCelebration = {};
        if (!m_celebration) m_celebration = new Celebration(this);
        if (c.kind != int(Celebration::Kind::Pomodoro)) m_sounds->playAchievement();
        m_celebration->play(Celebration::Kind(c.kind), c.kicker, c.title, c.subtitle);
    });
}

void MainWindow::toast(const QString& text)
{
    PendingToast pt{text.toHtmlEscaped(), 4000, nullptr};
    if (m_toastShowing) { for (const PendingToast& q : m_toastQueue) if (q.html == pt.html) return; if (m_toastQueue.size() >= 3) m_toastQueue.removeFirst(); m_toastQueue.append(pt); return; }
    m_toastQueue.prepend(pt);
    showNextToast();   // Mejoras 5.0: los avisos simples duran menos; los que traen "Deshacer", más
}

// Abajo al centro de la ventana, por encima del campo "Nueva actividad".
void MainWindow::placeFloatToast()
{
    QLabel* t = m_floatToast;
    const QSize sz(qMin(width() - 32, t->sizeHint().width() + 28), t->sizeHint().height() + 6);
    t->setGeometry((width() - sz.width()) / 2, height() - sz.height() - 98, sz.width(), sz.height());
    t->raise();
}

void MainWindow::showToastHtml(const QString& html, int ms, std::function<void()> action)
{
    PendingToast pt{html, ms, std::move(action)};
    if (m_toastShowing) {
        for (const PendingToast& q : m_toastQueue) if (q.html == html) return;   // el mismo aviso no se repite
        if (m_toastQueue.size() >= 3) m_toastQueue.removeFirst();
        m_toastQueue.append(std::move(pt));
        return;
    }
    m_toastQueue.prepend(std::move(pt));
    showNextToast();
}

void MainWindow::showNextToast()
{
    if (m_toastQueue.isEmpty()) return;
    const PendingToast pt = m_toastQueue.takeFirst();
    m_toastAction = pt.action;
    m_toastShowing = true;
    const bool floating = m_overlay != Overlay::None;
    QLabel* t = floating ? m_floatToast : m_toast;
    (floating ? m_toast : m_floatToast)->hide();
    t->setText(pt.html);
    t->adjustSize();
    if (floating) placeFloatToast();
    t->show();
    m_toastTimer.start(pt.ms);
}

void MainWindow::toastAction(const QString& text, const QString& action, std::function<void()> fn)
{
    // M32: sin color fijo en el enlace: toma el del tema (antes quedaba invisible al pasar a claro).
    showToastHtml(QStringLiteral("%1 &nbsp;·&nbsp; <a href=\"act\" style=\"text-decoration:none; font-weight:600\">%2</a>")
                      .arg(text.toHtmlEscaped(), action.toHtmlEscaped()), 8000, std::move(fn));
}

void MainWindow::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    if (m_notePad && m_notePadOpen && !m_notePad->isVisible()) placeNotePad(true, false);
    if (m_firstShow) {
        m_firstShow = false;
        win::applyChrome(this);
        win::enableMinimize(this);
        m_wake->attach(quintptr(winId()));
        if (m_db->setting("pinned", 0).toBool()) m_btnPin->setChecked(true);
        QTimer::singleShot(400, this, &MainWindow::maybeShowDaySummary);
        // Mejoras 2.0: la primera vez, el mini tutorial (después de la tarjeta del día, si hay).
        if (!m_db->setting("tutorial/done").toBool()) {
            auto* wait = new QTimer(this);
            wait->setInterval(900);
            connect(wait, &QTimer::timeout, this, [this, wait] {
                if (!isVisible() || m_docked || isMinimized()) return;
                if (m_dayCard && m_dayCard->isVisible()) return;   // espera a que la cierres
                wait->deleteLater();
                if (!m_db->setting("tutorial/done").toBool()) startTour();
            });
            wait->start();
        }
    }
}

void MainWindow::closeEvent(QCloseEvent* e)
{
    // Mejoras 7.0: con un pomodoro, pausa o recreo en marcha —o con «Seguir en segundo plano»
    // prendido (por defecto)— cerrar la ventana la manda a la bandeja. Solo ⋯ › Salir (o el menú
    // de la bandeja) cierra de verdad.
    const bool keep = m_session->inProgress() || m_db->setting("close_to_tray", 1).toBool();
    if (keep && m_tray && !m_quitting && !qApp->isSavingSession()) {
        e->ignore();
        hide();
        if (!m_trayHintShown) {
            m_trayHintShown = true;
            m_tray->showMessage(QStringLiteral("UltimateTracker"),
                                m_session->inProgress() ? QStringLiteral("Sigo contando en segundo plano. Te aviso cuando termine el timer.")
                                                    : QStringLiteral("Sigo abierta en segundo plano. Para cerrarla del todo: ⋯ › Salir."),
                                QSystemTrayIcon::Information, 4000);
        }
        return;
    }
    m_db->setSetting("window_pos", pos());
    e->accept();
    quitApp();
}

// M34: reinicio dentro del mismo proceso (entrar o salir del modo de pruebas).
// main() vuelve a abrir la base (la copia o la real) y arma una ventana nueva.
void MainWindow::restartInPlace()
{
    m_session->closeDay(false);
    m_sounds->stopAlarm();
    if (m_tray) m_tray->hide();
    m_edgeTab->close();
    if (m_mini) m_mini->hide();
    qApp->setProperty("restartGeometry", geometry());
    hide();
    qApp->exit(devmode::kRestartCode);
}

void MainWindow::quitApp()
{
    m_quitting = true;
    // Si había un pomodoro corriendo, se guarda hasta donde llegó. Los que están
    // en pausa por actividad quedan guardados para retomarlos hoy.
    m_session->closeDay(false);
    m_sounds->stopAlarm();
    m_appTracker->flush();
    if (m_tray) m_tray->hide();
    m_edgeTab->close();
    qApp->quit();
}

// M37: Ajustes (desde el menú ⋯ o Ctrl+,)
void MainWindow::openSettings(int page)
{
    SettingsDialog dlg(m_db, this);
    if (page >= 0) dlg.showPage(page);
    win::applyChrome(&dlg);
    connect(&dlg, &SettingsDialog::tileSizePreview, this, [this](int pct) { m_grid->setBaseScale(pct / 100.0); });
    connect(&dlg, &SettingsDialog::soundPreview, m_sounds, &Sounds::preview);
    connect(m_sounds, &Sounds::previewResult, &dlg, &SettingsDialog::showSoundResult);
    connect(&dlg, &SettingsDialog::visorPreview, m_deck, &TimerDeck::setVisorStyle);
    connect(&dlg, &SettingsDialog::groupPreview, this, [this](int g) { m_grid->setGroupStyle(GridWidget::GroupStyle(g)); });
    // La vista previa del tema repinta todo mientras el diálogo está abierto.
    m_settingsOpen = true;   // el chequeo de "seguir a Windows" no pisa la vista previa
    const int result = dlg.exec();
    m_settingsOpen = false;
    if (result != QDialog::Accepted) return;
    if (dlg.openActivitiesRequested()) QTimer::singleShot(0, this, [this] { showOverlay(Overlay::Activities); });
    if (dlg.restartRequested()) {
        // Se prendió o apagó el modo de pruebas: reinicio por dentro, en cuanto se
        // cierre el diálogo (antes esta llamada faltaba y había que reabrir a mano).
        QTimer::singleShot(0, this, &MainWindow::restartInPlace);
        return;
    }
    m_numericDate = m_db->setting("date_format", "numeric").toString() == QLatin1String("numeric");
    refreshBand();
    m_jokers = m_db->setting("jokers_per_week", 2).toInt();
    m_resizable = m_db->setting("resizable", 1).toBool();
    if (!m_resizable) setEdgeCursor({});
    m_stats->setJokersPerWeek(m_jokers);
    m_deck->setAdjustOptions(deckAdjustFrom(m_db));
    m_deck->setVisorStyle(m_db->setting("visor_style", 0).toInt());
    applySizePreset();
    applyGroupStyle();
    applySystemSettings();
    applyTrackerSettings();
    applySoundSettings();
    applyGuardSettings();
    reloadFolders();   // M25: colores por actividad prendidos/apagados
    applySizeMode(GridWidget::SizeMode(m_db->setting("size_mode", 0).toInt()), false);
    if (m_goalPanel) { m_goalPanel->setComboStyle(m_db->setting("goal_input", "buttons").toString()); m_goalPanel->setGoalStyle(m_db->setting("goal_style", "pomodoros").toString()); m_goalPanel->setNotepadMode(m_db->setting("notepad_on", 1).toBool()); if (!m_db->setting("notepad_on", 1).toBool() && !(m_notePad && m_notePad->tab() == 1)) closeNotePad(false); }
    if (!m_session->inProgress()) {
        m_session->setWorkSec(m_db->setting("work_min", 25).toInt() * 60);
        m_session->setBreakSec(m_db->setting("break_min", 10).toInt() * 60);
        refreshDeck();
    }
}

void MainWindow::editNote(qint64 id)
{
    const auto cur = m_db->pomodoro(id);
    if (!cur) return;
    QInputDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Nota del pomodoro"));
    dlg.setLabelText(QStringLiteral("¿En qué trabajaste?"));
    dlg.setTextValue(cur->note);
    dlg.resize(380, dlg.sizeHint().height());
    win::applyChrome(&dlg);
    if (dlg.exec() != QDialog::Accepted) return;
    m_db->setPomodoroNote(id, dlg.textValue());
    reloadGrid();
}

// M37: panel con todos los atajos. Se cierra con cualquier tecla o click.
// Mejoras 2.0: "Me voy". Termina la sesión: guarda lo que llevás y el tiempo
// hasta que vuelvas no cuenta como recreo indebido.
// Mejoras 2.0: mini tutorial (primera vez y desde ⋯ › Ver tutorial).
void MainWindow::startTour()
{
    for (Tour* t : findChildren<Tour*>()) if (t->isVisible()) return;   // ya hay uno abierto
    m_db->setSetting("tutorial/done", 1);
    if (m_overlay != Overlay::None) showOverlay(Overlay::None);
    if (m_goalPanel && m_goalPanel->isVisible()) closeGoalPanel();
    auto find = [this](const char* name) { return findChild<QWidget*>(QString::fromLatin1(name)); };
    const QVector<Tour::Step> steps = {
        {nullptr, QStringLiteral("Bienvenido a UltimateTracker"),
         QStringLiteral("Cuenta tus horas de estudio con pomodoros, como el contador de horas de un juego. "
                        "La meta: las 10.000 horas de un experto. Te muestro lo básico en un minuto.")},
        {find("DeckActivity"), QStringLiteral("La actividad"),
         QStringLiteral("En qué estás trabajando (materia, proyecto…). Click para elegir o crear una; "
                        "se puede cambiar en cualquier momento, aunque el pomodoro esté corriendo.")},
        {m_deck, QStringLiteral("El reloj"),
         QStringLiteral("Antes de arrancar, ajustá la duración con − / + o la rueda sobre el tiempo. "
                        "Play arranca (cada pomodoro se arranca a mano). Al terminar suena y elegís recreo o seguir.")},
        {m_grid, QStringLiteral("Los cuadraditos"),
         QStringLiteral("Cada pomodoro es un cuadradito, agrupados por actividad. Click derecho: nota, mover, corregir o borrar. "
                        "Ctrl + click elige varios para moverlos juntos. Con la lupa ves la semana o el mes.")},
        {m_liveStats, QStringLiteral("Lo de hoy"),
         QStringLiteral("Pomodoros y tiempo de hoy, de todo el día o solo de la actividad actual (click en «ver…»). "
                        "Los puntitos son la marca del día: bronce, plata y oro.")},
        {find("TbGoal"), QStringLiteral("El objetivo del día"),
         QStringLiteral("Cuánto querés estudiar hoy: por tiempo o por pomodoros (y de qué actividad). "
                        "Se ve como cuadraditos fantasma que se van llenando; también se puede repetir.")},
        {find("TbStats"), QStringLiteral("Estadísticas"),
         QStringLiteral("Día, semana, mes y año: horas, recreos, objetivos cumplidos y por actividad.")},
        {find("TbMenu"), QStringLiteral("Más"),
         QStringLiteral("Actividades, hitos (etapas hacia las 10.000 h, rachas, récords), ajustes, sincronizar con el celu "
                        "y este tutorial. Cuando te vas, «Me voy» debajo del reloj cierra la sesión.")},
    };
    auto* tour = new Tour(steps, this);
    connect(tour, &Tour::finished, this, [this] { m_db->setSetting("tutorial/done", 1); });
    tour->start();
}

// Mejoras 7.0: el seguimiento de programas es opcional y arranca apagado.
void MainWindow::applyTrackerSettings()
{
    if (m_appTracker) m_appTracker->setEnabled(m_db->setting("apptrack_on", 1).toBool());
}

void MainWindow::applyGuardSettings()
{
    QStringList words;
    for (const QString& w : m_db->setting("guard_words", FocusGuard::defaultWords().join(QStringLiteral(","))).toString().split(QRegularExpression(QStringLiteral("[,;\\n]")), Qt::SkipEmptyParts))
        words << w.trimmed();
    m_guard->configure(m_db->setting("guard_on", 0).toBool(), m_db->setting("guard_grace", 20).toInt(), words);
}

void MainWindow::leaveSession()
{
    if (!m_session->canEndSession()) {
        if (m_session->state() == SessionController::State::Running)
            toast(QStringLiteral("Primero pausá o terminá el pomodoro"));
        return;
    }
    m_session->endSession();
    toast(QStringLiteral("Sesión terminada. Hasta la vuelta"));
    reloadGrid();
    offerMood();
    // Mejoras 7.0: ofrecer el arranque de mañana (una vez; si ya lo definiste, no).
    // Solo de noche (desde la hora elegida, hasta que arranca el día): si te vas a mitad del día (gimnasio, etc.) no salta.
    const int hr = QTime::currentTime().hour(), from = m_db->setting("startgoal_offer_hour", 21).toInt();
    const bool late = hr >= from || hr < m_db->setting("day_start_hour", 4).toInt();
    if (late && m_db->setting("startgoal_offer", 1).toBool() && !startgoal::get(*m_db, m_today.addDays(1)))
        editStartGoal(m_today.addDays(1), true);
}

// Mejoras 7.0: horario de arranque + tarea mínima para un día. «Quitar» lo borra; «Ahora no» no hace nada.
void MainWindow::editStartGoal(const QDate& day, bool offered)
{
    const auto cur = startgoal::get(*m_db, day);
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Arranque"));
    auto* lay = new QVBoxLayout(&dlg);
    lay->setSpacing(10);
    const QString dayName = day == m_today ? QStringLiteral("hoy") : day == m_today.addDays(1) ? QStringLiteral("mañana") : day.toString(QStringLiteral("dd/MM"));
    lay->addWidget(new QLabel(QStringLiteral("¿A qué hora arrancás %1 y con qué tarea mínima?").arg(dayName), &dlg));
    auto* form = new QFormLayout;
    auto* time = new QTimeEdit(QTime(cur ? cur->minute / 60 : 8, cur ? cur->minute % 60 : 0), &dlg);
    time->setDisplayFormat(QStringLiteral("HH:mm"));
    form->addRow(QStringLiteral("Hora"), time);
    auto* act = new QComboBox(&dlg);
    act->addItem(QStringLiteral("Cualquier actividad"), qint64(0));
    const FolderTree tree(m_db->folders());
    for (const Folder& f : tree.all()) act->addItem(tree.path(f.id), f.id);
    if (cur) { const int i = act->findData(cur->folderId); if (i >= 0) act->setCurrentIndex(i); }
    form->addRow(QStringLiteral("Actividad"), act);
    auto* pomos = new QSpinBox(&dlg);
    pomos->setRange(1, 20);
    pomos->setValue(cur ? cur->pomos : 1);
    pomos->setSuffix(QStringLiteral(" pomodoro(s)"));
    form->addRow(QStringLiteral("Mínimo"), pomos);
    lay->addLayout(form);
    lay->addWidget(new QLabel(QStringLiteral("<span style='color:%1'>Se cumple si el primer pomodoro arranca hasta %2 min después de la hora y hacés lo mínimo.</span>")
                                  .arg(theme::textDim.name()).arg(startgoal::kToleranceMin), &dlg));
    auto* row = new QHBoxLayout;
    auto* save = new QPushButton(QStringLiteral("Guardar"), &dlg);
    auto* skip = new QPushButton(offered ? QStringLiteral("Ahora no") : QStringLiteral("Cancelar"), &dlg);
    skip->setObjectName("GreetLater");
    row->addStretch();
    if (cur) {
        auto* del = new QPushButton(QStringLiteral("Quitar"), &dlg);
        del->setObjectName("GreetLater");
        del->setAutoDefault(false);
        connect(del, &QPushButton::clicked, &dlg, [this, &dlg, day] { startgoal::remove(*m_db, day); dlg.accept(); });
        row->addWidget(del);
    }
    row->addWidget(skip);
    row->addWidget(save);
    lay->addLayout(row);
    skip->setAutoDefault(false);
    connect(skip, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(save, &QPushButton::clicked, &dlg, [&] {
        startgoal::Goal g;
        g.day = day;
        g.minute = time->time().hour() * 60 + time->time().minute();
        g.folderId = act->currentData().toLongLong();
        g.pomos = pomos->value();
        startgoal::save(*m_db, g);
        dlg.accept();
    });
    if (dlg.exec() == QDialog::Accepted) toast(QStringLiteral("Arranque guardado"));
}

void MainWindow::showShortcuts()
{
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Atajos de teclado"));
    auto* grid = new QGridLayout(&dlg);
    grid->setContentsMargins(22, 18, 22, 18);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(7);
    const QList<QPair<QString, QString>> rows = {
        {QStringLiteral("Espacio"), QStringLiteral("Play / pausa")},
        {QStringLiteral("← →"), QStringLiteral("Día (o período) anterior / siguiente")},
        {QStringLiteral("T"), QStringLiteral("Volver a hoy")},
        {QStringLiteral("Ctrl + −  /  Ctrl + +"), QStringLiteral("Día · semana · mes")},
        {QStringLiteral("G"), QStringLiteral("Objetivo del día")},
        {QStringLiteral("N"), QStringLiteral("Nota del último pomodoro")},
        {QStringLiteral("D"), QStringLiteral("Anotador del día")},
        {QStringLiteral("L"), QStringLiteral("Libreta")},
        {QStringLiteral("S"), QStringLiteral("Estadísticas")},
        {QStringLiteral("A"), QStringLiteral("Actividades")},
        {QStringLiteral("M"), QStringLiteral("Mini reproductor")},
        {QStringLiteral("F11"), QStringLiteral("Pantalla completa")},
        {QStringLiteral("Esc"), QStringLiteral("Volver / cerrar")},
        {QStringLiteral("Ctrl + ,"), QStringLiteral("Ajustes")},
        {QStringLiteral("Ctrl + Z"), QStringLiteral("Deshacer lo último")},
        {QStringLiteral("Ctrl + Shift + Q"), QStringLiteral("Me voy (terminar la sesión)")},
        {QStringLiteral("?"), QStringLiteral("Este panel")},
    };
    int r = 0;
    for (const auto& [keys, what] : rows) {
        auto* k = new QLabel(keys, &dlg);
        k->setProperty("keycap", true);
        k->setAlignment(Qt::AlignCenter);
        k->setStyleSheet(QStringLiteral("QLabel { background: %1; border: 1px solid %2; border-radius: 5px; padding: 2px 8px; color: %3; font-weight: 600; }")
                             .arg(theme::surfaceHi.name(), theme::line.name(), theme::text.name()));
        auto* w = new QLabel(what, &dlg);
        w->setStyleSheet(QStringLiteral("color: %1;").arg(theme::textDim.name()));
        grid->addWidget(k, r, 0, Qt::AlignRight);
        grid->addWidget(w, r, 1);
        ++r;
    }
    win::applyChrome(&dlg);
    dlg.exec();
}

// M40: vuelve las reglas de objetivos a como estaban antes del último cambio.
void MainWindow::undoGoals(const QVector<GoalRule>& before, const QDate& day)
{
    m_db->restoreGoals(before);
    preloadFromGoal();
    reloadGrid();
    if (m_goalPanel && m_goalPanel->isVisible()) openGoalPanel(day);
    toast(QStringLiteral("Objetivo como estaba"));
}
