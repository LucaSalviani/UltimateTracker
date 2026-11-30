#pragma once

#include "core/AppUsage.h"

#include "core/Database.h"
#include "core/Insights.h"

#include <QDate>
#include <QMap>
#include <QSet>
#include <QWidget>
#include <functional>

// Mejoras 4.0 · 12: la vista "Evolución" de las estadísticas. Gráficos a lo largo
// del tiempo para ver cómo mejoraste o empeoraste: horas con tendencia, recreo
// indebido, horas inactivas, metas semanales y marcas, y cómo te fue (diario).
class EvolutionView : public QWidget {
    Q_OBJECT
public:
    explicit EvolutionView(QWidget* parent = nullptr);

    // filter: actividades que cuentan para las horas (nullptr = todas).
    void reload(Database* db, const QSet<qint64>* filter);
    void setHoverTips(bool on) { m_hoverTips = on; }   // Mejoras 4.1: info al pasar el mouse (si no, con click)

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override { setMinimumHeight(contentHeight(width())); }
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    struct Week {
        QDate monday;
        int days = 0;                 // días del rango dentro de la semana (hasta hoy)
        qint64 study = 0, undue = 0, paused = 0, inactive = 0, breaks = 0;
        int marks[3] = {0, 0, 0};     // días con marca de bronce / plata / oro
        int goalMin = -1;             // meta de esa semana (-1 = no quedó anotada)
    };
    bool m_hoverTips = false;
    struct Zone { QRectF rect; QString tip; QString key; };

    int contentHeight(int w) const;
    void setRange(int days);
    QString summaryHtml() const;

    // dibujo
    void card(QPainter& p, const QRectF& r, const QString& title, const QString& sentence) const;
    QRectF plotArea(const QRectF& card) const;
    void paintHours(QPainter& p, const QRectF& r);
    void paintBreakdown(QPainter& p, const QRectF& r);
    void paintApps(QPainter& p, const QRectF& r);
    double appsHeight() const;
    void paintTimeline(QPainter& p, const QRectF& r);
    double breakdownHeight() const;
    void paintWeeklyBars(QPainter& p, const QRectF& r, const QString& title, const QString& sentence,
                         const std::function<double(const Week&)>& value, const std::function<QString(double)>& label,
                         const QColor& ink, const QString& unit);
    void paintGoals(QPainter& p, const QRectF& r);
    void paintMood(QPainter& p, const QRectF& r);
    void paintTiles(QPainter& p, const QRectF& r);

    Database* m_db = nullptr;
    const QSet<qint64>* m_filter = nullptr;
    QSet<qint64> m_filterCopy;
    int m_range = 90;                 // días; 0 = todo
    QDate m_today, m_from;
    QVector<appusage::Row> m_apps;     // uso de programas en la ventana (beta 39)
    QHash<QDate, QString>  m_dayApps;  // por día: los 3 más usados, para el detalle
    QVector<QDate> m_dates;           // un día por entrada
    QVector<insights::DayStat> m_days;
    QVector<Week> m_weeks;
    // Progreso por período (semana a semana, mes a mes, año a año).
    struct Bucket { QDate start, end; qint64 study = 0; int pomos = 0; int days = 0; bool complete = false; };
    QString m_gran = QStringLiteral("week");
    QVector<Bucket> m_buckets;
    void paintProgress(QPainter& p, const QRectF& r);
    void paintRhythm(QPainter& p, const QRectF& r);
    insights::Rhythm m_rhythm;
    int m_rhythmDays = 90;
    // Comparación: los últimos m_cmpLen días contra los m_cmpLen anteriores (m_cmp = 2*len días).
    int m_cmpLen = 30;
    QVector<insights::DayStat> m_cmp;
    QDate m_first;                    // primer día con datos
    QString cmpLabel() const;         // "semana anterior", "15 días antes"…
    QHash<QDate, Database::DayDiary> m_diary;
    insights::Trend m_trend;
    QVector<Zone> m_zones;
    QString m_summary;
    QString m_studyLabel = QStringLiteral("Estudio");
};
