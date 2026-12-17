#pragma once

#include "core/Types.h"
#include "core/Routine.h"

#include <QColor>
#include <QDate>
#include <QElapsedTimer>
#include <QSet>
#include <QTimer>
#include <QHash>
#include <QVector>
#include <QWidget>
#include <optional>

// La grilla de cuadraditos, pintada a mano. Tres niveles de zoom (día, semana,
// mes) estilo Google Calendar. Un cuadradito por pomodoro.
class GridWidget : public QWidget {
    Q_OBJECT
public:
    enum class Zoom { Day = 0, Week = 1, Month = 2 };

    explicit GridWidget(QWidget* parent = nullptr);

    void  setZoom(Zoom z);
    Zoom  zoom() const { return m_zoom; }
    void  setAnchor(const QDate& d);
    QDate anchor() const { return m_anchor; }
    void  setToday(const QDate& d);
    enum class SizeMode { Uniform = 0, Width = 1, Area = 2 };   // M16
    void  setSizeMode(SizeMode m);
    SizeMode sizeMode() const { return m_sizeMode; }

    // Rango de días que la vista actual necesita de la base.
    QDate rangeStart() const;
    QDate rangeEnd() const;

    void setData(const QVector<Pomodoro>& pomos, const QHash<QDate, QString>& titles);
    // M7: minutos de los cuadraditos de la meta que todavía faltan en cada día;
    // se pintan "fantasma" después de los reales.
    // B2: cada fantasma con su actividad (0 = cualquiera), cuánto lleva (0..1) y
    // su lugar en el objetivo (para que no "salte" cuando se completa uno de adelante).
    struct Ghost { int minutes = 0; qint64 folder = 0; double fill = 0; int index = 0; bool sepBefore = false; QString sepTip; };   // sepBefore: separador «|» de la meta antes de este
    void setGoalBlocks(const QHash<QDate, QVector<Ghost>>& blocks);
    // Barritas de la meta que caen entre pomodoros ya hechos (id real → tooltip). Se llama antes de setGoalBlocks.
    void setRealSeps(const QHash<qint64, QString>& seps) { m_realSeps = seps; }
    // B2-1: "se fusiona": el fantasma que se completa vuela hasta el cuadradito hecho.
    void setGhostMerge(bool on) { m_ghostMerge = on; }
    void setLive(const std::optional<Pomodoro>& running, double progress);
    void clearSelection();
    bool hasSelection() const { return !m_selected.isEmpty(); }
    void setFolderPaths(const QHash<qint64, QString>& paths) { m_paths = paths; }
    // M8: nombre corto y color de cada actividad, y si se agrupan los cuadraditos.
    void setFolderLooks(const QHash<qint64, QString>& names, const QHash<qint64, QColor>& colors);
    // M24: sin agrupar / títulos por actividad / recuadros en línea (borde del color de la actividad).
    enum class GroupStyle { None = 0, Titles = 1, Boxes = 2 };
    void setGroupStyle(GroupStyle g) { m_groupStyle = g; update(); }
    // M18: arranca la animación de completado de ese cuadradito (con demora,
    // para que no quede tapada por el festejo grande).
    void markCompleted(qint64 id, int delayMs);
    // M23: tamaño base de los cuadraditos (1.0 = el de siempre).
    void setBaseScale(double k) { m_baseScale = k; update(); }
    // Si hay algo en marcha hoy (pomodoro, pausa o recreo), el último pomodoro
    // de hoy todavía no es "el final del día" y no se pinta rojo.
    void setTodayActive(bool active) { m_todayActive = active; update(); }
    // M36: todavía no hay ni un pomodoro en toda la historia (mensaje de bienvenida).
    void setFirstUse(bool on) { m_firstUse = on; update(); }
    // Mejoras 6.0: la rutina como barritas de color en semana y mes (capa que se prende con un botón).
    void setRoutine(const QVector<routine::Event>& evs, bool show) { m_routine = evs; m_showRoutine = show; update(); }

signals:
    void dayActivated(const QDate& day);
    // Click derecho sobre un cuadradito (MainWindow arma el menú).
    void pomodoroMenuRequested(qint64 pomodoroId, const QPoint& globalPos);
    // Click derecho en un día fuera de los cuadraditos, o click en un fantasma.
    void dayMenuRequested(const QDate& day, const QPoint& globalPos);
    void ghostMenuRequested(const QDate& day, int minutes, qint64 folder, const QPoint& globalPos);   // Mejoras 5.0
    void goalClicked(const QDate& day);
    void routineClicked(qint64 eventId, const QDate& day);                                   // Mejoras 6.0
    void routineMenuRequested(qint64 eventId, const QDate& day, const QPoint& globalPos);
    // Mejoras 2.0: varios elegidos (Ctrl / Shift + click) y click derecho sobre ellos.
    void selectionMenuRequested(const QList<qint64>& ids, const QPoint& globalPos);
    void selectionChanged(int count);

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    struct Placed { QRectF rect; int index; };
    struct Header { QRectF rect; qint64 folderId; qint64 seconds; int ghosts; };
    struct Layout { QVector<Placed> placed; QVector<Header> headers; QVector<int> sepAt; double gap = 4; };   // sepAt: índices de `placed` precedidos por un separador de la meta

    // Flujo de izquierda a derecha por grupos (cada grupo arranca en su renglón,
    // con un título arriba si headerH > 0). Busca el lado más grande que entra.
    Layout layoutGroups(const QRectF& area, const QVector<QVector<int>>& groups, double headerH,
                        bool breakLines, double maxSide, double minSide, bool groupGaps = false) const;
    // M30: proporcional completo como rompecabezas: cada actividad en un bloque
    // casi cuadrado y los bloques encastrados para que el total quede cuadrado.
    void paintSquares(QPainter& p, const QRectF& area, const QDate& day, double maxSide, double minSide,
                      double headerH, bool breakLines);
    void paintHeader(QPainter& p, const Header& h) const;
    // Animación de entrada: escala/opacidad de un cuadradito según su orden.
    bool animFrame(qint64 id, int order, double* scale, double* opacity);
    void startIntro();
    void paintSquare(QPainter& p, const QRectF& r, const Pomodoro& pomo) const;
    void paintDay(QPainter& p);
    void paintEmptyDay(QPainter& p, const QRectF& area);   // M36
    void paintWeek(QPainter& p);
    void paintMonth(QPainter& p);
    qint64 studyOn(const QDate& d) const;
    bool   isDayEnd(const Pomodoro& p) const;
    void   recomputeDayEnds();
    void   rebuild();                 // reales + fantasmas → m_pomos / m_byDay
    static bool isGhost(const Pomodoro& p) { return p.id < 0; }
    QDate  dayAt(const QPointF& pos) const;

    Zoom  m_zoom = Zoom::Day;
    QDate m_anchor;
    QDate m_today;
    bool  m_firstUse = false;
    SizeMode m_sizeMode = SizeMode::Uniform;

    QVector<Pomodoro>            m_real;        // lo que viene de la base
    QHash<QDate, QVector<Ghost>> m_goalBlocks;
    bool                         m_ghostMerge = false;
    QSet<qint64>                 m_sepIds;   // ids de fantasmas con un separador de la meta justo antes
    QHash<qint64, QString>       m_realSeps;
    QHash<qint64, QString>       m_sepTips;  // beta 52: texto del recreo largo de cada separador (por id de fantasma)
    QVector<QPair<QRectF, QString>> m_sepZones;   // zonas de la barrita para el tooltip (se reconstruyen en cada paint)
    struct Dying { QRectF from; QDate day; qint64 folder = 0; int minutes = 0; qint64 at = 0; };
    QVector<Dying>               m_dying;          // fantasmas fundiéndose en el hecho
    void paintDying(QPainter& p, const QDate& day);
    QVector<Pomodoro>            m_pomos;       // reales + fantasmas (id < 0)
    QHash<QDate, QVector<int>>   m_byDay;
    QHash<QDate, QString>        m_titles;
    QHash<qint64, QString>       m_paths;
    QHash<qint64, QString>       m_names;       // nombre corto de cada actividad
    QHash<qint64, QColor>        m_colors;      // color de cada actividad
    GroupStyle                   m_groupStyle = GroupStyle::Titles;
    double                       m_baseScale = 1.0;
    // Animación de entrada
    QElapsedTimer m_clock;
    QTimer        m_animTimer;
    qint64        m_introAt = -1;               // ms: arrancó la entrada de toda la vista
    QHash<qint64, qint64> m_popAt;              // ms: cuadraditos nuevos que "saltan"
    QHash<qint64, qint64> m_completeAt;         // ms: animación de completado (M18)
    QSet<qint64>  m_seen;
    int           m_paintOrder = 0;
    bool          m_animating = false;
    QHash<QDate, qint64>         m_lastOfDay;   // id del último pomodoro de cada día
    QHash<qint64, int>           m_number;      // número del pomodoro dentro de su día (1, 2, …)
    bool   m_todayActive = false;
    QDate  m_hoverDay;                          // día bajo el mouse (semana / mes)
    qint64 m_liveId = 0;
    double m_liveProgress = 0.0;

    // Se reconstruyen en cada paint, para tooltips y clicks.
    QVector<Placed>               m_placed;
    QSet<qint64>                  m_selected;      // Mejoras 2.0
    qint64                        m_selectAnchor = 0;
    QVector<QPair<QRectF, QDate>> m_dayRects;
    QVector<routine::Event> m_routine;
    bool m_showRoutine = false;
    struct RoutineBar { QRectF rect; qint64 id; QDate day; };
    QVector<RoutineBar> m_routineBars;
    double paintRoutine(QPainter& p, const QRectF& area, const QDate& d, double barH, int maxBars, bool showTime);   // devuelve lo que ocupó
};
