#include <algorithm>
#include "core/Goals.h"
#include "core/Database.h"
#include "core/DayClock.h"
#include "core/Format.h"
#include "core/FolderTree.h"

#include <QRegularExpression>
#include <QStringList>

namespace goals {

namespace {
// "30", "1h", "1h30", "90m" → minutos (0 si no se entiende)
int tokenMinutes(QString t)
{
    t = t.trimmed().toLower();
    static const QRegularExpression re(QStringLiteral("^(?:(\\d+)\\s*h)?\\s*(?:(\\d+)\\s*(?:m|min)?)?$"));
    const auto m = re.match(t);
    if (!m.hasMatch() || t.isEmpty()) return 0;
    return m.captured(1).toInt() * 60 + m.captured(2).toInt();
}

std::optional<GoalRule> recurringOn(const QVector<GoalRule>& rules, const QDate& d)
{
    std::optional<GoalRule> best;
    for (const GoalRule& r : rules)
        if (r.weekdays != 0 && appliesOn(r, d) && (!best || r.id > best->id)) best = r;
    return best;
}

std::optional<GoalRule> oneOffOn(const QVector<GoalRule>& rules, const QDate& d)
{
    std::optional<GoalRule> best;
    for (const GoalRule& r : rules)
        if (r.weekdays == 0 && r.start == d && (!best || r.id > best->id)) best = r;
    return best;
}
} // namespace

namespace {
Part partOf(const QString& raw)
{
    Part pt;
    QString part = raw.trimmed();
    const int at = part.indexOf('@');
    if (at >= 0) {
        pt.folder = part.mid(at + 1).toLongLong();
        part = part.left(at);
    }
    const QStringList nx = part.split('x');
    pt.count = nx.size() == 2 ? nx[0].toInt() : 1;
    pt.minutes = nx.size() == 2 ? nx[1].toInt() : nx[0].toInt();
    return pt;
}
} // namespace

namespace {
struct Sep { int breakMin = 0; QString label; bool ok = true; };

// «|», «|60», «|1h», «|almuerzo», «|almuerzo 60».
bool isSep(const QString& tok) { return tok.trimmed().startsWith('|'); }

Sep sepOf(const QString& tok)
{
    Sep r;
    QString t = tok.trimmed().mid(1);
    int ld = 0;                                       // nombre: lo que hay antes del primer número o «@»
    while (ld < t.size() && !t[ld].isDigit() && t[ld] != '@') ++ld;
    r.label = t.left(ld).simplified().left(24);
    t = t.mid(ld);
    t.remove(' ');
    const int at = t.indexOf('@');   // las horas fijas de la beta 51/52 ya no existen: se ignoran
    if (at >= 0) t = t.left(at);
    if (!t.isEmpty()) {
        r.breakMin = tokenMinutes(t);
        if (r.breakMin <= 0 || r.breakMin > 600) r.ok = false;
    }
    return r;
}

QString sepText(const Sep& s)
{
    QString out = QStringLiteral("|") + s.label;
    if (!s.label.isEmpty() && s.breakMin > 0) out += ' ';
    if (s.breakMin > 0) out += QString::number(s.breakMin);
    return out;
}
} // namespace

Parsed parse(const QString& spec, int pomodoroMin)
{
    Parsed out;
    const QString s = spec.trimmed();
    if (s.isEmpty()) return out;
    if (s.startsWith(QLatin1String("t:"))) {
        out.timeMode = true;
        out.totalMin = s.mid(2).toInt();
        if (out.totalMin <= 0) return out;
        const int len = qMax(1, pomodoroMin);
        const int n = (out.totalMin + len - 1) / len;
        out.blocks = QVector<int>(qMin(n, 60), len);
        out.folders = QVector<qint64>(out.blocks.size(), 0);
        out.sepBefore = QVector<bool>(out.blocks.size(), false);
        out.sepBreakMin = QVector<int>(out.blocks.size(), 0);
        out.sepLabel = QVector<QString>(out.blocks.size());
        out.ok = true;
        return out;
    }
    // Un «|» (separador visual) entre dos grupos se anota en el primer bloque que le sigue; al principio,
    // al final o repetido no cuenta. `parts()` los ignora, así que se recorre el texto aparte.
    bool pendingSep = false;
    Sep pend;
    for (const QString& raw : s.split('+', Qt::SkipEmptyParts)) {
        if (isSep(raw)) {
            pendingSep = !out.blocks.isEmpty();
            pend = sepOf(raw);
            if (!pend.ok) pend = Sep{};
            continue;
        }
        const Part pt = partOf(raw);
        if (pt.count <= 0 || pt.minutes <= 0) return Parsed{};
        for (int i = 0; i < pt.count && out.blocks.size() < 60; ++i) {
            out.blocks.append(pt.minutes);
            out.folders.append(pt.folder);
            const bool sp = i == 0 && pendingSep;
            out.sepBefore.append(sp);
            out.sepBreakMin.append(sp ? pend.breakMin : 0);
            out.sepLabel.append(sp ? pend.label : QString());
        }
        pendingSep = false;
        out.totalMin += pt.count * pt.minutes;
    }
    out.ok = !out.blocks.isEmpty();
    return out;
}

QVector<Part> parts(const QString& spec)
{
    QVector<Part> out;
    if (spec.startsWith(QLatin1String("t:"))) return out;
    for (const QString& raw : spec.split('+', Qt::SkipEmptyParts)) {
        if (isSep(raw)) continue;   // separador: no es un bloque
        out.append(partOf(raw));
    }
    return out;
}

QString joinParts(const QVector<Part>& ps)
{
    QStringList out;
    for (const Part& pt : ps) {
        if (pt.count <= 0 || pt.minutes <= 0) continue;
        QString s = QStringLiteral("%1x%2").arg(pt.count).arg(pt.minutes);
        if (pt.folder > 0) s += QStringLiteral("@%1").arg(pt.folder);
        out << s;
    }
    return out.join('+');
}

QVector<double> fillByActivity(const Parsed& p, const QHash<qint64, qint64>& studiedByFolder, const FolderTree& tree)
{
    QVector<double> fills(p.blocks.size(), 0.0);
    QHash<qint64, qint64> left = studiedByFolder;
    auto take = [&](qint64 need, const QSet<qint64>* only) {
        qint64 got = 0;
        for (auto it = left.begin(); it != left.end() && got < need; ++it) {
            if (only && !only->contains(it.key())) continue;
            const qint64 t = qMin(it.value(), need - got);
            it.value() -= t;
            got += t;
        }
        return got;
    };
    // Primero los que piden una actividad (si no, "cualquiera" se comería su tiempo).
    for (int i = 0; i < p.blocks.size(); ++i) {
        const qint64 f = i < p.folders.size() ? p.folders[i] : 0;
        if (f <= 0) continue;
        const QSet<qint64> sub = tree.contains(f) ? tree.subtree(f) : QSet<qint64>{f};
        const qint64 need = qint64(p.blocks[i]) * 60;
        fills[i] = need > 0 ? double(take(need, &sub)) / need : 1.0;
    }
    for (int i = 0; i < p.blocks.size(); ++i) {
        const qint64 f = i < p.folders.size() ? p.folders[i] : 0;
        if (f > 0) continue;
        const qint64 need = qint64(p.blocks[i]) * 60;
        fills[i] = need > 0 ? double(take(need, nullptr)) / need : 1.0;
    }
    return fills;
}

QVector<int> remainingBlocks(const Parsed& p, const QVector<double>& fills)
{
    const int n = int(p.blocks.size());
    QVector<double> rest(n);
    QHash<qint64, double> consumed;   // por actividad (0 = cualquiera)
    QHash<qint64, QVector<int>> group;
    for (int i = 0; i < n; ++i) {
        const qint64 f = p.folders.value(i);
        consumed[f] += p.blocks[i] * qBound(0.0, fills.value(i), 1.0);
        group[f].append(i);
        rest[i] = p.blocks[i];
    }
    // Con separadores («6x25 | 6x25») lo hecho llena los grupos en orden: si no, las barritas
    // quedarían en el lugar equivocado (se "comerían" los últimos bloques y sobrarían los primeros).
    const bool inOrder = std::any_of(p.sepBefore.cbegin(), p.sepBefore.cend(), [](bool b) { return b; });
    for (auto it = group.cbegin(); it != group.cend(); ++it) {
        double c = consumed.value(it.key());
        const int cnt = int(it->size());
        for (int q = 0; q < cnt && c > 0; ++q) {
            const int k = inOrder ? q : cnt - 1 - q;
            const int i = it->at(k);
            const double eat = qMin(rest[i], c);
            rest[i] -= eat;
            c -= eat;
        }
    }
    QVector<int> out(n);
    for (int i = 0; i < n; ++i) out[i] = int(qRound(rest[i]));
    return out;
}

bool allDone(const QVector<double>& fills)
{
    for (double f : fills) if (f < 0.999) return false;
    return !fills.isEmpty();
}

QString normalizeCombo(const QString& text)
{
    QString t = text.toLower();
    t.replace(QChar(0x00d7), 'x');   // ×
    t.replace('*', 'x');
    t.replace(',', '+');
    t.replace(';', '+');
    static const QRegularExpression oldTime(QStringLiteral("@\\s*\\d{1,2}\\s*:\\s*\\d{2}"));
    t.remove(oldTime);   // horas fijas de la beta 51/52: se descartan
    // Separador «|» con su recreo opcional pegado: «|60», «|1h», «|almuerzo 60».
    // Un número seguido de «x» es el grupo que sigue («| 5x20»), no la duración.
    static const QRegularExpression sepRe(QStringLiteral("\\|\\s*((?:[a-zñáéíóúü]{2,}(?: [a-zñáéíóúü]{2,})*\\s*)?(?:\\d+(?:h\\d{0,2})?(?![\\dxh]|\\s*x))?\\s*)"));
    QString u;
    int pos = 0;
    for (auto it = sepRe.globalMatch(t); it.hasNext();) {
        const auto m = it.next();
        u += t.mid(pos, m.capturedStart() - pos);
        u += QStringLiteral("+|") + m.captured(1) + QLatin1Char('+');
        pos = int(m.capturedEnd());
    }
    t = u + t.mid(pos);
    QStringList parts;
    for (const QString& raw : t.split('+', Qt::SkipEmptyParts)) {
        const QString part = raw.trimmed();
        if (part.isEmpty()) continue;
        if (part.startsWith('|')) {
            const Sep sp = sepOf(part);
            if (!sp.ok) return {};
            if (parts.isEmpty()) continue;                                   // uno al principio no separa nada
            if (parts.last().startsWith('|')) parts.removeLast();           // dos seguidos: queda el último
            parts << sepText(sp);
            continue;
        }
        const QStringList nx = part.split('x');
        int count = 1, min = 0;
        if (nx.size() == 2) {
            count = nx[0].trimmed().toInt();
            min = tokenMinutes(nx[1]);
        } else if (nx.size() == 1) {
            min = tokenMinutes(nx[0]);
        }
        if (count <= 0 || count > 40 || min <= 0 || min > 600) return {};
        parts << QStringLiteral("%1x%2").arg(count).arg(min);
    }
    while (!parts.isEmpty() && parts.last().startsWith('|')) parts.removeLast();   // uno al final no separa nada
    return parts.join('+');
}

QString describe(const QString& spec)
{
    if (spec.startsWith(QLatin1String("t:"))) return fmt::duration(spec.mid(2).toInt() * 60);
    QString s = spec;
    static const QRegularExpression at(QStringLiteral("@\\d+"));
    s.remove(at);
    s.replace('x', QChar(0x00d7));
    s.replace('+', QStringLiteral(" + "));
    s.replace(QStringLiteral(" + | + "), QStringLiteral("  |  "));
    s.replace(QStringLiteral(" + |"), QStringLiteral("  |"));   // «|almuerzo 60» queda pegado: «6×30  |almuerzo 60 + 5×20»
    return s;
}

BlockFill fillBlocks(const QVector<int>& blocksMin, qint64 studiedSec)
{
    BlockFill f;
    qint64 left = studiedSec;
    for (int m : blocksMin) {
        const qint64 need = qint64(m) * 60;
        if (left >= need) { ++f.full; left -= need; continue; }
        f.partial = need > 0 ? double(left) / need : 0;
        break;
    }
    return f;
}

bool appliesOn(const GoalRule& r, const QDate& d)
{
    if (!d.isValid() || !r.start.isValid()) return false;
    if (r.weekdays == 0) return r.start == d;
    if (d < r.start) return false;
    if (r.end.isValid() && d > r.end) return false;
    return (r.weekdays >> (d.dayOfWeek() - 1)) & 1;
}

std::optional<GoalRule> resolve(const QVector<GoalRule>& rules, const QDate& d)
{
    if (auto one = oneOffOn(rules, d)) return one;
    return recurringOn(rules, d);
}

void save(Database& db, const QDate& d, const QString& title, const QString& spec, int weekdays)
{
    const QVector<GoalRule> rules = db.goals();
    const auto one = oneOffOn(rules, d);
    if (weekdays == 0) {
        GoalRule r = one.value_or(GoalRule{});
        r.title = title.trimmed();
        r.spec = spec;
        r.start = d;
        r.end = {};
        r.weekdays = 0;
        if (r.id) db.updateGoal(r); else db.insertGoal(r);
        return;
    }
    // Se repite: la puntual de ese día ya no hace falta.
    if (one) db.deleteGoal(one->id);
    if (auto rec = recurringOn(rules, d)) {
        if (rec->start == d) {
            rec->title = title.trimmed();
            rec->spec = spec;
            rec->weekdays = weekdays;
            db.updateGoal(*rec);
            return;
        }
        rec->end = d.addDays(-1);   // el pasado queda como estaba
        db.updateGoal(*rec);
    }
    GoalRule r;
    r.title = title.trimmed();
    r.spec = spec;
    r.start = d;
    r.weekdays = weekdays;
    db.insertGoal(r);
}

void removeDay(Database& db, const QDate& d)
{
    const QVector<GoalRule> rules = db.goals();
    const auto one = oneOffOn(rules, d);
    if (recurringOn(rules, d)) {
        // Hay una que se repite: se pisa ese día con "sin meta".
        GoalRule r = one.value_or(GoalRule{});
        r.title.clear();
        r.spec.clear();
        r.start = d;
        r.weekdays = 0;
        if (r.id) db.updateGoal(r); else db.insertGoal(r);
    } else if (one) {
        db.deleteGoal(one->id);
    }
}

void removeFromDay(Database& db, const QDate& d)
{
    const QVector<GoalRule> rules = db.goals();
    if (const auto one = oneOffOn(rules, d)) db.deleteGoal(one->id);
    if (auto rec = recurringOn(rules, d)) {
        if (rec->start >= d) {
            db.deleteGoal(rec->id);
        } else {
            rec->end = d.addDays(-1);
            db.updateGoal(*rec);
        }
    }
}

qint64 withBreaksSec(const Parsed& p, int breakSec)
{
    const int n = int(p.blocks.size());
    return qint64(p.totalMin) * 60 + qint64(qMax(0, n - 1)) * qMax(0, breakSec);
}

int breakSecFor(Database& db, int configuredSec)
{
    if (db.setting("goal_break_source", 0).toInt() != 1) return configuredSec;
    const QDate today = dayclock::today();
    qint64 sum = 0;
    int n = 0;
    for (const Interval& iv : db.intervalsBetween(today.addDays(-28), today)) {
        if (iv.kind != IntervalKind::Break || iv.seconds < 60 || iv.seconds > 3 * 3600) continue;
        sum += iv.seconds;
        ++n;
    }
    return n >= 3 ? int(sum / n) : configuredSec;
}

int parseDuration(const QString& text)
{
    QString t = text.trimmed().toLower();
    t.remove(' ');
    if (t.isEmpty()) return -1;
    static const QRegularExpression colon(QStringLiteral("^(\\d{1,2}):(\\d{1,2})$"));
    static const QRegularExpression hm(QStringLiteral("^(\\d{1,2})h(\\d{1,2})?(m|min)?$"));
    static const QRegularExpression dec(QStringLiteral("^(\\d{1,2})[\\.,](\\d)h?$"));
    static const QRegularExpression mins(QStringLiteral("^(\\d{1,4})(m|min)?$"));
    QRegularExpressionMatch m;
    if ((m = colon.match(t)).hasMatch()) return m.captured(1).toInt() * 60 + m.captured(2).toInt();
    if ((m = hm.match(t)).hasMatch()) return m.captured(1).toInt() * 60 + m.captured(2).toInt();
    if ((m = dec.match(t)).hasMatch()) return m.captured(1).toInt() * 60 + m.captured(2).toInt() * 6;
    if ((m = mins.match(t)).hasMatch()) {
        const int v = m.captured(1).toInt();
        // Un número solo y chico ("3", "4") son horas; desde 13 son minutos.
        return m.captured(2).isEmpty() && v <= 12 ? v * 60 : v;
    }
    return -1;
}

QString formatDuration(int minutes)
{
    if (minutes <= 0) return QString();
    const int h = minutes / 60, mm = minutes % 60;
    if (h == 0) return QStringLiteral("%1 min").arg(mm);
    return mm ? QStringLiteral("%1h%2").arg(h).arg(mm, 2, 10, QChar('0')) : QStringLiteral("%1h").arg(h);
}

} // namespace goals
