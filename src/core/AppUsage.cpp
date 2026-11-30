#include "core/AppUsage.h"

#include <QHash>
#include <algorithm>
#include <QRegularExpression>
#include <QSqlQuery>

namespace appusage {

bool isBrowser(const QString& exe)
{
    static const QStringList b = {"chrome", "msedge", "firefox", "brave", "opera", "opera_gx", "vivaldi", "arc", "iexplore", "chromium"};
    return b.contains(exe.toLower());
}

QString siteOf(const QString& titleIn)
{
    QString t = titleIn.trimmed();
    // el navegador agrega su nombre al final (a veces con el perfil): «… - Google Chrome», «… — Mozilla Firefox»
    static const QRegularExpression suffix(QStringLiteral(R"(\s[-–—]\s(Google Chrome|Microsoft\W+Edge|Mozilla Firefox|Brave|Opera( GX)?|Vivaldi|Chromium|Arc)\b.*$)"),
                                           QRegularExpression::CaseInsensitiveOption);
    t.remove(suffix);
    t = t.trimmed();
    if (t.isEmpty()) return {};
    static const QRegularExpression sep(QStringLiteral(R"(\s(?:[-–—|·•])\s)"));
    const QStringList parts = t.split(sep, Qt::SkipEmptyParts);
    QString site = parts.isEmpty() ? t : parts.last().trimmed();
    if (site.size() > 28) return parts.size() > 1 ? QString() : QString();   // título largo y sin nombre de sitio: no sirve
    return site;
}

QString label(const QString& exe, const QString& title)
{
    if (!isBrowser(exe)) return exe;
    const QString s = siteOf(title);
    return exe + QStringLiteral(" · ") + (s.isEmpty() ? QStringLiteral("otros sitios") : s);
}

void add(Database& db, const QDate& day, const QString& exe, const QString& title, bool inPomodoro, qint64 sec)
{
    if (sec <= 0 || exe.isEmpty()) return;
    QSqlQuery q(db.handle());
    q.prepare("INSERT INTO app_usage(day, exe, title, in_pomo, sec) VALUES(?, ?, ?, ?, ?) "
              "ON CONFLICT(day, exe, title, in_pomo) DO UPDATE SET sec = sec + excluded.sec");
    q.addBindValue(day.toString(Qt::ISODate));
    q.addBindValue(exe.left(80));
    q.addBindValue(title.left(120));
    q.addBindValue(inPomodoro ? 1 : 0);
    q.addBindValue(sec);
    q.exec();
}

QVector<DayRow> byDayApp(const Database& db, const QDate& from, const QDate& to)
{
    QHash<QString, DayRow> acc;
    QSqlQuery q(db.handle());
    q.prepare("SELECT day, exe, title, SUM(CASE WHEN in_pomo = 1 THEN sec ELSE 0 END), SUM(CASE WHEN in_pomo = 0 THEN sec ELSE 0 END) "
              "FROM app_usage WHERE day BETWEEN ? AND ? GROUP BY day, exe, title");
    q.addBindValue(from.toString(Qt::ISODate));
    q.addBindValue(to.toString(Qt::ISODate));
    q.exec();
    while (q.next()) {
        const QString day = q.value(0).toString();
        const QString lab = label(q.value(1).toString(), q.value(2).toString());
        DayRow& r = acc[day + QLatin1Char('|') + lab];
        r.day = QDate::fromString(day, Qt::ISODate);
        r.exe = lab;
        r.pomoSec += q.value(3).toLongLong();
        r.outSec += q.value(4).toLongLong();
    }
    QVector<DayRow> out = acc.values().toVector();
    std::sort(out.begin(), out.end(), [](const DayRow& a, const DayRow& b) { return a.day != b.day ? a.day < b.day : a.pomoSec + a.outSec > b.pomoSec + b.outSec; });
    return out;
}

QVector<Row> byApp(const Database& db, const QDate& from, const QDate& to)
{
    QHash<QString, Row> acc;
    QSqlQuery q(db.handle());
    q.prepare("SELECT exe, title, SUM(CASE WHEN in_pomo = 1 THEN sec ELSE 0 END), SUM(CASE WHEN in_pomo = 0 THEN sec ELSE 0 END) "
              "FROM app_usage WHERE day BETWEEN ? AND ? GROUP BY exe, title");
    q.addBindValue(from.toString(Qt::ISODate));
    q.addBindValue(to.toString(Qt::ISODate));
    q.exec();
    while (q.next()) {
        const QString key = label(q.value(0).toString(), q.value(1).toString());
        Row& r = acc[key];
        r.exe = key;
        r.pomoSec += q.value(2).toLongLong();
        r.outSec += q.value(3).toLongLong();
    }
    QVector<Row> out = acc.values().toVector();
    std::sort(out.begin(), out.end(), [](const Row& a, const Row& b) { return a.total() > b.total(); });
    return out;
}

// `exe` puede ser una etiqueta «navegador · sitio»: solo cuentan los títulos de ese sitio.
QVector<QPair<QString, qint64>> titles(const Database& db, const QDate& from, const QDate& to, const QString& exe, int limit)
{
    const QString base = exe.section(QStringLiteral(" · "), 0, 0);
    const bool bySite = exe.contains(QStringLiteral(" · "));
    QVector<QPair<QString, qint64>> out;
    QSqlQuery q(db.handle());
    q.prepare("SELECT title, SUM(sec) FROM app_usage WHERE day BETWEEN ? AND ? AND exe = ? AND title <> '' "
              "GROUP BY title ORDER BY SUM(sec) DESC");
    q.addBindValue(from.toString(Qt::ISODate));
    q.addBindValue(to.toString(Qt::ISODate));
    q.addBindValue(base);
    q.exec();
    while (q.next() && out.size() < limit) {
        const QString t = q.value(0).toString();
        if (bySite && label(base, t) != exe) continue;
        out.append({t, q.value(1).toLongLong()});
    }
    return out;
}

bool any(const Database& db)
{
    QSqlQuery q(db.handle());
    q.exec("SELECT 1 FROM app_usage LIMIT 1");
    return q.next();
}

void clear(Database& db)
{
    QSqlQuery q(db.handle());
    q.exec("DELETE FROM app_usage");
}

} // namespace appusage
