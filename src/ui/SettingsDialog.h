#pragma once

#include "core/Database.h"
#include "ui/Tiles.h"

#include <QDialog>

class QButtonGroup;
class QCheckBox;
class QLabel;
class QComboBox;
class QLineEdit;
class QListWidget;
class QSpinBox;
class QStackedWidget;

// Ajustes por secciones. Lee y guarda directo en la base (tabla settings);
// cuando se acepta, MainWindow vuelve a leer lo que necesita.
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    SettingsDialog(Database* db, QWidget* parent = nullptr);

    // M15: tema guardado (color + modo) → clave de paleta.
    static QString themeKey(Database* db);
    static void currentTheme(Database* db, QString* color, QString* mode);
    static void loadTileStyle(Database* db);   // M18

    bool openActivitiesRequested() const { return m_openActivities; }
    bool restartRequested() const { return m_restartRequested; }   // M20
    void showPage(int page);
    void accept() override;
    void reject() override;

protected:
    void keyPressEvent(QKeyEvent* e) override;

signals:
    void tileSizePreview(int percent);   // M23: vista previa del tamaño base
    void soundPreview(int which, int index, int volume);   // M27
public slots:
    void showSoundResult(bool ok, const QString& detail);
signals:
    void visorPreview(int style);                          // M34
    void groupPreview(int style);

private:
    QWidget* pageGeneral();
    QWidget* pageTimer();
    QWidget* pageAppearance();
    QWidget* pageTiles();   // M18
    QWidget* pageCelebrations();   // M32
    QWidget* pageSystem();
    QWidget* pageMilestones();   // M44
    QWidget* pageRoutine();      // Mejoras 5.1
    void resetSection(int page);   // M38: valores por defecto de la sección visible

    Database* m_db;
    QString   m_originalTheme;

    QListWidget*    m_nav;
    QStackedWidget* m_pages;

    // General
    QSpinBox*  m_work;
    QSpinBox*  m_break;
    QSpinBox*  m_jokers;
    QComboBox* m_dateFormat;
    QSpinBox*  m_dayStart;
    QListWidget* m_routineList = nullptr;
    void reloadRoutine();
    void editRoutine(qint64 id);
    QSpinBox*  m_sessionGap;
    QSpinBox*  m_pauseCap;
    QComboBox* m_goalInput;   // M17
    QComboBox* m_goalRunning; // B2-1
    QSpinBox* m_dailyPomos = nullptr;   // Mejoras 7.0
    QComboBox* m_goalStyle = nullptr;   // Mejoras 7.0
    QComboBox* m_goalBreak;   // Mejoras 2.0
    QCheckBox* m_notepad = nullptr;    // Mejoras 4.1
    QComboBox* m_monthMode = nullptr;  // Mejoras 5.0
    QCheckBox* m_moodOffer = nullptr;
    QCheckBox* m_startOffer = nullptr;
    QSpinBox*  m_startOfferHour = nullptr;
    QCheckBox* m_appTrack = nullptr;
    QCheckBox* m_closeToTray = nullptr;
    QCheckBox* m_guardOn = nullptr;      // Mejoras 3.0: distracciones
    QCheckBox* m_guardPause = nullptr;
    QSpinBox*  m_guardGrace = nullptr;
    QSpinBox*  m_guardSnooze = nullptr;
    QLineEdit* m_guardWords = nullptr;

    // Cronómetro
    QCheckBox* m_wheel;
    QSpinBox*  m_wheelStep;
    QCheckBox* m_type;
    QCheckBox* m_extraButtons;
    QSpinBox*  m_stepSmall;
    QSpinBox*  m_stepBig;
    QComboBox* m_soundChime;        // M27
    QComboBox* m_soundAchievement;
    QComboBox* m_soundAlarm;
    QSpinBox*  m_soundVolume;
    QCheckBox* m_soundToast = nullptr;     // Mejoras 2.0: también notificación de Windows
    QLabel*    m_soundResult = nullptr;

    // Apariencia
    QButtonGroup* m_themes;
    QButtonGroup* m_modes;
    QString       m_themeColor, m_themeMode;
    QCheckBox*    m_strong;             // M22
    bool          m_originalStrong = false;
    QComboBox*    m_size;
    QCheckBox*    m_resizable;
    QComboBox*    m_groupStyle;        // M8 → M24
    QCheckBox*    m_sizeModes[3];      // M16
    QCheckBox*    m_sizeButton;
    QComboBox*    m_sizeDefault;
    QCheckBox*    m_celebrations;      // M8
    QCheckBox*    m_activityColors;    // M25
    QComboBox*    m_celebrationStyles[3];  // M26 → M31: pomodoro, objetivo, hito
    QComboBox*    m_visorStyle;        // M31
    int           m_originalVisor = 0;
    int           m_originalGroup = 1;

    // Cuadraditos (M18)
    QComboBox* m_tileShape;
    QComboBox* m_tileMark;
    QComboBox* m_tileFill;
    QComboBox* m_tileComplete;
    QComboBox* m_tilePalette;   // M23
    QComboBox* m_tileBorder;
    QCheckBox* m_tileInverted;
    QCheckBox* m_tileStripe;
    QCheckBox* m_tileCaption;
    QComboBox* m_tileNumberPos;   // M29
    QComboBox* m_tileHighlight;
    QCheckBox* m_tilePrefix;
    class QSpinBox* m_tileSize;
    int        m_originalTileSize = 100;
    tiles::Style m_originalTiles;

    // Hitos (M44)
    class QDoubleSpinBox* m_markH[3];
    QSpinBox*  m_weeklyH;
    QCheckBox* m_msToggle[6];

    // Sistema
    QCheckBox* m_autostart;
    QCheckBox* m_greeting;
    QCheckBox* m_hotkey;
    QCheckBox* m_quietFullscreen;
    QCheckBox* m_backup;
    QLineEdit* m_backupDir;
    QCheckBox* m_devMode;            // M20
    bool       m_restartRequested = false;
    bool       m_openActivities = false;
};
