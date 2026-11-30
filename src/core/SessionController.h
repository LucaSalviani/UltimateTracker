#pragma once

#include "core/Database.h"

#include <QHash>
#include <QObject>
#include <QTimer>
#include <functional>
#include <optional>

// Motor de la jornada de estudio. Es una máquina de estados que lleva el tiempo
// de cada pomodoro, recreo y "recreo indebido", y lo va guardando en la base.
//
//   Idle ──start──▶ Running ◀──resume── Paused
//                    │  ▲  │               ▲
//   (se cumple o     │  │  └──pause────────┘
//    endPomodoro)    ▼  │
//                  WorkDone ──startBreak──▶ Break ──(se cumple)──▶ BreakOver
//                    │                        │                       │
//                skipBreak               endBreakEarly           silenceAlarm
//         (arranca otro pomodoro     │                       │
//          "encadenado" al anterior) └──▶ Ready ◀────────────┘
//                                   │
//                                 start ──▶ Running
//
// Un pomodoro de menos de 1 minuto no se guarda.
//
// Cambiar de actividad a mitad de un pomodoro lo "estaciona": queda en pausa
// guardado para esa actividad y se retoma al volver a ella. Si no se retoma en
// el día, al cerrar el día se da por terminado con el tiempo que llevaba.
//
// La sesión es el día: no se "termina" a mano. closeDay() la cierra a la
// medianoche o al salir de la app.
//
// Tiempo muerto (Ready, Paused, WorkDone, BreakOver): se guarda como "pendiente".
// Si después volvés a estudiar o arrancás un recreo, era un recreo indebido.
// Si no volvés en todo el día, era el final de la jornada y cuenta como inactivo.
class SessionController : public QObject {
    Q_OBJECT
public:
    enum class State { Idle, Ready, Running, Paused, WorkDone, Break, BreakOver };
    Q_ENUM(State)

    // En vivo (PC ↔ celu): la foto del reloj para mandarle al otro aparato, y
    // lo que llega de él. Mientras el reloj lo maneja el otro, este queda
    // "espejo": cuenta igual pero no escribe nada; si tocás algo, lo toma.
    struct LiveState {
        State    state = State::Idle;
        QString  pomoUid;          // el pomodoro actual o el último terminado
        Pomodoro pomo;             // con ids locales (0 si todavía no llegó)
        qint64   pomoMs = 0;
        qint64   breakMs = 0;
        qint64   breakPlannedMs = 0;
        qint64   folderId = 0;
        bool     breakPaused = false; // recreo en pausa (cuenta como recreo indebido)
        bool     midBreak = false; // recreo a mitad de pomodoro (el pomodoro sigue después)
    };

    using Clock = std::function<qint64()>; // milisegundos epoch

    explicit SessionController(Database* db, Clock clock = {}, bool autoTick = true,
                               QObject* parent = nullptr);

    State state() const { return m_state; }
    // Hay algo corriendo que no conviene cortar (pomodoro, pausa o recreo).
    bool inProgress() const;

    // ---- Configuración del próximo pomodoro / recreo --------------------
    qint64 folderId() const { return m_folderId; }
    // Cambia la actividad. Si hay un pomodoro andando (más de 1 minuto) lo deja
    // en pausa para su actividad; si la nueva tenía uno en pausa, lo retoma.
    void   setFolderId(qint64 id);
    // true si cambiar a `id` va a dejar en pausa el pomodoro actual (para avisar antes).
    bool   switchWouldPark(qint64 id) const;
    // Corrige la actividad del pomodoro actual sin dejarlo en pausa.
    void   moveCurrentTo(qint64 id);
    // Pomodoros en pausa por actividad: actividad → segundos que llevaban.
    QHash<qint64, int> parkedSeconds() const;
    // Borrar el pomodoro actual (corriendo o pausado) sin guardarlo.
    void   discardCurrent();
    // Pomodoros en pausa por actividad: borrar o pasarlos a otra actividad.
    // moveParked devuelve false si la actividad destino ya tiene uno en pausa.
    void   deleteParked(qint64 pomodoroId);
    bool   moveParked(qint64 pomodoroId, qint64 folderId);
    int    workSec() const { return m_workSec; }
    void   setWorkSec(int sec);
    int    breakSec() const { return m_breakSec; }
    void   setBreakSec(int sec);

    // ---- Acciones --------------------------------------------------------
    void start();          // Idle / Ready / WorkDone / BreakOver → Running
    void pause();          // Running → Paused
    void resume();         // Paused → Running
    void endPomodoro();    // Running / Paused → WorkDone (guarda lo que llegó a correr)
    void restartPomodoro(); // Mejoras 7.0: descarta lo corrido y arranca el mismo pomodoro de cero
    void startBreak();     // WorkDone → Break
    void skipBreak();      // WorkDone → Running (el siguiente, pegado al anterior)
    void endBreakEarly();  // Break → Ready
    void silenceAlarm();   // BreakOver → Ready
    // * → Idle. Con endOfDay (medianoche) también se terminan los pomodoros en
    // pausa; al salir de la app quedan guardados para retomarlos hoy.
    void closeDay(bool endOfDay = true);

    // Avanza el reloj. Lo llama un QTimer interno (o los tests a mano).
    void tick();

    // Al abrir la app: un pomodoro que quedó "corriendo" (cierre o corte de luz)
    // se guarda hasta donde llegó, y se retoma el tiempo pendiente de hoy.
    void recoverAfterRestart();

    // Mejoras 3.0: recreo guardado. Solo queda guardado el último recreo que
    // salteaste (no se acumulan; tomar uno lo pone en cero) y se puede tomar a mitad de un pomodoro: se pausa, corre el recreo (legítimo,
    // no indebido) y al terminar seguís el mismo pomodoro.
    int  breakBankSec() const { return m_bankSec; }
    int  breakPlannedSec() const { return int(m_breakPlannedMs / 1000); }
    bool canTakeBreak() const { return !m_passive && m_hasPomo && m_bankSec >= 60 && (m_state == State::Running || m_state == State::Paused); }
    void takeBreakNow();
    bool midBreak() const { return m_midBreak; }
    // Mejoras 4.0: pausa del recreo. El tiempo en pausa cuenta como recreo indebido.
    bool breakPaused() const { return m_breakPaused; }
    void pauseBreak();
    void resumeBreak();
    // ¿"Seguir sin recreo" va a extender el pomodoro que terminó (en vez de abrir otro)?
    bool skipWouldExtend() const;

    // Mejoras 2.0: "Me voy": termina la sesión; lo que sigue no es recreo indebido.
    void endSession();
    bool canEndSession() const { return m_state != State::Idle && m_state != State::Running; }

    // ---- En vivo ----------------------------------------------------------
    LiveState liveState() const;
    // Copia lo que hace el otro aparato (queda espejo). announce: si al
    // ponerse al día se cumplió el pomodoro o el recreo, suena como acá.
    void adoptRemote(const LiveState& s, bool announce);
    // El otro aparato dejó el reloj quieto (o lo tomó y lo cerró): acá queda sin nada.
    void releaseToIdle();
    bool passive() const { return m_passive; }
    bool releasing() const { return m_releasing; }   // el cambio de estado viene de releaseToIdle

    // ---- Lectura para la interfaz --------------------------------------
    std::optional<Pomodoro> currentPomodoro() const;   // con el tiempo al día
    double progress() const;                           // 0..1 del pomodoro actual
    int    remainingSec() const;                       // pomodoro o recreo
    int    stateElapsedSec() const;                    // tiempo en el estado actual

signals:
    void stateChanged(SessionController::State state);
    void ticked();
    void pomodoroStarted(qint64 id);
    void pomodoroCompleted(qint64 id);          // se cumplió el tiempo (sonido de progreso)
    void pomodoroSaved(qint64 id);              // terminó (por tiempo o a mano); 0 = descartado
    void pomodoroChanged();                     // cambió la actividad del pomodoro en curso
    void studyRecorded(qint64 folderId, qint64 seconds); // para hitos
    void breakFinished();                       // alarma
    void tookOver();                            // este aparato tomó el reloj que manejaba el otro

private:
    enum class IvKind { None, Break, Pending, Pause };
    static IvKind kindFor(State s);

    qint64 now() const { return m_clock(); }
    QDate  today() const;
    void   setState(State s);
    void   openInterval(IvKind kind);
    void   closeInterval();
    void   addToInterval(qint64 ms);
    void   confirmPending();
    bool   finishPomodoro();   // false si duró menos del mínimo y se descartó
    void   parkCurrent();
    bool   restoreParked(qint64 folder);
    void   finishParked();
    void   startPomodoro(bool linked);
    void   persist();
    void   takeOver();         // si era espejo: el reloj pasa a ser de este aparato
    void   passiveTick(qint64 delta);

    Database* m_db;
    Clock     m_clock;
    QTimer    m_timer;

    State  m_state  = State::Idle;
    qint64 m_lastMs = 0;
    qint64 m_stateMs = 0;
    qint64 m_lastPersistMs = 0;

    qint64 m_folderId = 0;
    int    m_workSec  = 25 * 60;
    int    m_breakSec = 10 * 60;

    bool     m_hasPomo = false;
    Pomodoro m_pomo;
    qint64   m_pomoMs = 0;
    qint64   m_lastPomoId = 0;
    Pomodoro m_lastPomo;      // el último terminado (para mandarlo en vivo)

    int      m_bankSec = 0;       // recreo guardado (de los salteados)
    bool     m_breakPaused = false;
    bool     m_midBreak = false;  // el recreo en curso es a mitad de pomodoro
    void     setBank(int sec);
    void     endMidBreak();

    bool     m_passive = false;
    bool     m_releasing = false;
    QString  m_passiveUid;    // uid del pomodoro del otro aparato

    qint64 m_breakMs = 0;
    qint64 m_breakPlannedMs = 0;

    IvKind m_ivKind = IvKind::None;
    qint64 m_ivId = 0;
    qint64 m_ivMs = 0;
    QDate  m_ivDay;

    QVector<qint64> m_pendingIds;   // intervalos "pendientes" de hoy sin confirmar

    struct Parked { Pomodoro pomo; qint64 ms = 0; };
    QHash<qint64, Parked> m_parked; // actividad → pomodoro en pausa
};
