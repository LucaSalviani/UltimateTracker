cmake_minimum_required(VERSION 3.21)
project(UltimateTracker VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Sql Widgets Multimedia Network)
qt_standard_project_setup()

# ---------------------------------------------------------------------------
# Núcleo: datos, motor de sesión y estadísticas (sin interfaz, testeable)
# ---------------------------------------------------------------------------
add_library(constancia_core STATIC
    src/core/Types.h
    src/core/Format.h          src/core/Format.cpp
    src/core/DayClock.h        src/core/DayClock.cpp
    src/core/Goals.h           src/core/Goals.cpp
    src/core/FolderTree.h      src/core/FolderTree.cpp
    src/core/Database.h        src/core/Database.cpp
    src/core/Stats.h           src/core/Stats.cpp
    src/core/Export.h          src/core/Export.cpp
    src/core/Report.h          src/core/Report.cpp
    src/core/StartGoal.h       src/core/StartGoal.cpp
    src/core/AppUsage.h        src/core/AppUsage.cpp
    src/core/Milestones.h      src/core/Milestones.cpp
    src/core/SyncConfig.h
    src/core/Sync.h            src/core/Sync.cpp
    src/core/Live.h            src/core/Live.cpp
    src/core/Kinds.h           src/core/Kinds.cpp
    src/core/Insights.h        src/core/Insights.cpp
    src/core/Routine.h         src/core/Routine.cpp
    src/core/Notebook.h        src/core/Notebook.cpp
    src/core/SessionController.h src/core/SessionController.cpp
)
target_include_directories(constancia_core PUBLIC src)
target_link_libraries(constancia_core PUBLIC Qt6::Core Qt6::Sql Qt6::Network)

# ---------------------------------------------------------------------------
# Aplicación
# ---------------------------------------------------------------------------
qt_add_executable(UltimateTracker WIN32
    src/main.cpp
    src/ui/Theme.h             src/ui/Theme.cpp
    src/ui/Icons.h             src/ui/Icons.cpp
    src/ui/WheelGuard.h        src/ui/WheelGuard.cpp
    src/ui/Tour.h              src/ui/Tour.cpp
    src/ui/FocusGuard.h        src/ui/FocusGuard.cpp
    src/ui/DetailCard.h        src/ui/DetailCard.cpp
    src/ui/MoodBar.h           src/ui/MoodBar.cpp
    src/ui/NotePad.h           src/ui/NotePad.cpp
    src/ui/EvolutionView.h     src/ui/EvolutionView.cpp
    src/ui/CollectionView.h    src/ui/CollectionView.cpp
    src/ui/Sounds.h            src/ui/Sounds.cpp
    src/ui/GridWidget.h        src/ui/GridWidget.cpp
    src/ui/RoutineDialog.h     src/ui/RoutineDialog.cpp
    src/ui/AppTracker.h        src/ui/AppTracker.cpp
    src/ui/AppUsageDialog.h    src/ui/AppUsageDialog.cpp
    src/ui/Libreta.h           src/ui/Libreta.cpp
    src/ui/EdgeTab.h           src/ui/EdgeTab.cpp
    src/ui/FolderMenu.h        src/ui/FolderMenu.cpp
    src/ui/ActivitiesWidget.h  src/ui/ActivitiesWidget.cpp
    src/ui/TimerDeck.h         src/ui/TimerDeck.cpp
    src/ui/LiveStats.h         src/ui/LiveStats.cpp
    src/ui/GoalPanel.h         src/ui/GoalPanel.cpp
    src/ui/Celebration.h       src/ui/Celebration.cpp
    src/ui/SystemIntegration.h src/ui/SystemIntegration.cpp
    src/ui/Greeting.h          src/ui/Greeting.cpp
    src/ui/Tiles.h             src/ui/Tiles.cpp
    src/ui/Fade.h              src/ui/Fade.cpp
    src/ui/MiniPlayer.h        src/ui/MiniPlayer.cpp
    src/ui/DevMode.h           src/ui/DevMode.cpp
    src/ui/SettingsDialog.h    src/ui/SettingsDialog.cpp
    src/ui/SyncDialog.h        src/ui/SyncDialog.cpp
    src/ui/StatsWidget.h       src/ui/StatsWidget.cpp
    src/ui/MainWindow.h        src/ui/MainWindow.cpp
)
qt_add_resources(UltimateTracker "assets"
    PREFIX "/"
    BASE resources
    FILES
        resources/style.qss
        resources/sounds/chime.wav
        resources/sounds/alarm.wav
        resources/sounds/achievement.wav
        resources/sounds/achievement_soft.wav
        resources/sounds/chime_soft.wav
        resources/sounds/chime_bell.wav
        resources/sounds/chime_wood.wav
        resources/sounds/chime_digital.wav
        resources/sounds/alarm_soft.wav
        resources/sounds/alarm_bells.wav
        resources/sounds/box_close.wav
)
target_link_libraries(UltimateTracker PRIVATE constancia_core Qt6::Widgets Qt6::Multimedia Qt6::Network)
if(WIN32)
    # Esquinas redondeadas, sombra y modo oscuro de Windows 11 (DWM).
    target_link_libraries(UltimateTracker PRIVATE dwmapi shell32 user32 wtsapi32)
    # Ícono del .exe (el mismo de la barra de tareas).
    # Con MinGW se enlaza un objeto ya compilado: windres falla con rutas que
    # tienen espacios. Para regenerarlo, ver el comentario en resources/app.rc.
    if(MINGW)
        target_link_libraries(UltimateTracker PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/resources/app_icon.o")
    else()
        target_sources(UltimateTracker PRIVATE resources/app.rc)
    endif()
endif()

# ---------------------------------------------------------------------------
# Tests (opcional): cmake -DCONSTANCIA_TESTS=ON
# ---------------------------------------------------------------------------
option(CONSTANCIA_TESTS "Compilar tests del núcleo" OFF)
if(CONSTANCIA_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()
    qt_add_executable(core_tests tests/test_core.cpp)
    target_link_libraries(core_tests PRIVATE constancia_core Qt6::Test)
    add_test(NAME core_tests COMMAND core_tests)
endif()
