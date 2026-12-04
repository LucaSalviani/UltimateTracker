#pragma once

#include <functional>
#include <QPropertyAnimation>

#include "core/Goals.h"
#include "core/Database.h"
#include "core/FolderTree.h"
#include "core/SessionController.h"
#include "core/Milestones.h"
#include "ui/EdgeTab.h"
#include "ui/GridWidget.h"

#include <QHash>
#include <QPointer>
#include "core/Kinds.h"
#include <QSystemTrayIcon>
#include <QTimer>
#include <QDateTime>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QToolButton;
class QPropertyAnimation;
class QAbstractAnimation;
class ActivitiesWidget;
class FolderMenu;
class LiveStats;
class TimerDeck;
class Sounds;
class StatsWidget;

class MainWindow : public QWidget {
    Q_OBJECT
public:
    MainWindow(Database* db, QWidget* parent = nullptr);
    ~MainWindow() override;
    void bringToFront(bool takeFocus = true);
    void notifyWindows(const QString& title, const QString& text);
    void leaveSession();
    kinds::Kind todayKind() const;   // Mejoras 3.0
    void showDayCard(bool startup, bool force);   // Mejoras 2.0: tarjeta del día sobre la app
    void startTour();                             // Mejoras 2.0: mini tutorial
    void moveMany(const QList<qint64>& ids, qint64 folder);
    void showSelectionMenu(const QList<qint64>& ids, const QPoint& globalPos);
    void applyGuardSettings();
    void applyTrackerSettings();            // Mejoras 3.0: distracciones
    void logStart(const QString& line);   // Mejoras 3.0: arranque.log
    void onWake();   // B2-4: la PC se despertó o se desbloqueó (saluda si es la primera vez en el día)
    void quitApp();
    void restartInPlace();   // M34

protected:
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void closeEvent(QCloseEvent*) override;
    void showEvent(QShowEvent*) override;
    void moveEvent(QMoveEvent*) override;
    void hideEvent(QHideEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;

private:
    // Páginas que se superponen a la grilla.
    enum class Overlay { None, Stats, Activities };

    // ---- construcción
    QWidget* buildTitleBar();
    QWidget* buildDateBand();
    QWidget* buildDeck();
    void     buildTray();

    // ---- vista
    void setZoom(GridWidget::Zoom z);
    void navigate(int dir);
    void goToday();
    void reloadGrid();
    void refreshBand();
    void refreshDeck();
    void refreshLiveStats();
    void onTick();
    void reloadFolders();
    void showOverlay(Overlay o);

    // ---- tamaño de la ventana
    int     level() const;               // 0 día, 1 semana, 2 mes, 3 página superpuesta
    QString viewKey() const;             // "day", "week", "month", "stats", "activities"
    QSize   viewSize(const QString& key) const;
    void    applyViewSize();             // anima al tamaño guardado de la vista actual
    void    resetViewSize(bool allViews);
    void    resizeAnimated(const QSize& size, int newLevel);
    void    animateGeometry(const QRect& from, const QRect& to);
    Qt::Edges edgesAt(const QPoint& local) const;
    void    setEdgeCursor(Qt::Edges edges);

    // ---- ventana
    void togglePin(bool on);
    void toggleFullScreen();
    void applySizePreset();               // Ajustes › Apariencia › Tamaño (chica/mediana/grande)
    void updateDeckWidth();
    void dockTo(EdgeTab::Edge edge);
    void dockToNearestEdge();
    void undock();
    QRect offscreenRect(const QRect& r, EdgeTab::Edge edge, const QRect& screen) const;
    // ---- meta del día (M7)
    void openGoalPanel(const QDate& day);
    void closeGoalPanel();
    void toggleLibreta();
    void toggleDiary();   // Mejoras 6.0
    void openNotePad(const QDate& day);
    void closeNotePad(bool animate = true);
    void placeNotePad(bool open, bool animate);
    QRect notePadRect(int w) const;
    void offerMood();
    void editStartGoal(const QDate& day, bool offered);   // Mejoras 7.0: objetivo de arranque
    void placeGoalPanel(bool open, bool animate);
    int  longBreakSuggestion(int* idx, QString* name = nullptr) const;
    QString longBreakText(const goals::Parsed& p, int i) const;
    QString m_lbName;   // beta 51: recreo largo programado en la meta de hoy
    int  m_lbIdx = -1;                          // separador cuyo recreo largo se está ofreciendo/tomando
    void refreshGoals();                  // fantasmas de la grilla + progreso del panel
    void updateObjectiveBand();
    void checkGoalReached();
    QHash<qint64, qint64> studiedByFolder(const QVector<Pomodoro>& dayPomos, bool reserve) const;   // B2
    void checkShortTermMilestones();
    void maybeShowMonthSummary();
    void queueNotes(const QStringList& notes);
    QStringList m_pendingNotes;
    ms::Config  m_msCfg;              // M44 (se relee en reloadGrid)
    qint64      m_weekBeforeToday = 0;
    void preloadFromGoal();   // M17
    void showDayMenu(const QDate& day, const QPoint& globalPos, int ghostMinutes = 0, qint64 ghostFolder = 0);
    void markManual(const QDate& day, int minutes = 0, qint64 folder = 0);   // Mejoras 4.0: marcar un pomodoro como hecho a mano

    // ---- festejos (M8): si en el mismo momento pasan varias cosas, gana la más importante
    void celebrate(int kind, const QString& kicker, const QString& title, const QString& subtitle);

    void applySizeMode(GridWidget::SizeMode mode, bool announce);   // M16
    void toggleMini();   // M19
    void editNote(qint64 pomodoroId);   // M37
    void showShortcuts();               // M37: panel de atajos (?)
    void openSettings(int page = -1);
    void undoGoals(const QVector<GoalRule>& before, const QDate& day);   // M40
    QToolButton* buildDevButton(QWidget* bar);   // M20
    void applySoundSettings();   // M27
    void applySystemSettings();   // M9: atajo global, inicio con Windows
    void runDailyBackup();

    void toast(const QString& text);
    void toastAction(const QString& text, const QString& action, std::function<void()> fn);

    // ---- jornada
    void onStateChanged(SessionController::State s);
    void onStudyRecorded(qint64 folderId, qint64 seconds);
    void togglePlay();
    void chooseFolder(qint64 id);
    void rebuildFolderMenu();
    void deletePomodoro(qint64 id);
    void showPomodoroMenu(qint64 id, const QPoint& globalPos);
    int  todayCount() const;
    void checkDayRollover();
    void maybeShowDaySummary();

    Database*          m_db;
    SessionController* m_session;
    Sounds*            m_sounds;
    FolderTree         m_tree;

    // Páginas
    QStackedWidget*   m_pages = nullptr;
    StatsWidget*      m_stats = nullptr;
    ActivitiesWidget* m_activities = nullptr;
    Overlay           m_overlay = Overlay::None;

    // Barra de título
    QToolButton* m_btnZoomOut = nullptr;
    QToolButton* m_btnZoomIn = nullptr;
    QToolButton* m_btnProportional = nullptr;
    QToolButton* m_btnPin = nullptr;
    QToolButton* m_btnFull = nullptr;
    class QVBoxLayout* m_rootLayout = nullptr;
    qint64       m_noteTarget = 0;
    qint64       m_lastCompletedId = 0;   // M18
    bool         m_settingsOpen = false;  // M31
    bool         m_firstShow = true;      // M34 (antes era static: no servía con dos ventanas seguidas)
    class GoalPanel* m_goalPanel = nullptr;
    class NotePad*   m_notePad = nullptr;       // Mejoras 4.1: anotador al lado del objetivo
    QPointer<QPropertyAnimation> m_noteAnim;
    bool        m_notePadOpen = false;
    qint64      m_keyGuardUntil = 0;   // Mejoras 5.0: hasta cuándo se ignoran las teclas sueltas
    bool keyGuarded() const { return QDateTime::currentMSecsSinceEpoch() < m_keyGuardUntil; }
    class Celebration* m_celebration = nullptr;
    class GlobalHotkey* m_hotkey = nullptr;   // M9
    class WakeWatcher*  m_wake = nullptr;     // B2-4
    class SyncClient*   m_sync = nullptr;     // Celu-4
    class LiveLink*     m_live = nullptr;     // en vivo con el celu
    class FocusGuard*   m_guard = nullptr;    // Mejoras 3.0
    class AppTracker*   m_appTracker = nullptr;   // Mejoras 7.0: uso de programas
    class FocusAlarm*   m_guardAlarm = nullptr;
    bool                m_guardPaused = false;
    QPointer<class Greeting> m_dayCard;       // Mejoras 2.0
    QDate               m_activityConfirmed;  // día en que elegiste/confirmaste la actividad
    bool                m_wasMirroring = false;
    QTimer*             m_wakeDebounce = nullptr;
    class MiniPlayer* m_mini = nullptr;       // M19
    struct PendingCelebration { int kind = -1; QString kicker, title, subtitle; } m_pendingCelebration;
    QWidget*     m_titleBar = nullptr;
    QPointer<QPropertyAnimation> m_goalAnim;        // pomodoro al que va la nota del reproductor

    // Banda de fecha
    QWidget*     m_band = nullptr;
    QLabel*      m_dateLabel = nullptr;
    QPushButton* m_objectiveBtn = nullptr;   // M14
    QPushButton* m_btnToday = nullptr;
    QPushButton* m_btnRoutine = nullptr;   // Mejoras 6.0
    void reloadRoutine();
    void editRoutineEvent(qint64 id, const QDate& day);

    GridWidget* m_grid = nullptr;
    QLabel*     m_toast = nullptr;
    QLabel*     m_floatToast = nullptr;   // M40: el mismo aviso, flotando sobre Estadísticas / Actividades
    void        showToastHtml(const QString& html, int ms = 8000, std::function<void()> action = nullptr);
    void        placeFloatToast();
    QTimer      m_toastTimer;
    std::function<void()> m_toastAction;
    struct PendingToast { QString html; int ms; std::function<void()> action; };
    QList<PendingToast> m_toastQueue;   // Mejoras 5.0: los avisos se hacen cola, no se pisan
    bool m_toastShowing = false;
    void showNextToast();

    // Reproductor y stats en vivo
    TimerDeck*  m_deck = nullptr;
    FolderMenu* m_folderMenu = nullptr;
    LiveStats*  m_liveStats = nullptr;
    bool        m_liveActivityScope = true;
    bool        m_liveFlat = false;   // Mejoras 6.0: todo el día, sin separar por actividad
    void        applyGroupStyle();
    QVector<Pomodoro> m_todayPomos;      // pomodoros de hoy ya guardados (para stats en vivo)
    bool        m_numericDate = true;

    // Bandeja y borde
    QSystemTrayIcon* m_tray = nullptr;
    EdgeTab*         m_edgeTab = nullptr;
    bool             m_docked = false;
    bool             m_trayHintShown = false;
    bool             m_quitting = false;

    // Arrastre y redimensión
    bool      m_dragging = false;
    QPoint    m_dragOffset;
    bool      m_resizable = true;
    bool      m_userResizing = false;
    QTimer    m_saveSizeTimer;
    bool      m_cursorOverridden = false;
    Qt::Edges m_cursorEdges;

    QPointer<QPropertyAnimation> m_anim;
    QPointer<QAbstractAnimation> m_dockAnim;
    int                 m_level = 0;       // nivel actual (ver level())
    QHash<int, QRect>   m_savedRects;      // dónde estaba la ventana en cada nivel

    QDate  m_today;
    QDate  m_sessionDay;         // día de la jornada en curso
    int    m_jokers = 2;
};
