#include "core/SessionController.h"
#include "core/Format.h"
#include "core/DayClock.h"

#include <QDateTime>

namespace {
constexpr qint64 kPersistEveryMs = 5000;
constexpr int    kTickMs = 250;
constexpr int    kMinStudySec = 60;   // menos de esto no cuenta como pomodoro
} // namespace

SessionController::SessionController(Database* db, Clock clock, bool autoTick, QObject* parent)
    : QObject(parent)
    , m_db(db)
    , m_clock(clock ? std::move(clock) : Clock([] { return QDateTime::currentMSecsSinceEpoch(); }))
{
    m_lastMs = now();
    if (autoTick) {
        m_timer.setInterval(kTickMs);
        m_timer.setTimerType(Qt::CoarseTimer);
        connect(&m_timer, &QTimer::timeout, this, &SessionController::tick);
        m_timer.start();
    }
}

QDate SessionController::today() const
{
    return dayclock::logicalDate(QDateTime::fromMSecsSinceEpoch(now()));
}

bool SessionController::inProgress() const
{
    return m_state == State::Running || m_state == State::Paused ||
           m_state == State::Break || m_state == State::BreakOver;
}

SessionController::IvKind SessionController::kindFor(State s)
{
    switch (s) {
    case State::Ready:
    case State::WorkDone:
    case State::BreakOver: return IvKind::Pending;
    case State::Break:     return IvKind::Break;
    case State::Paused:    return IvKind::Pause;   // Mejoras 7.0: pausa dentro del pomodoro = recreo indebido
    default:               return IvKind::None;
    }
}

// ---------------------------------------------------------------------------
// Configuración
// ---------------------------------------------------------------------------
bool SessionController::switchWouldPark(qint64 id) const
{
    return m_hasPomo && m_pomo.folderId != id && m_pomoMs >= qint64(kMinStudySec) * 1000;
}

void SessionController::setFolderId(qint64 id)
{
    // Espejo: cambiar la actividad de un pomodoro que corre es tomar el reloj;
    // en los demás estados solo se elige la del próximo (sin tocar nada).
    if (m_passive) {
        if (m_hasPomo && m_pomo.folderId != id) takeOver();
        else { m_folderId = id; return; }
    }
    tick();
    if (!m_hasPomo || m_pomo.folderId == id) {
        m_folderId = id;
        // Volviste a una actividad con un pomodoro en pausa: aparece pausado,
        // listo para seguir. Durante un recreo se espera a que le des play.
        if (!m_hasPomo && m_state != State::Break) restoreParked(id);
        return;
    }
    if (!switchWouldPark(id)) {
        // Recién arrancado (menos de 1 minuto): fue un error de actividad, se corrige.
        moveCurrentTo(id);
        return;
    }
    parkCurrent();
    m_folderId = id;
    if (!restoreParked(id)) setState(State::Ready);
}

void SessionController::moveCurrentTo(qint64 id)
{
    takeOver();
    m_folderId = id;
    if (m_hasPomo && m_pomo.folderId != id) {
        m_pomo.folderId = id;
        m_db->setPomodoroFolder(m_pomo.id, id);
        emit pomodoroChanged();
    }
}

QHash<qint64, int> SessionController::parkedSeconds() const
{
    QHash<qint64, int> out;
    for (auto it = m_parked.cbegin(); it != m_parked.cend(); ++it)
        out.insert(it.key(), int(it->ms / 1000));
    return out;
}

void SessionController::discardCurrent()
{
    takeOver();
    tick();
    if (!m_hasPomo) return;
    m_midBreak = false;
    if (m_pomo.baseSec() > 0) {
        // Extendido: se descarta solo el tramo nuevo; lo anterior queda guardado.
        m_pomoMs = qint64(m_pomo.baseSec()) * 1000;
        finishPomodoro();
        setState(State::Ready);
        return;
    }
    m_db->deletePomodoro(m_pomo.id);
    m_hasPomo = false;
    emit pomodoroSaved(0);
    setState(m_lastPomoId ? State::Ready : State::Idle);
}

void SessionController::deleteParked(qint64 pomodoroId)
{
    for (auto it = m_parked.begin(); it != m_parked.end(); ++it) {
        if (it->pomo.id != pomodoroId) continue;
        m_db->deletePomodoro(pomodoroId);
        m_parked.erase(it);
        emit pomodoroChanged();
        return;
    }
}

bool SessionController::moveParked(qint64 pomodoroId, qint64 folderId)
{
    for (auto it = m_parked.begin(); it != m_parked.end(); ++it) {
        if (it->pomo.id != pomodoroId) continue;
        if (it.key() == folderId) return true;
        if (m_parked.contains(folderId)) return false;
        Parked pk = *it;
        m_parked.erase(it);
        pk.pomo.folderId = folderId;
        m_db->setPomodoroFolder(pomodoroId, folderId);
        m_parked.insert(folderId, pk);
        emit pomodoroChanged();
        return true;
    }
    return false;
}

void SessionController::parkCurrent()
{
    if (!m_hasPomo) return;
    m_pomo.studiedSec = int(m_pomoMs / 1000);
    m_pomo.endedAt = now() / 1000;
    m_pomo.status = PomoStatus::Parked;
    m_db->updatePomodoro(m_pomo);
    m_parked.insert(m_pomo.folderId, Parked{m_pomo, m_pomoMs});
    m_hasPomo = false;
    emit pomodoroChanged();
}

bool SessionController::restoreParked(qint64 folder)
{
    if (m_hasPomo || !m_parked.contains(folder)) return false;
    const Parked pk = m_parked.take(folder);
    m_pomo = pk.pomo;
    m_pomoMs = pk.ms;
    m_pomo.status = PomoStatus::Running;
    m_db->updatePomodoro(m_pomo);
    m_hasPomo = true;
    m_folderId = folder;
    setState(State::Paused);
    emit pomodoroChanged();
    return true;
}

// Fin del día: los pomodoros en pausa que no se retomaron se cierran con lo que llevaban.
void SessionController::finishParked()
{
    for (const Parked& pk : std::as_const(m_parked)) {
        Pomodoro p = pk.pomo;
        p.studiedSec = int(pk.ms / 1000);
        if (p.studiedSec < kMinStudySec) {
            m_db->deletePomodoro(p.id);
            continue;
        }
        p.status = PomoStatus::Completed;
        m_db->updatePomodoro(p);
        emit studyRecorded(p.folderId, p.studiedSec);
        emit pomodoroSaved(p.id);
    }
    m_parked.clear();
}

void SessionController::setWorkSec(int sec) { m_workSec = qMax(60, sec); }
void SessionController::setBreakSec(int sec) { m_breakSec = qMax(60, sec); }

// ---------------------------------------------------------------------------
// Reloj
// ---------------------------------------------------------------------------
void SessionController::tick()
{
    const qint64 t = now();
    const qint64 delta = qMax<qint64>(0, t - m_lastMs);
    m_lastMs = t;
    if (m_state == State::Idle) return;

    m_stateMs += delta;
    if (m_passive) { passiveTick(delta); emit ticked(); return; }

    switch (m_state) {
    case State::Running: {
        const qint64 plannedMs = qint64(m_pomo.plannedSec) * 1000;
        m_pomoMs += delta;
        if (m_pomoMs >= plannedMs) {
            const qint64 over = m_pomoMs - plannedMs;
            m_pomoMs = plannedMs;
            const qint64 id = m_pomo.id;
            finishPomodoro();
            setState(State::WorkDone);
            addToInterval(over);
            emit pomodoroCompleted(id);
        }
        break;
    }
    case State::Break: {
        if (m_breakPaused) { addToInterval(delta); break; }   // en pausa: no avanza, y es tiempo indebido
        m_breakMs += delta;
        if (m_breakMs >= m_breakPlannedMs) {
            const qint64 over = m_breakMs - m_breakPlannedMs;
            m_breakMs = m_breakPlannedMs;
            addToInterval(delta - over);
            setState(State::BreakOver);
            addToInterval(over);
            emit breakFinished();
        } else {
            addToInterval(delta);
        }
        break;
    }
    default:
        addToInterval(delta);
        break;
    }

    if (t - m_lastPersistMs >= kPersistEveryMs) persist();
    emit ticked();
}

// ---------------------------------------------------------------------------
// Acciones
// ---------------------------------------------------------------------------
void SessionController::start()
{
    takeOver();
    tick();
    if (m_state == State::Running || m_state == State::Paused || m_state == State::Break) return;
    // Si esta actividad tenía un pomodoro en pausa, se sigue ese.
    if (restoreParked(m_folderId)) {
        setState(State::Running);
        return;
    }
    startPomodoro(false);
}

void SessionController::startPomodoro(bool linked)
{
    const qint64 t = now();
    m_pomo = Pomodoro{};
    m_pomo.folderId   = m_folderId;
    m_pomo.day        = today();
    m_pomo.startedAt  = t / 1000;
    m_pomo.endedAt    = t / 1000;
    m_pomo.plannedSec = m_workSec;
    m_pomo.status     = PomoStatus::Running;
    m_pomo.linked     = linked;
    m_pomo.id         = m_db->insertPomodoro(m_pomo);
    m_pomoMs  = 0;
    m_hasPomo = true;

    setState(State::Running);
    emit pomodoroStarted(m_pomo.id);
}

void SessionController::pause()
{
    takeOver();
    tick();
    if (m_state != State::Running) return;
    persist();
    setState(State::Paused);
}

void SessionController::restartPomodoro()
{
    takeOver();
    tick();
    if ((m_state != State::Running && m_state != State::Paused) || !m_hasPomo) return;
    const qint64 t = now();
    // Lo corrido no se guarda: el pomodoro vuelve a empezar con la misma duración y actividad.
    m_pomo.plannedSec = qMax(kMinStudySec, m_pomo.plannedSec - m_pomo.baseSec());
    m_pomo.segments.clear();
    m_pomo.studiedSec = 0;
    m_pomo.startedAt = t / 1000;
    m_pomo.endedAt = t / 1000;
    m_pomo.status = PomoStatus::Running;
    m_db->updatePomodoro(m_pomo);
    m_pomoMs = 0;
    setState(State::Running);
    persist();
    emit pomodoroStarted(m_pomo.id);
}

void SessionController::resume()
{
    takeOver();
    tick();
    if (m_state != State::Paused) return;
    setState(State::Running);
}

void SessionController::endPomodoro()
{
    takeOver();
    tick();
    if (m_state != State::Running && m_state != State::Paused) return;
    if (finishPomodoro()) setState(State::WorkDone);
    else                  setState(m_lastPomoId ? State::Ready : State::Idle);  // duró < 1 min
}

void SessionController::startBreak()
{
    takeOver();
    tick();
    if (m_state != State::WorkDone) return;
    setBank(0);   // Mejoras 4.0: tomaste un recreo de verdad: lo guardado ya no vale
    m_breakMs = 0;
    m_breakPlannedMs = qint64(m_breakSec) * 1000;
    setState(State::Break);
}

void SessionController::skipBreak()
{
    takeOver();
    tick();
    if (m_state != State::WorkDone) return;
    setBank(m_breakSec);   // el recreo que saltaste queda guardado (no se acumula con los anteriores: se reemplaza)
    if (restoreParked(m_folderId)) { setState(State::Running); return; }
    if (!skipWouldExtend()) { startPomodoro(true); return; }
    // Mejoras 3.0: se sigue el mismo pomodoro, más largo (25 → 50 con 25 por delante).
    Pomodoro p = *m_db->pomodoro(m_lastPomoId);
    QVector<int> segs = p.segmentList();
    if (segs.isEmpty()) segs.append(p.studiedSec);
    else segs.last() = p.studiedSec - p.baseSec();   // lo que de verdad duró el último tramo
    segs.append(m_workSec);
    QStringList l;
    for (int v : segs) l << QString::number(v);
    p.segments = l.join(QLatin1Char(','));
    p.plannedSec = p.studiedSec + m_workSec;
    p.status = PomoStatus::Running;
    m_db->updatePomodoro(p);
    m_pomo = p;
    m_pomoMs = qint64(p.studiedSec) * 1000;
    m_hasPomo = true;
    setState(State::Running);
    emit pomodoroStarted(m_pomo.id);
}

bool SessionController::skipWouldExtend() const
{
    if (m_lastPomoId <= 0) return false;
    const auto p = m_db->pomodoro(m_lastPomoId);
    return p && p->status == PomoStatus::Completed && p->folderId == m_folderId && p->day == today();
}

void SessionController::setBank(int sec)
{
    m_bankSec = qBound(0, sec, 60 * 60);
    m_db->setSetting("break_bank", QStringLiteral("%1|%2").arg(fmt::dayKey(today())).arg(m_bankSec));
    emit pomodoroChanged();
}

void SessionController::pauseBreak()
{
    takeOver();
    tick();
    if (m_state != State::Break || m_breakPaused) return;
    m_breakPaused = true;
    closeInterval();
    openInterval(IvKind::Pending);   // lo que dure la pausa queda pendiente → recreo indebido al volver
    emit pomodoroChanged();
}

void SessionController::resumeBreak()
{
    takeOver();
    tick();
    if (m_state != State::Break || !m_breakPaused) return;
    m_breakPaused = false;
    closeInterval();
    confirmPending();
    openInterval(IvKind::Break);
    emit pomodoroChanged();
}

void SessionController::takeBreakNow()
{
    takeOver();
    tick();
    if (!canTakeBreak()) return;
    persist();
    m_midBreak = true;
    m_breakMs = 0;
    m_breakPlannedMs = qint64(m_bankSec) * 1000;
    setState(State::Break);
}

// Terminó (o se cortó) el recreo a mitad de pomodoro: se descuenta lo tomado
// y el pomodoro sigue donde estaba.
void SessionController::endMidBreak()
{
    m_midBreak = false;
    setBank(m_bankSec - int((m_breakMs + 999) / 1000));
    setState(m_hasPomo ? State::Running : State::Ready);
}

void SessionController::endBreakEarly()
{
    takeOver();
    tick();
    if (m_state == State::Break && m_midBreak) { endMidBreak(); return; }
    if (m_state == State::Break) setState(State::Ready);
}

void SessionController::silenceAlarm()
{
    takeOver();
    tick();
    if (m_state == State::BreakOver && m_midBreak) { endMidBreak(); return; }
    if (m_state == State::BreakOver) setState(State::Ready);
}

void SessionController::closeDay(bool endOfDay)
{
    if (m_passive) {   // lo que corre es del otro aparato: acá no se cierra nada
        if (endOfDay) finishParked();
        releaseToIdle();
        m_lastPomoId = 0;
        return;
    }
    tick();
    if (endOfDay) finishParked();
    if (endOfDay) setBank(0);
    m_midBreak = false;
    if (m_state == State::Idle) return;
    finishPomodoro();
    // Lo que quedó pendiente no se confirma: era el final del día (inactivo).
    setState(State::Idle);
    m_pendingIds.clear();
    m_lastPomoId = 0;
}

void SessionController::recoverAfterRestart()
{
    // El recreo guardado vale por el día.
    const QStringList bank = m_db->setting("break_bank").toString().split(QLatin1Char('|'));
    m_bankSec = bank.size() == 2 && bank[0] == fmt::dayKey(today()) ? qBound(0, bank[1].toInt(), 3600) : 0;
    for (Pomodoro p : m_db->pomodorosWithStatus(PomoStatus::Running)) {
        if (p.studiedSec < kMinStudySec) {
            m_db->deletePomodoro(p.id);
        } else {
            p.status = PomoStatus::Completed;
            m_db->updatePomodoro(p);
        }
    }
    // Pomodoros en pausa: si son de hoy se pueden retomar; si son de otro día, ya terminaron.
    for (Pomodoro p : m_db->pomodorosWithStatus(PomoStatus::Parked)) {
        if (p.day == today()) {
            m_parked.insert(p.folderId, Parked{p, qint64(p.studiedSec) * 1000});
        } else if (p.studiedSec < kMinStudySec) {
            m_db->deletePomodoro(p.id);
        } else {
            p.status = PomoStatus::Completed;
            m_db->updatePomodoro(p);
        }
    }
    // Si cerraste la app hoy con tiempo muerto pendiente, sigue pendiente: si
    // volvés a estudiar hoy, cuenta como recreo indebido.
    // Lo de antes de un "Me voy" no (ya quedó como inactivo).
    const QDate d = today();
    const qint64 ended = m_db->setting("session/ended_at", 0).toLongLong();
    for (const Interval& i : m_db->intervalsBetween(d, d))
        if (i.kind == IntervalKind::Pending && i.startedAt >= ended) m_pendingIds.append(i.id);
}

// Mejoras 2.0: "Me voy". Cierra lo que haya (guarda el pomodoro si pasó un
// minuto) y el tiempo hasta que vuelvas no cuenta como recreo indebido.
void SessionController::endSession()
{
    takeOver();   // si lo manejaba el otro aparato, se cierra en los dos
    closeDay(false);
    m_db->setSetting("session/ended_at", now() / 1000);
    m_db->addSessionEnd(now() / 1000);   // Mejoras 5.1: corta la sesión para la cuenta de sesiones
}

// ---------------------------------------------------------------------------
// Internos
// ---------------------------------------------------------------------------
void SessionController::setState(State s)
{
    if (s == m_state) return;
    const IvKind newKind = m_passive ? IvKind::None : kindFor(s);
    if (newKind != m_ivKind) {
        closeInterval();
        // Volviste a estudiar (o arrancaste un recreo): el tiempo muerto de
        // antes era un recreo indebido.
        if (s == State::Running || s == State::Break) confirmPending();
        if (newKind != IvKind::None) openInterval(newKind);
    }
    if (s != State::Break) m_breakPaused = false;
    m_state = s;
    m_stateMs = 0;
    emit stateChanged(s);
}

void SessionController::openInterval(IvKind kind)
{
    m_ivKind = kind;
    m_ivMs = 0;
    m_ivDay = today();
    m_ivId = m_db->insertInterval(kind == IvKind::Break ? IntervalKind::Break : kind == IvKind::Pause ? IntervalKind::Pause : IntervalKind::Pending,
                                  m_ivDay, now() / 1000, 0);
    if (kind == IvKind::Pending) m_pendingIds.append(m_ivId);
}

void SessionController::closeInterval()
{
    if (m_ivKind == IvKind::None) return;
    m_db->updateIntervalSeconds(m_ivId, (m_ivMs + 500) / 1000);
    m_ivKind = IvKind::None;
    m_ivId = 0;
    m_ivMs = 0;
}

void SessionController::confirmPending()
{
    m_db->setIntervalsKind(m_pendingIds, IntervalKind::Undue);
    m_pendingIds.clear();
}

void SessionController::addToInterval(qint64 ms)
{
    if (m_ivKind == IvKind::None || ms <= 0) return;
    // Si pasó la medianoche, el resto va al día nuevo. Lo pendiente del día
    // anterior queda como inactivo para siempre.
    if (m_ivDay != today()) {
        const IvKind k = m_ivKind;
        closeInterval();
        m_pendingIds.clear();
        openInterval(k);
    }
    // Beta 34: la pausa con un pomodoro en curso deja de sumar al llegar al tope (30 min): lo que pasa (PC dormida, pausa
    // olvidada) no cuenta como recreo indebido, y lo que se ve en vivo coincide con las estadísticas.
    if (m_ivKind == IvKind::Pause) ms = qMin(ms, qMax<qint64>(0, qint64(qMax(1, m_db->setting("pause_cap_min", 30).toInt())) * 60000 - m_ivMs));
    m_ivMs += ms;
}

bool SessionController::finishPomodoro()
{
    if (!m_hasPomo) return false;
    m_pomo.studiedSec = int((m_pomoMs + 500) / 1000);
    // Mejoras 3.0: si es un pomodoro extendido, lo de antes ya estaba guardado.
    const int base = m_pomo.baseSec();
    if (m_pomo.studiedSec - base < kMinStudySec) {
        if (base > 0) {
            // El tramo nuevo duró menos de un minuto: queda como estaba antes de extenderlo.
            auto segs = m_pomo.segmentList();
            segs.removeLast();
            QStringList l;
            for (int v : segs) l << QString::number(v);
            m_pomo.segments = segs.size() > 1 ? l.join(QLatin1Char(',')) : QString();
            m_pomo.studiedSec = base;
            m_pomo.plannedSec = base;
            m_pomo.status = PomoStatus::Completed;
            m_db->updatePomodoro(m_pomo);
            m_lastPomoId = m_pomo.id;
            m_lastPomo = m_pomo;
            m_hasPomo = false;
            emit pomodoroSaved(0);
            return false;
        }
        // Menos de un minuto: no se registra.
        m_db->deletePomodoro(m_pomo.id);
        m_hasPomo = false;
        emit pomodoroSaved(0);
        return false;
    }
    m_pomo.endedAt    = now() / 1000;
    m_pomo.status     = PomoStatus::Completed;
    m_db->updatePomodoro(m_pomo);
    m_lastPomoId = m_pomo.id;
    m_lastPomo = m_pomo;
    m_hasPomo = false;
    emit studyRecorded(m_pomo.folderId, m_pomo.studiedSec - base);   // solo lo nuevo
    emit pomodoroSaved(m_pomo.id);
    return true;
}

void SessionController::persist()
{
    m_lastPersistMs = now();
    if (m_passive) return;
    if (m_hasPomo) {
        m_pomo.studiedSec = int(m_pomoMs / 1000);
        m_pomo.endedAt = now() / 1000;
        m_db->updatePomodoro(m_pomo);
    }
    if (m_ivKind != IvKind::None)
        m_db->updateIntervalSeconds(m_ivId, m_ivMs / 1000);
}

// ---------------------------------------------------------------------------
// Lectura
// ---------------------------------------------------------------------------
std::optional<Pomodoro> SessionController::currentPomodoro() const
{
    if (!m_hasPomo) return std::nullopt;
    Pomodoro p = m_pomo;
    p.studiedSec = int(m_pomoMs / 1000);
    return p;
}

double SessionController::progress() const
{
    if (!m_hasPomo || m_pomo.plannedSec <= 0) return 0.0;
    return qBound(0.0, double(m_pomoMs) / (m_pomo.plannedSec * 1000.0), 1.0);
}

int SessionController::remainingSec() const
{
    switch (m_state) {
    case State::Running:
    case State::Paused:
        return int((qint64(m_pomo.plannedSec) * 1000 - m_pomoMs + 999) / 1000);
    case State::Break:
        return int((m_breakPlannedMs - m_breakMs + 999) / 1000);
    default:
        return 0;
    }
}

int SessionController::stateElapsedSec() const { return int(m_stateMs / 1000); }

// ---------------------------------------------------------------------------
// En vivo (PC ↔ celu)
// ---------------------------------------------------------------------------
SessionController::LiveState SessionController::liveState() const
{
    LiveState s;
    s.state = m_state;
    s.folderId = m_folderId;
    s.breakMs = m_breakMs;
    s.breakPlannedMs = m_breakPlannedMs;
    s.midBreak = m_midBreak;
    s.breakPaused = m_breakPaused && m_state == State::Break;
    if (m_hasPomo) {
        s.pomo = m_pomo;
        s.pomoMs = m_pomoMs;
        s.pomoUid = m_passive ? m_passiveUid : m_db->uidFor("pomodoros", m_pomo.id);
    } else if (m_state == State::WorkDone || m_state == State::Break || m_state == State::BreakOver) {
        s.pomo = m_lastPomo;
        s.pomoMs = qint64(m_lastPomo.studiedSec) * 1000;
        s.pomoUid = m_passive ? m_passiveUid : (m_lastPomo.id ? m_db->uidFor("pomodoros", m_lastPomo.id) : QString());
    }
    return s;
}

void SessionController::adoptRemote(const LiveState& s, bool announce)
{
    if (!m_passive) {
        // Lo manejaba este aparato y el otro lo tomó: se cierra lo propio sin
        // tocar el pomodoro (ahora lo guarda el otro).
        tick();
        closeInterval();
        m_hasPomo = false;
    }
    m_passive = true;
    m_ivKind = IvKind::None;
    const State prev = m_state;
    if (s.folderId > 0) m_folderId = s.folderId;
    m_passiveUid = s.pomoUid;
    m_breakPaused = s.breakPaused && s.state == State::Break;
    m_midBreak = s.midBreak && (s.state == State::Break || s.state == State::BreakOver);
    m_hasPomo = s.state == State::Running || s.state == State::Paused || m_midBreak;
    m_pomo = s.pomo;
    m_pomoMs = s.pomoMs;
    if (!m_hasPomo) {
        m_lastPomo = s.pomo;
        m_lastPomo.studiedSec = int(s.pomoMs / 1000);
        m_lastPomoId = s.pomo.id;
    }
    m_breakMs = s.breakMs;
    m_breakPlannedMs = s.breakPlannedMs;
    m_lastMs = now();
    if (prev != s.state) {
        m_state = s.state;
        m_stateMs = 0;
        emit stateChanged(m_state);
        if (announce && prev == State::Running && s.state == State::WorkDone) emit pomodoroCompleted(s.pomo.id);
        if (announce && prev == State::Break && s.state == State::BreakOver) emit breakFinished();
    }
    emit pomodoroChanged();
    emit ticked();
}

void SessionController::releaseToIdle()
{
    if (!m_passive) {
        tick();
        closeInterval();
    }
    m_passive = false;
    m_passiveUid.clear();
    m_hasPomo = false;
    m_ivKind = IvKind::None;
    if (m_state != State::Idle) {
        m_state = State::Idle;
        m_stateMs = 0;
        m_releasing = true;
        emit stateChanged(m_state);
        m_releasing = false;
    }
    emit ticked();
}

// Espejo: el tiempo corre igual, pero sin guardar nada.
void SessionController::passiveTick(qint64 delta)
{
    if (m_state == State::Running) {
        const qint64 plannedMs = qint64(m_pomo.plannedSec) * 1000;
        m_pomoMs += delta;
        if (m_pomoMs >= plannedMs) {
            m_pomoMs = plannedMs;
            m_lastPomo = m_pomo;
            m_lastPomo.studiedSec = m_pomo.plannedSec;
            m_lastPomo.endedAt = now() / 1000;
            m_lastPomoId = m_pomo.id;
            m_hasPomo = false;
            m_state = State::WorkDone;
            m_stateMs = 0;
            emit stateChanged(m_state);
            emit pomodoroCompleted(m_lastPomo.id);
        }
    } else if (m_state == State::Break && !m_breakPaused) {
        m_breakMs += delta;
        if (m_breakMs >= m_breakPlannedMs) {
            m_breakMs = m_breakPlannedMs;
            m_state = State::BreakOver;
            m_stateMs = 0;
            emit stateChanged(m_state);
            emit breakFinished();
        }
    }
}

// Tocaste algo mientras era espejo: el reloj pasa a este aparato.
void SessionController::takeOver()
{
    if (!m_passive) return;
    tick();   // se pone al día (como espejo)
    m_passive = false;
    if (m_hasPomo) {
        // El pomodoro que corría allá sigue acá, con el mismo id global.
        Pomodoro p = m_pomo;
        p.status = PomoStatus::Running;
        p.studiedSec = int(m_pomoMs / 1000);
        p.endedAt = now() / 1000;
        qint64 id = m_db->idForUid("pomodoros", m_passiveUid);
        if (id <= 0) id = m_db->insertPomodoroWithUid(p, m_passiveUid);
        p.id = id;
        m_db->updatePomodoro(p);
        m_db->setPomodoroDevice(id, QString());   // ahora es de este aparato
        m_pomo = p;
    } else if (!m_passiveUid.isEmpty() && (m_state == State::WorkDone || m_state == State::Break || m_state == State::BreakOver)) {
        // El último pomodoro ya terminó. Si allá no llegó a guardarse (aparato
        // apagado o sin internet), se guarda acá.
        Pomodoro p = m_lastPomo;
        qint64 id = m_db->idForUid("pomodoros", m_passiveUid);
        const auto local = id > 0 ? m_db->pomodoro(id) : std::nullopt;
        if (!local || local->status == PomoStatus::Running || local->status == PomoStatus::Parked) {
            p.status = PomoStatus::Completed;
            if (p.endedAt <= p.startedAt) p.endedAt = p.startedAt + p.studiedSec;
            if (id <= 0) id = m_db->insertPomodoroWithUid(p, m_passiveUid);
            p.id = id;
            m_db->updatePomodoro(p);
            m_db->setPomodoroDevice(id, QString());
            if (p.studiedSec >= kMinStudySec) {
                emit studyRecorded(p.folderId, p.studiedSec);
                emit pomodoroSaved(id);
            }
        }
        m_lastPomo = p;
        m_lastPomo.id = id;
        m_lastPomoId = id;
    }
    m_passiveUid.clear();
    const IvKind k = (m_state == State::Break && m_breakPaused) ? IvKind::Pending : kindFor(m_state);
    if (k != IvKind::None) openInterval(k);
    m_lastPersistMs = 0;
    emit tookOver();
}
