#pragma once

#include "core/Database.h"

#include <QColor>
#include <QElapsedTimer>
#include <QSet>
#include <QTimer>
#include <QVector>
#include <QWidget>

class QPushButton;

// Beta 60 · pestaña "Colección" de las estadísticas: todos los pomodoros hechos,
// cada uno con su tamaño (según los minutos), entrando a cajas de cartón de 10 h.
// Al llenarse una caja se cierra, suena y se va al estante. "Reproducir" lo
// muestra desde el primer pomodoro; sin reproducir se ve el estado actual.
class CollectionView : public QWidget {
    Q_OBJECT
public:
    explicit CollectionView(QWidget* parent = nullptr);

    // filter: actividades que cuentan (nullptr = todas).
    void reload(Database* db, const QSet<qint64>* filter);
    void stop();                       // corta la reproducción y vuelve al estado actual

    // Cuántos minutos entran en una caja.
    static constexpr int kBoxMin = 600;

signals:
    void boxClosed();                  // suena el sonido de caja completa

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void hideEvent(QHideEvent*) override { stop(); }

private:
    struct Tile { int min = 0; QColor col; };
    struct Slot { int row = 0; double x = 0; };     // lugar dentro de su caja (x en minutos)
    enum class Phase { Fill, Land, Lid, Slide, Arrive };

    void computeLayout();
    void play();
    void skipToEnd();
    void tick();
    void spawn();
    void setPlaying(bool on);

    // dibujo
    struct Geo { QRectF body, inner, shelf; double ppm = 2, th = 18, pitch = 21, wall = 10, lid = 0; };
    QRectF tileRect(int tileIdx) const;
    void drawBox(QPainter& p, double lidAngle) const;                   // caja del escenario (vacía; los pomodoros van antes)
    void drawTiles(QPainter& p, qint64 now) const;
    void drawSmallBox(QPainter& p, const QRectF& r, int number) const;
    QRectF shelfSlot(int k) const;
    QString summary() const;

    Database* m_db = nullptr;
    QVector<Tile> m_tiles;
    QVector<int>  m_tileBox;       // en qué caja cae cada pomodoro
    QVector<Slot> m_slot;
    QVector<bool> m_closesBox;     // este pomodoro llena la caja
    int           m_closed = 0;    // cajas completas (hoy)
    qint64        m_totalMin = 0;
    int           m_maxRows = 6;

    Geo m_g;
    int m_shelfCols = 1;
    double m_shelfBox = 30, m_shelfGap = 8;

    // reproducción
    QPushButton* m_playBtn = nullptr;
    QPushButton* m_skipBtn = nullptr;
    QTimer m_timer;
    QElapsedTimer m_clock;
    qint64 m_last = 0, m_phaseT0 = 0;
    bool   m_playing = false;
    Phase  m_phase = Phase::Fill;
    int    m_next = 0;             // próximo pomodoro a soltar
    double m_acc = 0, m_interval = 40, m_flight = 420, m_fast = 1.0;
    int    m_playBox = 0;          // caja que se está llenando
    int    m_shelfN = 0;           // cajas ya en el estante (durante la reproducción)
    QVector<int>    m_curTiles;    // pomodoros ya soltados en la caja actual
    QVector<qint64> m_spawnT;
};
