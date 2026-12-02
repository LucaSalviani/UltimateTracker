#include "ui/Libreta.h"

#include "core/Database.h"

#include <algorithm>
#include <iterator>

#include <QAction>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QRegularExpression>
#include <QShortcut>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFragment>
#include <QTextList>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

// Pegar siempre como texto plano: lo que viene de una web trae fuentes y colores que ensucian la libreta.
class PasteEdit : public QTextEdit {
public:
    using QTextEdit::QTextEdit;
protected:
    bool canInsertFromMimeData(const QMimeData* s) const override { return s->hasText(); }
    void insertFromMimeData(const QMimeData* s) override { if (s->hasText()) insertPlainText(s->text()); }
};

struct Swatch { const char* name; const char* dark; const char* light; };
// Colores del texto y del resaltado: dos variantes cada uno, para que se lea en temas oscuros y claros.
const Swatch kText[] = {
    {"Rojo", "#ef7166", "#c0392b"},   {"Naranja", "#f2a65a", "#d9730d"}, {"Amarillo", "#ecd04f", "#a67c00"},
    {"Verde", "#72c995", "#2e8b57"},  {"Celeste", "#66b8ee", "#1f78b4"}, {"Violeta", "#ab94f2", "#6f42c1"},
    {"Rosa", "#f08bc0", "#c2417a"},   {"Gris", "#8d8d8d", "#6b6b6b"},
};
const Swatch kMark[] = {
    {"Amarillo", "#6b5a14", "#fff3a8"}, {"Verde", "#1f5a37", "#c9f2d4"},   {"Celeste", "#1f4a6e", "#cfe8fb"},
    {"Rojo", "#6e2a25", "#fbd0cb"},     {"Violeta", "#4a3a7a", "#e2d8fb"}, {"Rosa", "#6a2f50", "#fbd3e8"},
    {"Naranja", "#6e4318", "#fde0bf"},  {"Gris", "#4a4a4a", "#dddddd"},
};

QPixmap swatchIcon(const QColor& c)
{
    QPixmap pm(16, 16);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(c);
    p.setPen(QPen(QColor(128, 128, 128, 120), 1));
    p.drawRoundedRect(QRectF(1.5, 1.5, 13, 13), 3, 3);
    return pm;
}

// Ícono de «A» (color) o «▮» (resaltado) con una barrita del último color usado abajo.
QIcon barIcon(const QString& glyph, const QColor& bar, const QColor& ink, bool mark)
{
    QPixmap pm(22, 22);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    if (mark) {
        p.setPen(Qt::NoPen);
        p.setBrush(bar);
        p.drawRoundedRect(QRectF(3, 3, 16, 12), 3, 3);
    }
    QFont f = p.font();
    f.setBold(true);
    f.setPixelSize(13);
    p.setFont(f);
    p.setPen(ink);
    p.drawText(QRectF(0, 1, 22, 15), Qt::AlignCenter, glyph);
    if (!mark) {
        p.setPen(Qt::NoPen);
        p.setBrush(bar);
        p.drawRoundedRect(QRectF(4, 17, 14, 3.5), 1.5, 1.5);
    }
    return QIcon(pm);
}

} // namespace

Libreta::Libreta(Database* db, QWidget* parent) : QWidget(parent), m_db(db)
{
    const bool dark = palette().color(QPalette::Base).lightness() < 128;
    const QColor ink = palette().color(QPalette::Text);
    m_lastColor = QColor(QString::fromLatin1(dark ? kText[0].dark : kText[0].light));
    m_lastMark = QColor(QString::fromLatin1(dark ? kMark[0].dark : kMark[0].light));

    auto tool = [this](const QString& text, const QString& tip, bool checkable = false) {
        auto* b = new QToolButton(this);
        b->setObjectName("LibretaFmt");
        b->setText(text);
        b->setToolTip(tip);
        b->setCheckable(checkable);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);   // así el cursor y la selección del texto no se pierden al apretar
        return b;
    };

    // ── Barra de una línea: buscar · página · nueva · más ──
    m_searchBtn = tool(QStringLiteral("🔍"), QStringLiteral("Buscar en todas las páginas (Ctrl+F)"), true);
    m_pages = new QComboBox(this);
    m_pages->setObjectName("LibretaPages");
    m_pages->setToolTip(QStringLiteral("Página de la libreta"));
    m_pages->setFocusPolicy(Qt::NoFocus);
    auto* add = tool(QStringLiteral("＋"), QStringLiteral("Página nueva"));
    auto* more = tool(QStringLiteral("⋯"), QStringLiteral("Renombrar, fijar, exportar, borrar"));
    auto* menu = new QMenu(more);
    menu->addAction(QStringLiteral("Renombrar página…"), this, [this] { renamePage(); });
    auto* pin = menu->addAction(QStringLiteral("Fijar arriba"), this, [this] { togglePin(); });
    menu->addAction(QStringLiteral("Exportar toda la libreta…"), this, [this] { exportAll(); });
    menu->addSeparator();
    menu->addAction(QStringLiteral("Borrar esta página…"), this, [this] { removePage(); });
    connect(menu, &QMenu::aboutToShow, this, [this, pin] {
        const notebook::Page p = notebook::get(*m_db, m_id);
        pin->setText(p.pinned ? QStringLiteral("Soltar (dejar de fijar)") : QStringLiteral("Fijar arriba"));
    });
    more->setMenu(menu);
    more->setPopupMode(QToolButton::InstantPopup);

    auto* bar = new QHBoxLayout;
    bar->setSpacing(4);
    bar->addWidget(m_searchBtn);
    bar->addWidget(m_pages, 1);
    bar->addWidget(add);
    bar->addWidget(more);

    // ── Buscador (solo cuando se abre) ──
    m_search = new QLineEdit(this);
    m_search->setObjectName("NotePadText");
    m_search->setPlaceholderText(QStringLiteral("Buscar en todas las páginas…"));
    m_search->setClearButtonEnabled(true);
    m_search->installEventFilter(this);
    m_search->hide();
    m_results = new QListWidget(this);
    m_results->setObjectName("LibretaList");
    m_results->setFrameShape(QFrame::NoFrame);
    m_results->setMaximumHeight(190);
    m_results->setWordWrap(false);
    m_results->setTextElideMode(Qt::ElideRight);
    m_results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_results->hide();

    // ── Formato ──
    m_bold = tool(QStringLiteral("B"), QStringLiteral("Negrita (Ctrl+B)"), true);
    m_italic = tool(QStringLiteral("I"), QStringLiteral("Cursiva (Ctrl+I)"), true);
    m_under = tool(QStringLiteral("U"), QStringLiteral("Subrayado (Ctrl+U)"), true);
    m_strike = tool(QStringLiteral("S"), QStringLiteral("Tachado (Ctrl+Shift+X)"), true);
    { QFont f = m_bold->font(); f.setBold(true); m_bold->setFont(f); }
    { QFont f = m_italic->font(); f.setItalic(true); m_italic->setFont(f); }
    { QFont f = m_under->font(); f.setUnderline(true); m_under->setFont(f); }
    { QFont f = m_strike->font(); f.setStrikeOut(true); m_strike->setFont(f); }

    auto colorMenu = [this, dark](QToolButton* btn, const Swatch* list, int n, bool mark, const QString& none) {
        auto* m = new QMenu(btn);
        for (int i = 0; i < n; ++i) {
            const QColor c(QString::fromLatin1(dark ? list[i].dark : list[i].light));
            m->addAction(swatchIcon(c), QString::fromUtf8(list[i].name), this, [this, c, mark] {
                if (mark) m_lastMark = c; else m_lastColor = c;
                modify([c, mark](QTextCharFormat& f) { if (mark) f.setBackground(c); else f.setForeground(c); });
                refreshFormatButtons();
            });
        }
        m->addSeparator();
        m->addAction(none, this, [this, mark] {
            modify([mark](QTextCharFormat& f) { if (mark) f.clearBackground(); else f.clearForeground(); });
        });
        btn->setMenu(m);
        btn->setPopupMode(QToolButton::MenuButtonPopup);
    };
    m_colorBtn = tool(QString(), QStringLiteral("Color del texto (click: el último usado · flechita: elegir)"));
    m_markBtn = tool(QString(), QStringLiteral("Resaltar (click: el último usado · flechita: elegir)"));
    colorMenu(m_colorBtn, kText, int(std::size(kText)), false, QStringLiteral("Color normal"));
    colorMenu(m_markBtn, kMark, int(std::size(kMark)), true, QStringLiteral("Quitar resaltado"));
    m_colorBtn->setIcon(barIcon(QStringLiteral("A"), m_lastColor, ink, false));
    m_markBtn->setIcon(barIcon(QStringLiteral("a"), m_lastMark, ink, true));

    auto* sizeBtn = tool(QStringLiteral("Aa"), QStringLiteral("Tamaño del texto"));
    auto* sizeMenu = new QMenu(sizeBtn);
    auto sizeAct = [this, sizeMenu](const QString& label, double factor, bool bold) {
        sizeMenu->addAction(label, this, [this, factor, bold] {
            const double base = m_ed->font().pointSizeF() > 0 ? m_ed->font().pointSizeF() : 10.0;
            modify([=](QTextCharFormat& f) {
                if (factor == 1.0) f.clearProperty(QTextFormat::FontPointSize); else f.setFontPointSize(base * factor);
                if (bold) f.setFontWeight(QFont::Bold);
            });
        });
    };
    sizeAct(QStringLiteral("Chico"), 0.85, false);
    sizeAct(QStringLiteral("Normal"), 1.0, false);
    sizeAct(QStringLiteral("Grande"), 1.3, false);
    sizeAct(QStringLiteral("Título"), 1.7, true);
    sizeBtn->setMenu(sizeMenu);
    sizeBtn->setPopupMode(QToolButton::InstantPopup);

    auto* bullets = tool(QStringLiteral("•"), QStringLiteral("Lista con viñetas"));
    auto* check = tool(QStringLiteral("☐"), QStringLiteral("Agregar una casilla (click en ella para tildar)"));
    auto* clear = tool(QStringLiteral("Tx"), QStringLiteral("Quitar el formato de lo seleccionado"));
    { QFont f = clear->font(); f.setItalic(true); clear->setFont(f); }

    auto* fmt = new QHBoxLayout;
    fmt->setSpacing(1);
    for (QToolButton* b : {m_bold, m_italic, m_under, m_strike, m_colorBtn, m_markBtn, sizeBtn, bullets, check, clear}) fmt->addWidget(b);
    fmt->addStretch();

    // ── El texto: ocupa todo lo que queda ──
    m_ed = new PasteEdit(this);
    m_ed->setObjectName("NotePadText");
    m_ed->setAcceptRichText(true);
    m_ed->setTabChangesFocus(false);
    m_ed->setPlaceholderText(QStringLiteral("Tu bloc de notas: listas, apuntes, ideas… queda guardado hasta que lo borres."));
    m_ed->viewport()->installEventFilter(this);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(6);
    lay->addLayout(bar);
    lay->addWidget(m_search);
    lay->addWidget(m_results);
    lay->addLayout(fmt);
    lay->addWidget(m_ed, 1);

    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(700);
    connect(m_timer, &QTimer::timeout, this, &Libreta::flush);
    connect(m_ed, &QTextEdit::textChanged, this, [this] { if (!m_loading) { m_dirty = true; m_timer->start(); } });
    connect(m_ed, &QTextEdit::currentCharFormatChanged, this, [this] { refreshFormatButtons(); });
    connect(m_ed, &QTextEdit::cursorPositionChanged, this, [this] { refreshFormatButtons(); });

    connect(m_pages, &QComboBox::activated, this, [this](int i) {
        const qint64 id = m_pages->itemData(i).toLongLong();
        if (id && id != m_id) { flush(); savePosition(); select(id); m_ed->setFocus(); }
    });
    connect(add, &QToolButton::clicked, this, &Libreta::newPage);
    connect(m_searchBtn, &QToolButton::toggled, this, &Libreta::setSearchOpen);
    connect(m_search, &QLineEdit::textChanged, this, &Libreta::runSearch);
    connect(m_search, &QLineEdit::returnPressed, this, [this] { if (m_results->count()) emit m_results->itemActivated(m_results->item(0)); });
    connect(m_results, &QListWidget::itemActivated, this, [this](QListWidgetItem* it) {
        if (!it || !(it->flags() & Qt::ItemIsEnabled)) return;
        jumpTo(it->data(Qt::UserRole).toLongLong(), it->data(Qt::UserRole + 1).toInt(), m_search->text().trimmed());
    });
    connect(m_results, &QListWidget::itemClicked, m_results, &QListWidget::itemActivated);

    connect(m_bold, &QToolButton::clicked, this, [this](bool on) { modify([on](QTextCharFormat& f) { f.setFontWeight(on ? QFont::Bold : QFont::Normal); }); });
    connect(m_italic, &QToolButton::clicked, this, [this](bool on) { modify([on](QTextCharFormat& f) { f.setFontItalic(on); }); });
    connect(m_under, &QToolButton::clicked, this, [this](bool on) { modify([on](QTextCharFormat& f) { f.setFontUnderline(on); }); });
    connect(m_strike, &QToolButton::clicked, this, [this](bool on) { modify([on](QTextCharFormat& f) { f.setFontStrikeOut(on); }); });
    connect(m_colorBtn, &QToolButton::clicked, this, [this] { const QColor c = m_lastColor; modify([c](QTextCharFormat& f) { f.setForeground(c); }); });
    connect(m_markBtn, &QToolButton::clicked, this, [this] { const QColor c = m_lastMark; modify([c](QTextCharFormat& f) { f.setBackground(c); }); });
    connect(bullets, &QToolButton::clicked, this, &Libreta::toggleList);
    connect(check, &QToolButton::clicked, this, &Libreta::insertCheckbox);
    connect(clear, &QToolButton::clicked, this, [this] {
        QTextCursor c = m_ed->textCursor();
        if (c.hasSelection()) { c.setCharFormat(QTextCharFormat()); m_ed->setTextCursor(c); }
        else m_ed->setCurrentCharFormat(QTextCharFormat());
        m_ed->setFocus();
    });

    // Atajos de teclado dentro del texto
    auto key = [this](const QKeySequence& k, auto fn) {
        auto* sc = new QShortcut(k, m_ed);
        sc->setContext(Qt::WidgetShortcut);
        connect(sc, &QShortcut::activated, this, fn);
    };
    key(QKeySequence::Bold, [this] { m_bold->click(); });
    key(QKeySequence::Italic, [this] { m_italic->click(); });
    key(QKeySequence::Underline, [this] { m_under->click(); });
    key(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_X), [this] { m_strike->click(); });
    key(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H), [this] { m_markBtn->click(); });
    auto* find = new QShortcut(QKeySequence::Find, this);
    find->setContext(Qt::WidgetWithChildrenShortcut);
    connect(find, &QShortcut::activated, this, [this] { m_searchBtn->setChecked(true); m_search->setFocus(); m_search->selectAll(); });

    // La página donde quedaste y el lugar del cursor
    m_restorePos = m_db->setting("libreta_pos").toInt();
    reloadPages(m_db->setting("libreta_page").toLongLong());
    refreshFormatButtons();
}

// ───────────────────────── páginas ─────────────────────────

void Libreta::reloadPages(qint64 keep)
{
    QVector<notebook::Page> pages = notebook::pages(*m_db);
    if (pages.isEmpty()) {
        notebook::Page first;
        first.title = QStringLiteral("Notas");
        notebook::save(*m_db, first);
        pages = notebook::pages(*m_db);
    }
    // Orden estable para el selector: fijadas primero, después como se fueron creando.
    std::stable_sort(pages.begin(), pages.end(), [](const notebook::Page& a, const notebook::Page& b) {
        if (a.pinned != b.pinned) return a.pinned;
        return a.createdAt != b.createdAt ? a.createdAt < b.createdAt : a.id < b.id;
    });
    const QSignalBlocker blocker(m_pages);
    m_pages->clear();
    int cur = 0;
    for (int i = 0; i < pages.size(); ++i) {
        const notebook::Page& p = pages[i];
        m_pages->addItem(QStringLiteral("%1%2").arg(p.pinned ? QStringLiteral("● ") : QString(), p.title.trimmed().isEmpty() ? QStringLiteral("Sin título") : p.title), p.id);
        if (p.id == keep) cur = i;
    }
    m_pages->setCurrentIndex(cur);
    const qint64 id = m_pages->itemData(cur).toLongLong();
    if (id != m_id) select(id);
}

void Libreta::reload() { flush(); reloadPages(m_id); }

void Libreta::select(qint64 id)
{
    const notebook::Page p = notebook::get(*m_db, id);
    m_loading = true;
    m_id = p.id;
    if (!p.html.isEmpty()) m_ed->setHtml(p.html); else m_ed->setPlainText(p.body);
    m_loading = false;
    m_dirty = false;
    m_ed->document()->clearUndoRedoStacks();
    QTextCursor c(m_ed->document());
    c.setPosition(qBound(0, m_restorePos, qMax(0, m_ed->document()->characterCount() - 1)));
    m_restorePos = -1;
    m_ed->setTextCursor(c);
    m_ed->ensureCursorVisible();
    m_db->setSetting("libreta_page", QString::number(m_id));
}

void Libreta::savePosition()
{
    if (m_id) m_db->setSetting("libreta_pos", QString::number(m_ed->textCursor().position()));
}

void Libreta::flush()
{
    m_timer->stop();
    savePosition();
    if (!m_dirty || !m_id) return;
    m_dirty = false;
    notebook::Page p = notebook::get(*m_db, m_id);
    if (!p.id) return;
    const QString plain = m_ed->toPlainText();
    // El HTML de Qt trae un estilo de fuente en <body> que congelaría el tamaño de la app: se saca.
    QString html = m_ed->toHtml();
    html.replace(QRegularExpression(QStringLiteral("<body style=\"[^\"]*\">")), QStringLiteral("<body>"));
    if (p.body == plain && p.html == html) return;
    p.body = plain;
    p.html = html;
    notebook::save(*m_db, p);
}

void Libreta::newPage()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("Página nueva"), QStringLiteral("Nombre de la página:"), QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok) return;
    flush();
    savePosition();
    notebook::Page p;
    p.title = name.isEmpty() ? QStringLiteral("Sin título") : name;
    const qint64 id = notebook::save(*m_db, p);
    m_restorePos = 0;
    reloadPages(id);
    m_ed->setFocus();
}

void Libreta::renamePage()
{
    if (!m_id) return;
    notebook::Page p = notebook::get(*m_db, m_id);
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("Renombrar página"), QStringLiteral("Nombre:"), QLineEdit::Normal, p.title, &ok).trimmed();
    if (!ok) return;
    flush();
    p = notebook::get(*m_db, m_id);
    p.title = name.isEmpty() ? QStringLiteral("Sin título") : name;
    notebook::save(*m_db, p);
    reloadPages(m_id);
}

void Libreta::removePage()
{
    if (!m_id) return;
    if (QMessageBox::question(this, QStringLiteral("Borrar página"), QStringLiteral("¿Borrar esta página de la libreta? No se puede deshacer.")) != QMessageBox::Yes) return;
    notebook::remove(*m_db, m_id);
    m_id = 0;
    m_dirty = false;
    m_restorePos = 0;
    reloadPages(0);
}

void Libreta::togglePin()
{
    if (!m_id) return;
    flush();
    notebook::Page p = notebook::get(*m_db, m_id);
    p.pinned = !p.pinned;
    notebook::save(*m_db, p);
    reloadPages(m_id);
}

void Libreta::exportAll()
{
    flush();
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Exportar la libreta"), QStringLiteral("libreta.txt"), QStringLiteral("Texto (*.txt)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(notebook::exportText(notebook::pages(*m_db)).toUtf8());
}

void Libreta::focusPage() { m_ed->setFocus(); }

// ───────────────────────── búsqueda ─────────────────────────

void Libreta::setSearchOpen(bool open)
{
    m_search->setVisible(open);
    if (open) { m_search->setFocus(); runSearch(); }
    else { m_search->clear(); m_results->hide(); m_ed->setFocus(); }
}

void Libreta::runSearch()
{
    m_results->clear();
    const QString q = m_search->text().trimmed();
    if (q.isEmpty()) { m_results->hide(); return; }
    flush();   // buscar sobre lo último que escribiste
    int total = 0;
    for (const notebook::Page& p : notebook::pages(*m_db)) {
        const QString title = p.title.trimmed().isEmpty() ? QStringLiteral("Sin título") : p.title;
        int n = 0, from = 0, idx;
        while (total < 40 && n < 5 && (idx = p.body.indexOf(q, from, Qt::CaseInsensitive)) >= 0) {
            const int a = qMax(0, idx - 16), b = qMin(int(p.body.size()), idx + int(q.size()) + 40);
            QString snip = p.body.mid(a, b - a).simplified();
            auto* it = new QListWidgetItem(QStringLiteral("%1%2%3   —  %4").arg(a > 0 ? QStringLiteral("…") : QString(), snip, b < p.body.size() ? QStringLiteral("…") : QString(), title));
            it->setData(Qt::UserRole, p.id);
            it->setData(Qt::UserRole + 1, n);
            m_results->addItem(it);
            ++n; ++total;
            from = idx + q.size();
        }
        if (!n && title.contains(q, Qt::CaseInsensitive)) {
            auto* it = new QListWidgetItem(title);
            it->setData(Qt::UserRole, p.id);
            it->setData(Qt::UserRole + 1, -1);
            m_results->addItem(it);
            ++total;
        }
    }
    if (!m_results->count()) {
        auto* it = new QListWidgetItem(QStringLiteral("Sin resultados"));
        it->setFlags(Qt::NoItemFlags);
        m_results->addItem(it);
    }
    m_results->setFixedHeight(qMin(190, 14 + 30 * m_results->count()));
    m_results->show();
}

// Abre la página y deja seleccionada la n-ésima coincidencia.
void Libreta::jumpTo(qint64 id, int n, const QString& query)
{
    flush();
    savePosition();
    if (id != m_id) { m_restorePos = 0; reloadPages(id); }
    if (n >= 0 && !query.isEmpty()) {
        QTextCursor c(m_ed->document());
        for (int i = 0; i <= n; ++i) {
            c = m_ed->document()->find(query, c);
            if (c.isNull()) break;
        }
        if (!c.isNull()) { m_ed->setTextCursor(c); m_ed->ensureCursorVisible(); }
    }
    m_searchBtn->setChecked(false);   // cierra el buscador
    m_ed->setFocus();
}

// ───────────────────────── formato ─────────────────────────

// Aplica `fn` a cada tramo de la selección (los tramos se juntan antes de tocarlos: cambiar el formato
// mientras se recorren invalida el recorrido). Sin selección, vale para lo que escribas a continuación.
void Libreta::modify(const FmtFn& fn)
{
    QTextCursor c = m_ed->textCursor();
    if (!c.hasSelection()) {
        QTextCharFormat f = m_ed->currentCharFormat();
        fn(f);
        m_ed->setCurrentCharFormat(f);
        m_ed->setFocus();
        return;
    }
    struct Range { int a, b; QTextCharFormat f; };
    QVector<Range> ranges;
    const int start = c.selectionStart(), end = c.selectionEnd();
    for (QTextBlock b = m_ed->document()->findBlock(start); b.isValid() && b.position() < end; b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            const int a = qMax(fr.position(), start), e = qMin(fr.position() + fr.length(), end);
            if (a < e) ranges.append({a, e, fr.charFormat()});
        }
    }
    c.beginEditBlock();
    for (Range& r : ranges) {
        fn(r.f);
        QTextCursor w(m_ed->document());
        w.setPosition(r.a);
        w.setPosition(r.b, QTextCursor::KeepAnchor);
        w.setCharFormat(r.f);
    }
    c.endEditBlock();
    m_ed->setFocus();
    refreshFormatButtons();
}

void Libreta::refreshFormatButtons()
{
    const QTextCharFormat f = m_ed->currentCharFormat();
    const QSignalBlocker a(m_bold), b(m_italic), c(m_under), d(m_strike);
    m_bold->setChecked(f.fontWeight() > QFont::Medium);
    m_italic->setChecked(f.fontItalic());
    m_under->setChecked(f.fontUnderline());
    m_strike->setChecked(f.fontStrikeOut());
    const QColor ink = palette().color(QPalette::Text);
    m_colorBtn->setIcon(barIcon(QStringLiteral("A"), m_lastColor, ink, false));
    m_markBtn->setIcon(barIcon(QStringLiteral("a"), m_lastMark, ink, true));
}

void Libreta::toggleList()
{
    QTextCursor c = m_ed->textCursor();
    const int start = c.selectionStart(), end = c.selectionEnd();
    c.beginEditBlock();
    QTextList* list = nullptr;
    const bool removing = c.currentList() != nullptr;
    for (QTextBlock b = m_ed->document()->findBlock(start); b.isValid() && b.position() <= end; b = b.next()) {
        QTextCursor bc(b);
        if (removing) {
            if (QTextList* l = b.textList()) l->remove(b);
            QTextBlockFormat bf = bc.blockFormat();
            bf.setIndent(0);
            bc.setBlockFormat(bf);
        } else if (!list) {
            list = bc.createList(QTextListFormat::ListDisc);
        } else {
            list->add(b);
        }
        if (b.position() + b.length() > end && b.position() >= start) break;
    }
    c.endEditBlock();
    m_ed->setFocus();
}

void Libreta::insertCheckbox()
{
    QTextCursor c = m_ed->textCursor();
    c.movePosition(QTextCursor::StartOfBlock);
    c.insertText(QStringLiteral("- [ ] "));
    m_ed->setTextCursor(c);
    m_ed->setFocus();
}

// Click sobre «- [ ]» o «- [x]» lo tilda o destilda; Esc cierra el buscador.
bool Libreta::eventFilter(QObject* o, QEvent* e)
{
    if (o == m_search && e->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Escape) {
        m_searchBtn->setChecked(false);
        return true;
    }
    if (m_ed && o == m_ed->viewport() && e->type() == QEvent::MouseButtonRelease) {
        auto* me = static_cast<QMouseEvent*>(e);
        if (me->button() == Qt::LeftButton && !m_ed->textCursor().hasSelection()) {
            QTextCursor c = m_ed->cursorForPosition(me->position().toPoint());
            const QString t = c.block().text();
            const int col = c.positionInBlock();
            if ((t.startsWith(QLatin1String("- [ ] ")) || t.startsWith(QLatin1String("- [x] "))) && col <= 5) {
                QTextCursor w(c.block());
                w.setPosition(c.block().position() + 3);
                w.setPosition(c.block().position() + 4, QTextCursor::KeepAnchor);
                w.insertText(t.at(3) == QLatin1Char(' ') ? QStringLiteral("x") : QStringLiteral(" "));
            }
        }
    }
    return QWidget::eventFilter(o, e);
}
