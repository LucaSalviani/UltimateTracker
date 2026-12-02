#include "core/Database.h"
#include "core/Format.h"

#include <QDateTime>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {
constexpr int kSchemaVersion = 12;

const char* kSchema[] = {
    R"(CREATE TABLE IF NOT EXISTS folders (
        id         INTEGER PRIMARY KEY AUTOINCREMENT,
        parent_id  INTEGER REFERENCES folders(id) ON DELETE CASCADE,
        name       TEXT NOT NULL,
        sort       INTEGER NOT NULL DEFAULT 0,
        created_at INTEGER NOT NULL
    ))",
    R"(CREATE TABLE IF NOT EXISTS days (
        day   TEXT PRIMARY KEY,
        title TEXT NOT NULL DEFAULT ''
    ))",
    R"(CREATE TABLE IF NOT EXISTS pomodoros (
        id          INTEGER PRIMARY KEY AUTOINCREMENT,
        folder_id   INTEGER REFERENCES folders(id) ON DELETE SET NULL,
        day         TEXT NOT NULL,
        started_at  INTEGER NOT NULL,
        ended_at    INTEGER NOT NULL,
        planned_sec INTEGER NOT NULL,
        studied_sec INTEGER NOT NULL DEFAULT 0,
        status      INTEGER NOT NULL
    ))",
    "CREATE INDEX IF NOT EXISTS idx_pomodoros_day ON pomodoros(day)",
    R"(CREATE TABLE IF NOT EXISTS intervals (
        id         INTEGER PRIMARY KEY AUTOINCREMENT,
        kind       INTEGER NOT NULL,
        day        TEXT NOT NULL,
        started_at INTEGER NOT NULL,
        seconds    INTEGER NOT NULL
    ))",
    "CREATE INDEX IF NOT EXISTS idx_intervals_day ON intervals(day)",
    "CREATE TABLE IF NOT EXISTS session_ends (at INTEGER PRIMARY KEY)",   // Mejoras 5.1
    R"(CREATE TABLE IF NOT EXISTS notebook_pages (
        id         INTEGER PRIMARY KEY AUTOINCREMENT,
        title      TEXT NOT NULL DEFAULT '',
        body       TEXT NOT NULL DEFAULT '',
        pinned     INTEGER NOT NULL DEFAULT 0,
        created_at INTEGER NOT NULL DEFAULT 0,
        updated_at INTEGER NOT NULL DEFAULT 0
    ))",   // Mejoras 6.0: libreta permanente
    R"(CREATE TABLE IF NOT EXISTS start_goals (
        day       TEXT PRIMARY KEY,
        minute    INTEGER NOT NULL DEFAULT 480,
        folder_id INTEGER NOT NULL DEFAULT 0,
        pomos     INTEGER NOT NULL DEFAULT 1
    ))",   // Mejoras 7.0: objetivo de arranque
    R"(CREATE TABLE IF NOT EXISTS app_usage (
        day    TEXT NOT NULL,
        exe    TEXT NOT NULL,
        title  TEXT NOT NULL DEFAULT '',
        in_pomo INTEGER NOT NULL DEFAULT 0,
        sec    INTEGER NOT NULL DEFAULT 0,
        PRIMARY KEY (day, exe, title, in_pomo)
    ))",   // Mejoras 7.0: uso de programas (local)
    R"(CREATE TABLE IF NOT EXISTS routine_events (
        id        INTEGER PRIMARY KEY AUTOINCREMENT,
        title     TEXT NOT NULL DEFAULT '',
        category  TEXT NOT NULL DEFAULT '',
        start_min INTEGER NOT NULL DEFAULT 0,
        end_min   INTEGER NOT NULL DEFAULT 0,
        weekdays  INTEGER NOT NULL DEFAULT 0,
        day       TEXT NOT NULL DEFAULT '',
        from_day  TEXT NOT NULL DEFAULT '',
        to_day    TEXT NOT NULL DEFAULT ''
    ))",   // Mejoras 5.1: rutina
    R"(CREATE TABLE IF NOT EXISTS milestones (
        folder_id INTEGER NOT NULL,
        hours     INTEGER NOT NULL,
        reached_at INTEGER NOT NULL,
        PRIMARY KEY (folder_id, hours)
    ))",
    // M7: metas diarias (ver core/Goals.h)
    R"(CREATE TABLE IF NOT EXISTS goals (
        id         INTEGER PRIMARY KEY AUTOINCREMENT,
        title      TEXT NOT NULL DEFAULT '',
        spec       TEXT NOT NULL DEFAULT '',
        start_day  TEXT NOT NULL,
        end_day    TEXT,
        weekdays   INTEGER NOT NULL DEFAULT 0,
        created_at INTEGER NOT NULL
    ))",
    R"(CREATE TABLE IF NOT EXISTS settings (
        key   TEXT PRIMARY KEY,
        value TEXT
    ))",
};
} // namespace

Database::Database()
    : m_conn(QStringLiteral("constancia-") + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

Database::~Database()
{
    if (m_db.isValid()) {
        m_db.close();
        m_db = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_conn);
    }
}

bool Database::open(const QString& path)
{
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_conn);
    m_db.setDatabaseName(path);
    if (!m_db.open()) {
        m_error = m_db.lastError().text();
        return false;
    }
    exec("PRAGMA foreign_keys = ON");
    exec("PRAGMA journal_mode = WAL");
    exec("PRAGMA synchronous = NORMAL");
    return migrate();
}

bool Database::exec(const QString& sql)
{
    QSqlQuery q(m_db);
    if (!q.exec(sql)) {
        m_error = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::migrate()
{
    for (const char* stmt : kSchema)
        if (!exec(QString::fromUtf8(stmt))) return false;

    int version = 0;
    {
        QSqlQuery q(m_db);
        q.exec("PRAGMA user_version");
        if (q.next()) version = q.value(0).toInt();
    }
    if (version < 1) {
        // Primera vez: una actividad para arrancar sin fricción.
        QSqlQuery c(m_db);
        c.exec("SELECT COUNT(*) FROM folders");
        const bool empty = c.next() && c.value(0).toInt() == 0;
        c.finish();
        if (empty) addFolder(0, QStringLiteral("General"));
    }
    // Cada módulo agrega sus columnas solo si faltan: así sacar un módulo no
    // rompe la base (la columna queda ahí, sin usar).
    if (version < 2) addColumnIfMissing("pomodoros", "linked", "INTEGER NOT NULL DEFAULT 0");  // encadenados
    if (version < 3) addColumnIfMissing("pomodoros", "note", "TEXT NOT NULL DEFAULT ''");      // M6: nota
    if (version < 5) addColumnIfMissing("folders", "prior_sec", "INTEGER NOT NULL DEFAULT 0"); // M11: horas previas
    if (version < 6) addColumnIfMissing("folders", "color", "TEXT NOT NULL DEFAULT ''");       // M25: color elegido
    if (version < 8) addColumnIfMissing("pomodoros", "segments", "TEXT NOT NULL DEFAULT ''");  // Mejoras 3.0: tramos
    if (version < 8) addColumnIfMissing("folders", "kind", "TEXT NOT NULL DEFAULT ''");        // Mejoras 3.0: tipo de actividad
    if (version < 9) addColumnIfMissing("pomodoros", "manual", "INTEGER NOT NULL DEFAULT 0");  // Mejoras 4.0: marcado a mano
    if (version < 9) addColumnIfMissing("days", "note", "TEXT NOT NULL DEFAULT ''");           // Mejoras 4.0: diario
    if (version < 9) addColumnIfMissing("days", "mood", "INTEGER NOT NULL DEFAULT 0");
    addColumnIfMissing("notebook_pages", "html", "TEXT NOT NULL DEFAULT ''");   // beta 45: libreta con formato (sin subir el esquema)
    setupSync(version < 7);   // Celu: ids globales y registro de cambios para sincronizar
    if (version < kSchemaVersion) exec(QString("PRAGMA user_version = %1").arg(kSchemaVersion));
    return true;
}

// Celu-3: cada fila de lo que se sincroniza tiene un id global (uid) y la hora de su
// último cambio (updated_at, ms). Unos triggers anotan en sync_outbox todo lo que
// cambia o se borra, así el resto del código no tiene que saber nada de esto.
// Mientras se aplica lo que llega del servidor, sync_flag.applying = 1 y los
// triggers no anotan nada (si no, se volvería a mandar).
void Database::setupSync(bool firstTime)
{
    exec("CREATE TABLE IF NOT EXISTS sync_outbox (kind TEXT NOT NULL, uid TEXT NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, "
         "at INTEGER NOT NULL, PRIMARY KEY (kind, uid)) WITHOUT ROWID");
    exec("CREATE TABLE IF NOT EXISTS sync_flag (applying INTEGER NOT NULL)");
    {
        QSqlQuery c(m_db);
        c.exec("SELECT COUNT(*) FROM sync_flag");
        if (c.next() && c.value(0).toInt() == 0) { c.finish(); exec("INSERT INTO sync_flag(applying) VALUES(0)"); }
    }
    exec("UPDATE sync_flag SET applying = 0");   // por si la app se cerró en medio de una sincronización
    addColumnIfMissing("pomodoros", "device", "TEXT NOT NULL DEFAULT ''");   // '' = de este aparato
    // Hora actual en milisegundos (strftime('%s') solo da segundos: dos cambios en el mismo segundo empataban).
    const QString now = QStringLiteral("CAST((julianday('now') - 2440587.5) * 86400000 AS INTEGER)");
    const QString off = QStringLiteral("(SELECT applying FROM sync_flag LIMIT 1) = 0");
    struct T { const char* table; const char* kind; const char* key; };   // key: columna que hace de uid
    const T tables[] = {{"folders", "folder", "uid"}, {"pomodoros", "pomodoro", "uid"}, {"intervals", "interval", "uid"},
                        {"goals", "goal", "uid"}, {"days", "day", "day"}};
    for (const T& t : tables) {
        const QString table = QString::fromLatin1(t.table), kind = QString::fromLatin1(t.kind), key = QString::fromLatin1(t.key);
        addColumnIfMissing(table, "updated_at", "INTEGER NOT NULL DEFAULT 0");
        if (key == QLatin1String("uid")) {
            addColumnIfMissing(table, "uid", "TEXT");
            exec(QStringLiteral("UPDATE %1 SET uid = lower(hex(randomblob(16))) WHERE uid IS NULL").arg(table));
            exec(QStringLiteral("CREATE UNIQUE INDEX IF NOT EXISTS %1_uid ON %1(uid)").arg(table));
        }
        if (firstTime) {
            // Lo que ya había se manda la primera vez que se sincronice.
            exec(QStringLiteral("UPDATE %1 SET updated_at = %2 WHERE updated_at = 0").arg(table, now));
            exec(QStringLiteral("INSERT OR IGNORE INTO sync_outbox(kind, uid, deleted, at) SELECT '%1', %2, 0, updated_at FROM %3")
                     .arg(kind, key, table));
        }
        const QString ins = key == QLatin1String("uid")
            ? QStringLiteral("UPDATE %1 SET uid = COALESCE(NEW.uid, lower(hex(randomblob(16)))), updated_at = %2 WHERE rowid = NEW.rowid; ").arg(table, now)
            : QStringLiteral("UPDATE %1 SET updated_at = %2 WHERE rowid = NEW.rowid; ").arg(table, now);
        // Borrar + insertar (no INSERT OR REPLACE): dentro de las acciones de las claves
        // foráneas (borrar una actividad pone en nulo sus pomodoros) SQLite ignora el REPLACE.
        const QString note = QStringLiteral("DELETE FROM sync_outbox WHERE kind = '%1' AND uid = (SELECT %2 FROM %3 WHERE rowid = NEW.rowid); "
                                            "INSERT INTO sync_outbox(kind, uid, deleted, at) SELECT '%1', %2, 0, updated_at FROM %3 WHERE rowid = NEW.rowid; ")
                                 .arg(kind, key, table);
        exec(QStringLiteral("CREATE TRIGGER IF NOT EXISTS sync_%1_ins AFTER INSERT ON %1 WHEN %2 BEGIN %3%4END").arg(table, off, ins, note));
        exec(QStringLiteral("CREATE TRIGGER IF NOT EXISTS sync_%1_upd AFTER UPDATE ON %1 WHEN %2 BEGIN "
                            "UPDATE %1 SET updated_at = MAX(OLD.updated_at + 1, %3) WHERE rowid = NEW.rowid; %4END").arg(table, off, now, note));
        exec(QStringLiteral("CREATE TRIGGER IF NOT EXISTS sync_%1_del AFTER DELETE ON %1 WHEN %2 AND OLD.%3 IS NOT NULL BEGIN "
                            "DELETE FROM sync_outbox WHERE kind = '%4' AND uid = OLD.%3; "
                            "INSERT INTO sync_outbox(kind, uid, deleted, at) VALUES('%4', OLD.%3, 1, %5); END")
                 .arg(table, off, key, kind, now));
    }
}

void Database::addColumnIfMissing(const QString& table, const QString& column, const QString& decl)
{
    QSqlQuery info(m_db);
    info.exec(QStringLiteral("PRAGMA table_info(%1)").arg(table));
    bool has = false;
    while (info.next()) has |= info.value(1).toString() == column;
    info.finish();
    if (!has) exec(QStringLiteral("ALTER TABLE %1 ADD COLUMN %2 %3").arg(table, column, decl));
}

// ---------------------------------------------------------------------------
// Carpetas
// ---------------------------------------------------------------------------
QVector<Folder> Database::folders() const
{
    QVector<Folder> out;
    QSqlQuery q(m_db);
    q.exec("SELECT id, COALESCE(parent_id, 0), name, sort, kind FROM folders");
    while (q.next())
        out.append({q.value(0).toLongLong(), q.value(1).toLongLong(), q.value(2).toString(), q.value(3).toInt(), q.value(4).toString()});
    return out;
}

qint64 Database::addFolder(qint64 parentId, const QString& name)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO folders(parent_id, name, sort, created_at) VALUES(?, ?, "
              "(SELECT COALESCE(MAX(sort), 0) + 1 FROM folders), ?)");
    q.addBindValue(parentId > 0 ? QVariant(parentId) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(name.trimmed());
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    if (!q.exec()) {
        m_error = q.lastError().text();
        return 0;
    }
    return q.lastInsertId().toLongLong();
}

bool Database::renameFolder(qint64 id, const QString& name)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE folders SET name = ? WHERE id = ?");
    q.addBindValue(name.trimmed());
    q.addBindValue(id);
    return q.exec();
}

bool Database::deleteFolder(qint64 id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM folders WHERE id = ?");
    q.addBindValue(id);
    if (!q.exec()) { m_error = q.lastError().text(); return false; }
    return true;
}

Database::FolderBackup Database::backupFolder(qint64 id) const
{
    FolderBackup b;
    QSqlQuery info(m_db);
    info.exec("PRAGMA table_info(folders)");
    while (info.next()) b.columns << info.value(1).toString();
    // Recorrido a lo ancho: así cada padre queda antes que sus hijos al restaurar.
    QVector<qint64> order{id};
    for (int i = 0; i < order.size(); ++i) {
        QSqlQuery kids(m_db);
        kids.prepare("SELECT id FROM folders WHERE parent_id = ? ORDER BY sort, id");
        kids.addBindValue(order[i]);
        kids.exec();
        while (kids.next()) order.append(kids.value(0).toLongLong());
    }
    for (qint64 f : order) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT %1 FROM folders WHERE id = ?").arg(b.columns.join(QStringLiteral(", "))));
        q.addBindValue(f);
        if (q.exec() && q.next()) {
            QVariantList row;
            for (int c = 0; c < b.columns.size(); ++c) row << q.value(c);
            b.rows.append(row);
        }
        QSqlQuery pq(m_db);
        pq.prepare("SELECT id FROM pomodoros WHERE folder_id = ?");
        pq.addBindValue(f);
        pq.exec();
        while (pq.next()) b.pomos.append({pq.value(0).toLongLong(), f});
    }
    return b;
}

bool Database::restoreFolder(const FolderBackup& b)
{
    if (b.isEmpty()) return false;
    m_db.transaction();
    QStringList marks;
    for (int i = 0; i < b.columns.size(); ++i) marks << QStringLiteral("?");
    const QString sql = QStringLiteral("INSERT OR REPLACE INTO folders(%1) VALUES(%2)")
                            .arg(b.columns.join(QStringLiteral(", ")), marks.join(QStringLiteral(", ")));
    for (const QVariantList& row : b.rows) {
        QSqlQuery q(m_db);
        q.prepare(sql);
        for (const QVariant& v : row) q.addBindValue(v);
        if (!q.exec()) { m_error = q.lastError().text(); m_db.rollback(); return false; }
    }
    for (const auto& [pomo, folder] : b.pomos) {
        QSqlQuery q(m_db);
        q.prepare("UPDATE pomodoros SET folder_id = ? WHERE id = ? AND folder_id IS NULL");
        q.addBindValue(folder);
        q.addBindValue(pomo);
        q.exec();
    }
    return m_db.commit();
}

bool Database::moveFolder(qint64 id, qint64 newParentId)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE folders SET parent_id = ? WHERE id = ?");
    q.addBindValue(newParentId > 0 ? QVariant(newParentId) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(id);
    return q.exec();
}

void Database::setFolderPlacement(qint64 id, qint64 parentId, int sort)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE folders SET parent_id = ?, sort = ? WHERE id = ?");
    q.addBindValue(parentId > 0 ? QVariant(parentId) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(sort);
    q.addBindValue(id);
    q.exec();
}

// ---------------------------------------------------------------------------
// Días
// ---------------------------------------------------------------------------
QString Database::dayTitle(const QDate& day) const
{
    QSqlQuery q(m_db);
    q.prepare("SELECT title FROM days WHERE day = ?");
    q.addBindValue(fmt::dayKey(day));
    q.exec();
    return q.next() ? q.value(0).toString() : QString();
}

QHash<QDate, QString> Database::dayTitles(const QDate& from, const QDate& to) const
{
    QHash<QDate, QString> out;
    QSqlQuery q(m_db);
    q.prepare("SELECT day, title FROM days WHERE day BETWEEN ? AND ? AND title <> ''");
    q.addBindValue(fmt::dayKey(from));
    q.addBindValue(fmt::dayKey(to));
    q.exec();
    while (q.next())
        out.insert(fmt::fromDayKey(q.value(0).toString()), q.value(1).toString());
    return out;
}

void Database::setDayTitle(const QDate& day, const QString& title)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO days(day, title) VALUES(?, ?) "
              "ON CONFLICT(day) DO UPDATE SET title = excluded.title");
    q.addBindValue(fmt::dayKey(day));
    q.addBindValue(title.trimmed());
    q.exec();
}

Database::DayDiary Database::dayDiary(const QDate& day) const
{
    QSqlQuery q(m_db);
    q.prepare("SELECT note, mood FROM days WHERE day = ?");
    q.addBindValue(fmt::dayKey(day));
    q.exec();
    DayDiary d;
    if (q.next()) { d.note = q.value(0).toString(); d.mood = q.value(1).toInt(); }
    return d;
}

QHash<QDate, Database::DayDiary> Database::dayDiaries(const QDate& from, const QDate& to) const
{
    QHash<QDate, DayDiary> out;
    QSqlQuery q(m_db);
    q.prepare("SELECT day, note, mood FROM days WHERE day BETWEEN ? AND ? AND (note <> '' OR mood > 0)");
    q.addBindValue(fmt::dayKey(from));
    q.addBindValue(fmt::dayKey(to));
    q.exec();
    while (q.next()) out.insert(fmt::fromDayKey(q.value(0).toString()), {q.value(1).toString(), q.value(2).toInt()});
    return out;
}

void Database::setDayNote(const QDate& day, const QString& note)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO days(day, note) VALUES(?, ?) ON CONFLICT(day) DO UPDATE SET note = excluded.note");
    q.addBindValue(fmt::dayKey(day));
    q.addBindValue(note.trimmed());
    q.exec();
}

void Database::setDayMood(const QDate& day, int mood)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO days(day, mood) VALUES(?, ?) ON CONFLICT(day) DO UPDATE SET mood = excluded.mood");
    q.addBindValue(fmt::dayKey(day));
    q.addBindValue(qBound(0, mood, 5));
    q.exec();
}

// ---------------------------------------------------------------------------
// Pomodoros
// ---------------------------------------------------------------------------
Pomodoro Database::readPomodoro(const QSqlQuery& q)
{
    Pomodoro p;
    p.id         = q.value(0).toLongLong();
    p.folderId   = q.value(1).toLongLong();
    p.day        = fmt::fromDayKey(q.value(2).toString());
    p.startedAt  = q.value(3).toLongLong();
    p.endedAt    = q.value(4).toLongLong();
    p.plannedSec = q.value(5).toInt();
    p.studiedSec = q.value(6).toInt();
    p.status     = PomoStatus(q.value(7).toInt());
    p.linked     = q.value(8).toInt() != 0;
    p.note       = q.value(9).toString();
    p.segments   = q.value(10).toString();
    p.manual     = q.value(11).toInt() != 0;
    return p;
}

#define POMO_COLUMNS "id, COALESCE(folder_id, 0), day, started_at, ended_at, planned_sec, studied_sec, status, linked, note, segments, manual"

qint64 Database::insertPomodoro(const Pomodoro& p)
{
    QSqlQuery q(m_db);
    // Con id > 0 se reinserta con el mismo id (deshacer un borrado).
    q.prepare(QStringLiteral("INSERT INTO pomodoros(%1folder_id, day, started_at, ended_at, planned_sec, studied_sec, status, linked, note, segments, manual) "
                             "VALUES(%2?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)")
                  .arg(p.id > 0 ? QStringLiteral("id, ") : QString(), p.id > 0 ? QStringLiteral("?, ") : QString()));
    if (p.id > 0) q.addBindValue(p.id);
    q.addBindValue(p.folderId > 0 ? QVariant(p.folderId) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(fmt::dayKey(p.day));
    q.addBindValue(p.startedAt);
    q.addBindValue(p.endedAt);
    q.addBindValue(p.plannedSec);
    q.addBindValue(p.studiedSec);
    q.addBindValue(int(p.status));
    q.addBindValue(p.linked ? 1 : 0);
    q.addBindValue(p.note.isNull() ? QStringLiteral("") : p.note);   // NULL no entra en NOT NULL
    q.addBindValue(p.segments.isNull() ? QStringLiteral("") : p.segments);
    q.addBindValue(p.manual ? 1 : 0);
    if (!q.exec()) {
        m_error = q.lastError().text();
        return 0;
    }
    return q.lastInsertId().toLongLong();
}

qint64 Database::insertPomodoroWithUid(const Pomodoro& p, const QString& uid)
{
    if (uid.isEmpty()) return insertPomodoro(p);
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO pomodoros(uid, folder_id, day, started_at, ended_at, planned_sec, studied_sec, status, linked, note, segments, manual) "
              "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(uid);
    q.addBindValue(p.folderId > 0 ? QVariant(p.folderId) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(fmt::dayKey(p.day));
    q.addBindValue(p.startedAt);
    q.addBindValue(p.endedAt);
    q.addBindValue(p.plannedSec);
    q.addBindValue(p.studiedSec);
    q.addBindValue(int(p.status));
    q.addBindValue(p.linked ? 1 : 0);
    q.addBindValue(p.note.isNull() ? QStringLiteral("") : p.note);
    q.addBindValue(p.segments.isNull() ? QStringLiteral("") : p.segments);
    q.addBindValue(p.manual ? 1 : 0);
    if (!q.exec()) {
        m_error = q.lastError().text();
        return 0;
    }
    return q.lastInsertId().toLongLong();
}

void Database::setPomodoroDevice(qint64 id, const QString& device)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE pomodoros SET device = ? WHERE id = ? AND device <> ?");
    q.addBindValue(device);
    q.addBindValue(id);
    q.addBindValue(device);
    q.exec();
}

QString Database::uidFor(const char* table, qint64 id) const
{
    if (id <= 0) return {};
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT uid FROM %1 WHERE id = ?").arg(QLatin1String(table)));
    q.addBindValue(id);
    return q.exec() && q.next() ? q.value(0).toString() : QString();
}

qint64 Database::idForUid(const char* table, const QString& uid) const
{
    if (uid.isEmpty()) return 0;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT id FROM %1 WHERE uid = ?").arg(QLatin1String(table)));
    q.addBindValue(uid);
    return q.exec() && q.next() ? q.value(0).toLongLong() : 0;
}

void Database::updatePomodoro(const Pomodoro& p)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE pomodoros SET folder_id = ?, ended_at = ?, planned_sec = ?, studied_sec = ?, status = ?, segments = ? "
              "WHERE id = ?");
    q.addBindValue(p.folderId > 0 ? QVariant(p.folderId) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(p.endedAt);
    q.addBindValue(p.plannedSec);
    q.addBindValue(p.studiedSec);
    q.addBindValue(int(p.status));
    q.addBindValue(p.segments.isNull() ? QStringLiteral("") : p.segments);
    q.addBindValue(p.id);
    q.exec();
}

void Database::setPomodoroFolder(qint64 id, qint64 folderId)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE pomodoros SET folder_id = ? WHERE id = ?");
    q.addBindValue(folderId > 0 ? QVariant(folderId) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(id);
    q.exec();
}

void Database::setPomodoroNote(qint64 id, const QString& note)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE pomodoros SET note = ? WHERE id = ?");
    q.addBindValue(note.isNull() ? QStringLiteral("") : note.trimmed());
    q.addBindValue(id);
    q.exec();
}

void Database::setPomodoroDuration(qint64 id, int studiedSec)
{
    // Corregir cuánto duró uno terminado: si fue más largo que lo pactado, se
    // agranda también lo pactado (así se ve completo).
    QSqlQuery q(m_db);
    q.prepare("UPDATE pomodoros SET studied_sec = ?, planned_sec = MAX(planned_sec, ?), ended_at = started_at + ? "
              "WHERE id = ?");
    q.addBindValue(studiedSec);
    q.addBindValue(studiedSec);
    q.addBindValue(studiedSec);
    q.addBindValue(id);
    q.exec();
}

void Database::deletePomodoro(qint64 id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM pomodoros WHERE id = ?");
    q.addBindValue(id);
    q.exec();
}

std::optional<Pomodoro> Database::pomodoro(qint64 id) const
{
    QSqlQuery q(m_db);
    q.prepare("SELECT " POMO_COLUMNS " FROM pomodoros WHERE id = ?");
    q.addBindValue(id);
    q.exec();
    if (!q.next()) return std::nullopt;
    return readPomodoro(q);
}

QVector<Pomodoro> Database::pomodorosBetween(const QDate& from, const QDate& to) const
{
    QVector<Pomodoro> out;
    QSqlQuery q(m_db);
    q.prepare("SELECT " POMO_COLUMNS " FROM pomodoros WHERE day BETWEEN ? AND ? ORDER BY started_at, id");
    q.addBindValue(fmt::dayKey(from));
    q.addBindValue(fmt::dayKey(to));
    q.exec();
    while (q.next()) out.append(readPomodoro(q));
    return out;
}

QVector<Pomodoro> Database::pomodorosWithStatus(PomoStatus st) const
{
    QVector<Pomodoro> out;
    QSqlQuery q(m_db);
    // Solo los de este aparato (device = ''): uno que llegó del celu corriendo no es nuestro para cerrar.
    q.prepare("SELECT " POMO_COLUMNS " FROM pomodoros WHERE status = ? AND device = '' ORDER BY started_at, id");
    q.addBindValue(int(st));
    q.exec();
    while (q.next()) out.append(readPomodoro(q));
    return out;
}

QSet<QDate> Database::studiedDays() const
{
    QSet<QDate> out;
    QSqlQuery q(m_db);
    q.exec("SELECT DISTINCT day FROM pomodoros");
    while (q.next()) out.insert(fmt::fromDayKey(q.value(0).toString()));
    return out;
}

QHash<qint64, qint64> Database::studyByFolder(const QDate& from, const QDate& to) const
{
    QHash<qint64, qint64> out;
    QSqlQuery q(m_db);
    if (from.isValid() && to.isValid()) {
        q.prepare("SELECT COALESCE(folder_id, 0), SUM(studied_sec) FROM pomodoros "
                  "WHERE day BETWEEN ? AND ? GROUP BY folder_id");
        q.addBindValue(fmt::dayKey(from));
        q.addBindValue(fmt::dayKey(to));
        q.exec();
    } else {
        q.exec("SELECT COALESCE(folder_id, 0), SUM(studied_sec) FROM pomodoros GROUP BY folder_id");
    }
    while (q.next()) out.insert(q.value(0).toLongLong(), q.value(1).toLongLong());
    // M11: en el histórico completo también cuentan las horas previas (las de papel).
    if (!from.isValid() || !to.isValid()) {
        const auto prior = priorByFolder();
        for (auto it = prior.cbegin(); it != prior.cend(); ++it) out[it.key()] += it.value();
    }
    return out;
}

QHash<qint64, QString> Database::folderColors() const
{
    QHash<qint64, QString> out;
    QSqlQuery q(m_db);
    q.exec("SELECT id, color FROM folders WHERE color <> ''");
    while (q.next()) out.insert(q.value(0).toLongLong(), q.value(1).toString());
    return out;
}

void Database::setFolderKind(qint64 id, const QString& kind)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE folders SET kind = ? WHERE id = ?");
    q.addBindValue(kind.isNull() ? QStringLiteral("") : kind);
    q.addBindValue(id);
    q.exec();
}

void Database::setFolderColor(qint64 id, const QString& color)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE folders SET color = ? WHERE id = ?");
    q.addBindValue(color.isNull() ? QStringLiteral("") : color);
    q.addBindValue(id);
    q.exec();
}

QHash<qint64, qint64> Database::priorByFolder() const
{
    QHash<qint64, qint64> out;
    QSqlQuery q(m_db);
    q.exec("SELECT id, prior_sec FROM folders WHERE prior_sec > 0");
    while (q.next()) out.insert(q.value(0).toLongLong(), q.value(1).toLongLong());
    return out;
}

void Database::setFolderPriorSeconds(qint64 id, qint64 seconds)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE folders SET prior_sec = ? WHERE id = ?");
    q.addBindValue(qMax<qint64>(0, seconds));
    q.addBindValue(id);
    q.exec();
}

// ---------------------------------------------------------------------------
// Intervalos
// ---------------------------------------------------------------------------
qint64 Database::insertInterval(IntervalKind kind, const QDate& day, qint64 startedAt, qint64 seconds)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO intervals(kind, day, started_at, seconds) VALUES(?, ?, ?, ?)");
    q.addBindValue(int(kind));
    q.addBindValue(fmt::dayKey(day));
    q.addBindValue(startedAt);
    q.addBindValue(seconds);
    if (!q.exec()) {
        m_error = q.lastError().text();
        return 0;
    }
    return q.lastInsertId().toLongLong();
}

void Database::updateIntervalSeconds(qint64 id, qint64 seconds)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE intervals SET seconds = ? WHERE id = ?");
    q.addBindValue(seconds);
    q.addBindValue(id);
    q.exec();
}

void Database::setIntervalsKind(const QVector<qint64>& ids, IntervalKind kind)
{
    if (ids.isEmpty()) return;
    m_db.transaction();
    QSqlQuery q(m_db);
    q.prepare("UPDATE intervals SET kind = ? WHERE id = ?");
    for (qint64 id : ids) {
        q.addBindValue(int(kind));
        q.addBindValue(id);
        q.exec();
    }
    m_db.commit();
}

void Database::addSessionEnd(qint64 atSec)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT OR IGNORE INTO session_ends(at) VALUES(?)");
    q.addBindValue(atSec);
    q.exec();
}

QVector<qint64> Database::sessionEnds(qint64 fromSec, qint64 toSec) const
{
    QVector<qint64> out;
    QSqlQuery q(m_db);
    q.prepare("SELECT at FROM session_ends WHERE at BETWEEN ? AND ? ORDER BY at");
    q.addBindValue(fromSec);
    q.addBindValue(toSec);
    q.exec();
    while (q.next()) out.append(q.value(0).toLongLong());
    return out;
}

QVector<Interval> Database::intervalsBetween(const QDate& from, const QDate& to) const
{
    QVector<Interval> out;
    QSqlQuery q(m_db);
    q.prepare("SELECT id, kind, day, started_at, seconds FROM intervals WHERE day BETWEEN ? AND ?");
    q.addBindValue(fmt::dayKey(from));
    q.addBindValue(fmt::dayKey(to));
    q.exec();
    // Beta 34: una pausa o un tiempo muerto cuenta hasta un tope; lo que pasa (PC dormida, pausa olvidada) queda como inactivo.
    // Se aplica al leer, así también corrige lo ya guardado.
    const qint64 pauseCap = qint64(qMax(1, setting("pause_cap_min", 30).toInt())) * 60;
    const qint64 undueCap = qint64(qMax(5, setting("session_gap_min", 60).toInt())) * 60;
    while (q.next()) {
        Interval i;
        i.id        = q.value(0).toLongLong();
        i.kind      = IntervalKind(q.value(1).toInt());
        i.day       = fmt::fromDayKey(q.value(2).toString());
        i.startedAt = q.value(3).toLongLong();
        i.seconds   = q.value(4).toLongLong();
        if (i.kind == IntervalKind::Pause) i.seconds = qMin(i.seconds, pauseCap);
        else if (i.kind == IntervalKind::Undue) i.seconds = qMin(i.seconds, undueCap);
        out.append(i);
    }
    return out;
}

// ---------------------------------------------------------------------------
// Hitos y ajustes
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Metas (M7)
// ---------------------------------------------------------------------------
QVector<GoalRule> Database::goals() const
{
    QVector<GoalRule> out;
    QSqlQuery q(m_db);
    q.exec("SELECT id, title, spec, start_day, COALESCE(end_day, ''), weekdays FROM goals ORDER BY id");
    while (q.next()) {
        GoalRule r;
        r.id = q.value(0).toLongLong();
        r.title = q.value(1).toString();
        r.spec = q.value(2).toString();
        r.start = fmt::fromDayKey(q.value(3).toString());
        const QString end = q.value(4).toString();
        if (!end.isEmpty()) r.end = fmt::fromDayKey(end);
        r.weekdays = q.value(5).toInt();
        out.append(r);
    }
    return out;
}

static QVariant nonNull(const QString& s) { return s.isNull() ? QStringLiteral("") : s; }

qint64 Database::insertGoal(const GoalRule& r)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO goals(title, spec, start_day, end_day, weekdays, created_at) VALUES(?, ?, ?, ?, ?, ?)");
    q.addBindValue(nonNull(r.title));
    q.addBindValue(nonNull(r.spec));
    q.addBindValue(fmt::dayKey(r.start));
    q.addBindValue(r.end.isValid() ? QVariant(fmt::dayKey(r.end)) : QVariant(QMetaType(QMetaType::QString)));
    q.addBindValue(r.weekdays);
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    if (!q.exec()) { m_error = q.lastError().text(); return 0; }
    return q.lastInsertId().toLongLong();
}

void Database::updateGoal(const GoalRule& r)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE goals SET title = ?, spec = ?, start_day = ?, end_day = ?, weekdays = ? WHERE id = ?");
    q.addBindValue(nonNull(r.title));
    q.addBindValue(nonNull(r.spec));
    q.addBindValue(fmt::dayKey(r.start));
    q.addBindValue(r.end.isValid() ? QVariant(fmt::dayKey(r.end)) : QVariant(QMetaType(QMetaType::QString)));
    q.addBindValue(r.weekdays);
    q.addBindValue(r.id);
    q.exec();
}

void Database::deleteGoal(qint64 id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM goals WHERE id = ?");
    q.addBindValue(id);
    q.exec();
}

void Database::restoreGoals(const QVector<GoalRule>& rules)
{
    m_db.transaction();
    QSqlQuery(m_db).exec("DELETE FROM goals");
    for (const GoalRule& r : rules) {
        QSqlQuery q(m_db);
        q.prepare("INSERT INTO goals(id, title, spec, start_day, end_day, weekdays, created_at) VALUES(?, ?, ?, ?, ?, ?, ?)");
        q.addBindValue(r.id);
        q.addBindValue(nonNull(r.title));
        q.addBindValue(nonNull(r.spec));
        q.addBindValue(fmt::dayKey(r.start));
        q.addBindValue(r.end.isValid() ? QVariant(fmt::dayKey(r.end)) : QVariant(QMetaType(QMetaType::QString)));
        q.addBindValue(r.weekdays);
        q.addBindValue(QDateTime::currentSecsSinceEpoch());
        q.exec();
    }
    m_db.commit();
}

bool Database::backupTo(const QString& path)
{
    QSqlQuery q(m_db);
    q.prepare("VACUUM INTO ?");
    q.addBindValue(path);
    if (!q.exec()) { m_error = q.lastError().text(); return false; }
    return true;
}

bool Database::markMilestone(qint64 folderId, int hours)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT OR IGNORE INTO milestones(folder_id, hours, reached_at) VALUES(?, ?, ?)");
    q.addBindValue(folderId);
    q.addBindValue(hours);
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    return q.exec() && q.numRowsAffected() > 0;
}

QVariant Database::setting(const QString& key, const QVariant& def) const
{
    QSqlQuery q(m_db);
    q.prepare("SELECT value FROM settings WHERE key = ?");
    q.addBindValue(key);
    q.exec();
    return q.next() ? q.value(0) : def;
}

void Database::setSetting(const QString& key, const QVariant& value)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO settings(key, value) VALUES(?, ?) "
              "ON CONFLICT(key) DO UPDATE SET value = excluded.value");
    q.addBindValue(key);
    q.addBindValue(value.toString());
    q.exec();
}
