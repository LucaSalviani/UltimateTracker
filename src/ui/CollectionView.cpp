#include "ui/CollectionView.h"

#include "core/DayClock.h"
#include "core/FolderTree.h"
#include "core/Format.h"
#include "ui/ActivitiesWidget.h"
#include "ui/Theme.h"

#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <algorithm>
#include <cmath>

namespace {
const QColor kCardFront(0xb9, 0x8d, 0x5c);
const QColor kCardSide(0x9a, 0x72, 0x45);
const QColor kCardInner(0x5e, 0x44, 0x2c);
const QColor kCardLid(0xc9, 0x9f, 0x6c);
const QColor kTape(0xe3, 0xd2, 0xab);

double easeInOut(double t) { t = qBound(0.0, t, 1.0); return t * t * (3 - 2 * t); }
double hash01(int i) { const unsigned x = unsigned(i) * 2654435761u; return double((x >> 8) & 0xffff) / 65535.0; }
}

CollectionView::CollectionView(QWidget* parent) : QWidget(parent)
{
    m_playBtn = new QPushButton(QStringLiteral("Reproducir"), this);
    m_skipBtn = new QPushButton(QStringLiteral("Saltar al final"), this);
    m_skipBtn->hide();
    m_playBtn->move(0, 4);
    connect(m_playBtn, &QPushButton::clicked, this, [this] { if (m_playing) stop(); else play(); });
    connect(m_skipBtn, &QPushButton::clicked, this, [this] { skipToEnd(); });
    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, &CollectionView::tick);
}

void CollectionView::reload(Database* db, const QSet<qint64>* filter)
{
    stop();
    m_db = db;
    m_tiles.clear();
    const FolderTree tree(db->folders());
    const auto colors = ActivitiesWidget::colorsFor(db, tree);
    QVector<Pomodoro> all = db->pomodorosBetween(QDate(2000, 1, 1), dayclock::today());
    std::sort(all.begin(), all.end(), [](const Pomodoro& a, const Pomodoro& b) { return a.startedAt < b.startedAt; });
    for (const Pomodoro& p : all) {
        if (p.status == PomoStatus::Running || p.studiedSec < 60) continue;
        if (filter && !filter->contains(p.folderId)) continue;
        Tile t;
        t.min = qMax(1, int(std::lround(p.studiedSec / 60.0)));
        t.col = colors.value(p.folderId, theme::pomoAccent);
        m_tiles.append(t);
    }
    // Cada pomodoro cae en la caja que se está llenando; al pasar los 10 h se cierra.
    const int n = int(m_tiles.size());
    m_tileBox = QVector<int>(n, 0);
    m_slot = QVector<Slot>(n);
    m_closesBox = QVector<bool>(n, false);
    constexpr double kRowMin = 170;                    // ancho útil de la caja, en minutos
    qint64 cum = 0;
    int box = 0, row = 0;
    double x = 0;
    m_maxRows = 5;
    for (int i = 0; i < n; ++i) {
        const int m = m_tiles[i].min;
        if (x + m > kRowMin && x > 0) { ++row; x = 0; }
        m_tileBox[i] = box;
        m_slot[i] = {qMin(row, m_maxRows - 1), x};
        x += m;
        cum += m;
        if (cum >= qint64(box + 1) * kBoxMin) { m_closesBox[i] = true; ++box; row = 0; x = 0; }
    }
    m_closed = box;
    m_totalMin = cum;
    computeLayout();
    update();
}

void CollectionView::resizeEvent(QResizeEvent*)
{
    computeLayout();
    m_skipBtn->move(m_playBtn->geometry().right() + 8, 4);
}

void CollectionView::computeLayout()
{
    const QRectF all = rect();
    const double top = 48;
    const QRectF stage(0, top, all.width() * 0.62, all.height() - top);
    m_g.shelf = QRectF(stage.right() + 12, top, all.width() - stage.right() - 24, all.height() - top);
    constexpr double kRowMin = 170;
    m_g.ppm = qBound(1.0, (stage.width() * 0.66) / kRowMin, 2.6);
    m_g.th = std::round(m_g.ppm * 8.6);
    m_g.pitch = m_g.th + 3;
    m_g.wall = 10;
    const double innerW = kRowMin * m_g.ppm, innerH = m_maxRows * m_g.pitch + 8 + 12;
    const double bodyW = innerW + 2 * m_g.wall, bodyH = innerH + m_g.wall;
    m_g.lid = qMin(bodyH * 0.3, 40.0);
    const double bottom = stage.bottom() - 34;
    m_g.body = QRectF(stage.center().x() - bodyW / 2, bottom - bodyH, bodyW, bodyH);
    m_g.inner = QRectF(m_g.body.left() + m_g.wall, m_g.body.top(), innerW, innerH);

    // estante: la grilla de cajitas, lo más grande que entre
    const int total = qMax(1, m_closed);
    const double W = m_g.shelf.width(), H = m_g.shelf.height() - 34;
    for (double sb = 46; sb >= 10; sb -= 2) {
        const double gap = qMax(4.0, sb * 0.22);
        const int cols = qMax(1, int((W + gap) / (sb + gap)));
        const int rows = (total + cols - 1) / cols;
        if (rows * (sb * 0.95 + gap) <= H || sb <= 10) { m_shelfBox = sb; m_shelfGap = gap; m_shelfCols = cols; break; }
    }
}

QRectF CollectionView::shelfSlot(int k) const
{
    const double h = m_shelfBox * 0.95;
    const int c = k % m_shelfCols, r = k / m_shelfCols;
    return QRectF(m_g.shelf.left() + c * (m_shelfBox + m_shelfGap), m_g.shelf.top() + 34 + r * (h + m_shelfGap), m_shelfBox, h);
}

QRectF CollectionView::tileRect(int i) const
{
    const Slot& s = m_slot[i];
    const double w = qMax(3.0, m_tiles[i].min * m_g.ppm - 1.5);
    return QRectF(m_g.inner.left() + s.x * m_g.ppm, m_g.inner.bottom() - 18 - (s.row + 1) * m_g.pitch + 1.5, w, m_g.th);
}

// ---------------------------------------------------------------------------
// Reproducción
// ---------------------------------------------------------------------------
void CollectionView::setPlaying(bool on)
{
    m_playing = on;
    m_playBtn->setText(on ? QStringLiteral("Detener") : QStringLiteral("Reproducir"));
    m_skipBtn->setVisible(on);
    if (on) { m_clock.start(); m_last = 0; m_timer.start(); } else m_timer.stop();
}

void CollectionView::play()
{
    if (m_tiles.isEmpty()) return;
    m_next = 0; m_acc = 0; m_playBox = 0; m_shelfN = 0;
    m_curTiles.clear(); m_spawnT.clear();
    m_phase = Phase::Fill;
    const int n = int(m_tiles.size());
    m_interval = qBound(6.0, 22000.0 / n, 120.0);
    m_fast = qBound(0.3, 6.0 / qMax(1, m_closed), 1.0);       // con muchas cajas, los cierres son más rápidos
    m_flight = 420 * qMax(0.55, m_fast);
    setPlaying(true);
    m_phaseT0 = 0;
    update();
}

void CollectionView::stop()
{
    if (!m_playing) return;
    setPlaying(false);
    update();
}

void CollectionView::skipToEnd()
{
    // El sonido de las cajas que quedaban no suena: se muestra directo el estado final.
    setPlaying(false);
    update();
}

void CollectionView::spawn()
{
    m_curTiles.append(m_next);
    m_spawnT.append(m_clock.elapsed());
    if (m_closesBox[m_next]) m_phase = Phase::Land;
    ++m_next;
}

void CollectionView::tick()
{
    const qint64 t = m_clock.elapsed();
    const double dt = double(t - m_last);
    m_last = t;
    const int n = int(m_tiles.size());
    switch (m_phase) {
    case Phase::Fill:
        m_acc += dt;
        while (m_acc >= m_interval && m_next < n && m_phase == Phase::Fill) { m_acc -= m_interval; spawn(); }
        if (m_next >= n && m_phase == Phase::Fill) m_phase = Phase::Land;   // el último, sin cerrar
        break;
    case Phase::Land:
        if (!m_spawnT.isEmpty() && t - m_spawnT.last() >= m_flight) {
            if (m_next >= n && !m_closesBox[m_next - 1]) { setPlaying(false); break; }   // terminó
            m_phase = Phase::Lid; m_phaseT0 = t;
        }
        break;
    case Phase::Lid:
        if (t - m_phaseT0 >= 450 * m_fast) { emit boxClosed(); m_phase = Phase::Slide; m_phaseT0 = t; }
        break;
    case Phase::Slide:
        if (t - m_phaseT0 >= 650 * m_fast) { ++m_shelfN; ++m_playBox; m_curTiles.clear(); m_spawnT.clear(); m_phase = Phase::Arrive; m_phaseT0 = t; }
        break;
    case Phase::Arrive:
        if (t - m_phaseT0 >= 220 * m_fast) {
            m_phase = Phase::Fill; m_acc = 0;
            if (m_next >= n) setPlaying(false);   // la última caja justo se cerró
        }
        break;
    }
    update();
}

// ---------------------------------------------------------------------------
// Dibujo
// ---------------------------------------------------------------------------
QString CollectionView::summary() const
{
    return QStringLiteral("%1 · %2 pomodoros · %3 cajas completas")
        .arg(fmt::hours(m_totalMin * 60)).arg(m_tiles.size()).arg(m_closed);
}

void CollectionView::drawBox(QPainter& p, double lidAngle) const
{
    const Geo& g = m_g;
    const QRectF b = g.body;
    // (el fondo y los pomodoros se dibujan antes; acá van las paredes y la tapa)
    p.setPen(Qt::NoPen);
    p.setBrush(kCardSide);
    p.drawRoundedRect(QRectF(b.left(), b.top(), g.wall, b.height()), 2, 2);
    p.drawRoundedRect(QRectF(b.right() - g.wall, b.top(), g.wall, b.height()), 2, 2);
    p.setBrush(kCardFront);
    p.drawRoundedRect(QRectF(b.left(), b.bottom() - g.wall - 16, b.width(), g.wall + 16), 3, 3);   // frente
    p.setBrush(QColor(0, 0, 0, 40));
    p.drawRect(QRectF(b.left() + g.wall, b.bottom() - g.wall - 18, b.width() - 2 * g.wall, 3));
    // cinta del frente
    p.setBrush(kTape);
    p.drawRect(QRectF(b.center().x() - 14, b.bottom() - g.wall - 16, 28, g.wall + 16));

    // solapas: se cierran girando sobre la esquina de arriba
    const double L = b.width() / 2;
    for (int side = 0; side < 2; ++side) {
        const double sgn = side == 0 ? 1 : -1;
        const QPointF hinge(side == 0 ? b.left() : b.right(), b.top());
        const double psi = lidAngle * 2.6;                 // 0 = cerrada, 2.6 rad = abierta (caída hacia afuera)
        const double k = 1 - 0.58 * easeInOut(lidAngle);     // las abiertas se ven en perspectiva (más cortas)
        QPolygonF poly;
        const QPointF pts[4] = {{0, 0}, {L * k, 0}, {L * k, g.lid}, {0, g.lid}};
        for (const QPointF& q : pts)
            poly << hinge + QPointF(sgn * (q.x() * std::cos(psi) + q.y() * std::sin(psi)),
                                    -q.x() * std::sin(psi) + q.y() * std::cos(psi));
        p.setBrush(lidAngle > 0.5 ? kCardSide : kCardLid);
        p.setPen(QPen(QColor(0, 0, 0, 50), 1));
        p.drawPolygon(poly);
    }
    if (lidAngle < 0.02) {                                  // cerrada: cinta al medio
        p.setPen(Qt::NoPen);
        p.setBrush(kTape);
        p.drawRect(QRectF(b.center().x() - 14, b.top(), 28, g.lid));
    }
}

void CollectionView::drawTiles(QPainter& p, qint64 now) const
{
    auto one = [&](int idx, double prog) {
        const QRectF r = tileRect(idx);
        const double e = prog * prog;
        const double drop = (1 - e) * (r.bottom() - m_g.shelf.top() + 140 * (0.6 + hash01(idx)));
        const double jx = (hash01(idx + 7) - 0.5) * 70 * (1 - prog);
        const double rot = (hash01(idx + 13) - 0.5) * 26 * (1 - prog);
        p.save();
        p.translate(r.center() + QPointF(jx, -drop));
        p.rotate(rot);
        const QRectF d(-r.width() / 2, -r.height() / 2, r.width(), r.height());
        p.setPen(QPen(QColor(0, 0, 0, 90), 1));
        p.setBrush(m_tiles[idx].col);
        p.drawRoundedRect(d, 3, 3);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 38));
        p.drawRoundedRect(QRectF(d.left() + 1.5, d.top() + 1.5, d.width() - 3, d.height() * 0.38), 2, 2);
        p.restore();
    };
    if (m_playing || !m_curTiles.isEmpty()) {
        for (int k = 0; k < m_curTiles.size(); ++k)
            one(m_curTiles[k], m_flight > 0 ? qBound(0.0, double(now - m_spawnT[k]) / m_flight, 1.0) : 1.0);
    } else {
        for (int i = 0; i < m_tiles.size(); ++i) if (m_tileBox[i] == m_closed) one(i, 1.0);
    }
}

void CollectionView::drawSmallBox(QPainter& p, const QRectF& r, int number) const
{
    const double lidH = r.height() * 0.26;
    p.setPen(QPen(QColor(0, 0, 0, 60), 1));
    p.setBrush(kCardFront);
    p.drawRoundedRect(QRectF(r.left(), r.top() + lidH * 0.6, r.width(), r.height() - lidH * 0.6), 2, 2);
    p.setBrush(kCardLid);
    p.drawRoundedRect(QRectF(r.left() - 1, r.top(), r.width() + 2, lidH), 2, 2);
    p.setPen(Qt::NoPen);
    p.setBrush(kTape);
    p.drawRect(QRectF(r.center().x() - r.width() * 0.09, r.top(), r.width() * 0.18, r.height() * 0.5));
    if (r.width() >= 26) {
        QFont f = font(); f.setPixelSize(int(r.width() * 0.26)); f.setBold(true); p.setFont(f);
        p.setPen(QColor(0x4a, 0x35, 0x20));
        p.drawText(QRectF(r.left(), r.top() + r.height() * 0.5, r.width(), r.height() * 0.5), Qt::AlignCenter, QString::number(number));
    }
}

void CollectionView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qint64 now = m_clock.isValid() ? m_clock.elapsed() : 0;
    const bool playing = m_playing;

    // textos de arriba
    QFont f = font();
    p.setFont(f);
    p.setPen(theme::textDim);
    p.drawText(QRectF(m_skipBtn->geometry().right() + 14, 0, width() - 200, 40), Qt::AlignVCenter | Qt::AlignLeft, summary());

    if (m_tiles.isEmpty()) {
        p.setPen(theme::textDim);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("Todavía no hay pomodoros para guardar en cajas."));
        return;
    }

    // estante
    const int shelfShown = playing ? m_shelfN : m_closed;
    p.setPen(theme::textDim);
    QFont sf = f; sf.setPixelSize(12); p.setFont(sf);
    p.drawText(QRectF(m_g.shelf.left(), m_g.shelf.top(), m_g.shelf.width(), 24), Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("CAJAS COMPLETAS · %1").arg(shelfShown));
    p.setFont(f);
    for (int k = 0; k < shelfShown; ++k) drawSmallBox(p, shelfSlot(k), k + 1);

    // escenario
    const int boxNo = (playing ? m_playBox : m_closed) + 1;
    const bool lidPhase = playing && (m_phase == Phase::Lid || m_phase == Phase::Slide);
    double lidAngle = 1.0;          // abierta
    if (playing && m_phase == Phase::Lid) lidAngle = 1 - easeInOut(double(now - m_phaseT0) / (450 * m_fast));
    else if (playing && m_phase == Phase::Slide) lidAngle = 0;

    p.save();
    double alpha = 1;
    if (playing && m_phase == Phase::Slide) {
        const double e = easeInOut(double(now - m_phaseT0) / (650 * m_fast));
        const QRectF slot = shelfSlot(m_shelfN);
        const QPointF c0(m_g.body.center().x(), m_g.body.top() + (m_g.body.height() + 0) / 2 - m_g.lid / 2);
        const QPointF c1 = slot.center();
        const double s1 = slot.width() / m_g.body.width();
        const QPointF c = c0 + (c1 - c0) * e;
        const double s = 1 + (s1 - 1) * e;
        p.translate(c);
        p.scale(s, s);
        p.translate(-c0);
    } else if (playing && m_phase == Phase::Arrive) {
        alpha = easeInOut(double(now - m_phaseT0) / (220 * m_fast));
        p.setOpacity(alpha);
    }
    // fondo de la caja
    p.setPen(Qt::NoPen);
    p.setBrush(kCardInner);
    p.drawRoundedRect(QRectF(m_g.body.left() + 4, m_g.body.top(), m_g.body.width() - 8, m_g.body.height() - 6), 3, 3);
    if (!(playing && m_phase == Phase::Arrive)) drawTiles(p, now);
    drawBox(p, lidAngle);
    p.restore();

    // rótulo bajo la caja
    qint64 inBox = 0;
    if (playing) { for (int i : m_curTiles) inBox += m_tiles[i].min; }
    else for (int i = 0; i < m_tiles.size(); ++i) if (m_tileBox[i] == m_closed) inBox += m_tiles[i].min;
    if (lidPhase) inBox = kBoxMin;
    p.setPen(theme::text);
    QFont bf = f; bf.setPixelSize(14); bf.setBold(true); p.setFont(bf);
    p.drawText(QRectF(m_g.body.left(), m_g.body.bottom() + 6, m_g.body.width(), 22), Qt::AlignCenter,
               QStringLiteral("Caja %1 · %2 de 10 h").arg(boxNo).arg(fmt::hours(qMin<qint64>(inBox, kBoxMin) * 60)));
}
