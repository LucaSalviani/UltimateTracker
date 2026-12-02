#pragma once

#include "core/Notebook.h"

#include <QWidget>

#include <functional>

class Database;
class QComboBox;
class QLineEdit;
class QListWidget;
class QTextCharFormat;
class QTextEdit;
class QTimer;
class QToolButton;

// La libreta: un bloc de notas permanente (no depende del día). Un solo texto que ocupa toda la aleta y
// scrollea sin límite; las «páginas» son opcionales (selector de una línea arriba). Con formato (negrita,
// cursiva, subrayado, tachado, color, resaltado, tamaño, viñetas), casillas clickeables («- [ ]»), buscador
// en todas las páginas con salto al lugar y exportar. Se guarda sola. Recuerda la última página y el cursor.
class Libreta : public QWidget {
    Q_OBJECT
public:
    Libreta(Database* db, QWidget* parent = nullptr);
    void reload();
    void flush();
    void focusPage();

protected:
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    using FmtFn = std::function<void(QTextCharFormat&)>;

    void reloadPages(qint64 keep);
    void select(qint64 id);
    void newPage();
    void renamePage();
    void removePage();
    void togglePin();
    void exportAll();
    void insertCheckbox();
    void toggleList();
    void modify(const FmtFn& fn);   // aplica un cambio de formato a la selección (o a lo que se escriba después)
    void refreshFormatButtons();
    void setSearchOpen(bool open);
    void runSearch();
    void jumpTo(qint64 id, int n, const QString& query);
    void savePosition();

    Database*    m_db;
    QComboBox*   m_pages;
    QToolButton* m_searchBtn;
    QLineEdit*   m_search;
    QListWidget* m_results;
    QTextEdit*   m_ed = nullptr;
    QToolButton* m_bold = nullptr;
    QToolButton* m_italic = nullptr;
    QToolButton* m_under = nullptr;
    QToolButton* m_strike = nullptr;
    QToolButton* m_colorBtn = nullptr;
    QToolButton* m_markBtn = nullptr;
    QTimer*      m_timer;
    QColor       m_lastColor, m_lastMark;
    qint64       m_id = 0;
    int          m_restorePos = -1;
    bool         m_dirty = false;
    bool         m_loading = false;
};
