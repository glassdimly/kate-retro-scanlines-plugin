// SPDX-FileCopyrightText: 2026 Jeremiah John (glassdimly)
// SPDX-License-Identifier: LicenseRef-PoisonPill

#include <KColorButton>
#include <KConfigGroup>
#include <KPluginFactory>
#include <KSharedConfig>
#include <KTextEditor/ConfigPage>
#include <KTextEditor/MainWindow>
#include <KTextEditor/Plugin>
#include <KTextEditor/View>

#include <QButtonGroup>
#include <QColor>
#include <QEvent>
#include <QFormLayout>
#include <QHash>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <QRadioButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWidget>

static const char *CFG_GROUP   = "ScanlinePlugin";
static const char *CFG_ALPHA   = "alpha";
static const char *CFG_HEIGHT  = "bandHeight";
static const char *CFG_PITCH   = "pitch";
static const char *CFG_COLOR   = "color";
static const char *CFG_FULLWIN = "fullWindow";

// ---------------------------------------------------------------------------
// ScanlineSettings — POD + KConfig persistence
// ---------------------------------------------------------------------------

struct ScanlineSettings {
    int    alpha      = 120;
    int    bandHeight = 2;
    int    pitch      = 4;
    QColor color      = Qt::black;
    bool   fullWindow = false;

    void load()
    {
        KConfigGroup cg(KSharedConfig::openConfig(), QLatin1String(CFG_GROUP));
        alpha      = cg.readEntry(CFG_ALPHA,   120);
        bandHeight = cg.readEntry(CFG_HEIGHT,  2);
        pitch      = cg.readEntry(CFG_PITCH,   4);
        color      = cg.readEntry(CFG_COLOR,   QColor(Qt::black));
        fullWindow = cg.readEntry(CFG_FULLWIN, false);
    }

    void save() const
    {
        KConfigGroup cg(KSharedConfig::openConfig(), QLatin1String(CFG_GROUP));
        cg.writeEntry(CFG_ALPHA,   alpha);
        cg.writeEntry(CFG_HEIGHT,  bandHeight);
        cg.writeEntry(CFG_PITCH,   pitch);
        cg.writeEntry(CFG_COLOR,   color);
        cg.writeEntry(CFG_FULLWIN, fullWindow);
        KSharedConfig::openConfig()->sync();
    }
};

// ---------------------------------------------------------------------------
// Forward declarations
// ---------------------------------------------------------------------------

class ScanlinePluginView;

// ---------------------------------------------------------------------------
// ScanlinePlugin — defined first so ScanlinePluginView can use it fully
// ---------------------------------------------------------------------------

class ScanlinePlugin : public KTextEditor::Plugin
{
    Q_OBJECT
public:
    explicit ScanlinePlugin(QObject *parent, const QVariantList &)
        : KTextEditor::Plugin(parent)
    {
        m_settings.load();
    }

    // Defined out-of-line after ScanlinePluginView is complete
    QObject *createView(KTextEditor::MainWindow *mainWindow) override;

    int configPages() const override { return 1; }
    KTextEditor::ConfigPage *configPage(int number, QWidget *parent) override;

    ScanlineSettings &settings() { return m_settings; }

    // Defined out-of-line after ScanlinePluginView is complete
    void applySettings();

private:
    ScanlineSettings            m_settings;
    QList<ScanlinePluginView *> m_views;
};

// ---------------------------------------------------------------------------
// ScanlineOverlay — transparent child widget that draws CRT scanlines on top
// (defined after ScanlinePlugin so paintEvent can read settings())
// ---------------------------------------------------------------------------

class ScanlineOverlay : public QWidget
{
public:
    explicit ScanlineOverlay(QWidget *parent, ScanlinePlugin *plugin)
        : QWidget(parent)
        , m_target(parent)
        , m_plugin(plugin)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setAutoFillBackground(false);
        setGeometry(QRect(QPoint(0, 0), parent->size()));
        m_target->installEventFilter(this);
        show();
        raise();
    }

    void refreshSettings() { update(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const ScanlineSettings &s = m_plugin->settings();
        QColor bandColor = s.color;
        bandColor.setAlpha(s.alpha);

        QPainter p(this);
        p.setPen(Qt::NoPen);
        p.setBrush(bandColor);
        const int w  = width();
        const int h  = height();
        const int bh = qMax(1, qMin(s.bandHeight, s.pitch - 1));
        for (int y = 0; y < h; y += s.pitch) {
            p.drawRect(0, y, w, bh);
        }
    }

    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (obj == m_target) {
            if (ev->type() == QEvent::Resize) {
                resize(m_target->size());
                raise();
                update();
            } else if (ev->type() == QEvent::ChildAdded) {
                raise();
            }
        }
        return QWidget::eventFilter(obj, ev);
    }

private:
    QWidget        *m_target;
    ScanlinePlugin *m_plugin;
};

// ---------------------------------------------------------------------------
// ScanlinePluginView — per-MainWindow; manages overlay lifecycle
// ---------------------------------------------------------------------------

class ScanlinePluginView : public QObject
{
    Q_OBJECT
public:
    explicit ScanlinePluginView(ScanlinePlugin *plugin, KTextEditor::MainWindow *mainWindow)
        : QObject(mainWindow)
        , m_plugin(plugin)
        , m_mainWindow(mainWindow)
    {
        rebuild();
        connect(mainWindow, &KTextEditor::MainWindow::viewCreated,
                this, &ScanlinePluginView::onViewCreated);
    }

    ~ScanlinePluginView() override = default;

    void rebuild()
    {
        qDeleteAll(m_editorOverlays);
        m_editorOverlays.clear();
        delete m_windowOverlay;
        m_windowOverlay = nullptr;

        if (m_plugin->settings().fullWindow) {
            QWidget *win = m_mainWindow->window();
            if (win) {
                m_windowOverlay = new ScanlineOverlay(win, m_plugin);
            }
        } else {
            for (auto *v : m_mainWindow->views()) {
                attachEditorOverlay(v);
            }
        }
    }

    void refreshAll()
    {
        if (m_windowOverlay) {
            m_windowOverlay->refreshSettings();
        }
        for (auto &ptr : std::as_const(m_editorOverlays)) {
            if (ptr) {
                ptr->refreshSettings();
            }
        }
    }

private Q_SLOTS:
    void onViewCreated(KTextEditor::View *view)
    {
        if (!m_plugin->settings().fullWindow) {
            attachEditorOverlay(view);
        }
    }

private:
    void attachEditorOverlay(KTextEditor::View *view)
    {
        if (!view || m_editorOverlays.contains(view)) {
            return;
        }
        QWidget *editorW = view->editorWidget();
        if (!editorW) {
            return;
        }
        auto *overlay = new ScanlineOverlay(editorW, m_plugin);
        m_editorOverlays.insert(view, QPointer<ScanlineOverlay>(overlay));
        connect(view, &QObject::destroyed, this, [this, view]() {
            m_editorOverlays.remove(view);
        });
    }

    ScanlinePlugin          *m_plugin;
    KTextEditor::MainWindow *m_mainWindow;

    QHash<KTextEditor::View *, QPointer<ScanlineOverlay>> m_editorOverlays;
    QPointer<ScanlineOverlay>                              m_windowOverlay;
};

// ---------------------------------------------------------------------------
// ScanlinePlugin out-of-line methods (need ScanlinePluginView complete)
// ---------------------------------------------------------------------------

QObject *ScanlinePlugin::createView(KTextEditor::MainWindow *mainWindow)
{
    auto *view = new ScanlinePluginView(this, mainWindow);
    m_views.append(view);
    connect(view, &QObject::destroyed, this, [this, view]() {
        m_views.removeOne(view);
    });
    return view;
}

void ScanlinePlugin::applySettings()
{
    m_settings.save();
    for (auto *v : std::as_const(m_views)) {
        v->rebuild();
    }
}

// ---------------------------------------------------------------------------
// ScanlineConfigPage — shown in Settings → Configure Kate → Scanlines
// ---------------------------------------------------------------------------

class ScanlineConfigPage : public KTextEditor::ConfigPage
{
    Q_OBJECT
public:
    explicit ScanlineConfigPage(ScanlinePlugin *plugin, QWidget *parent)
        : KTextEditor::ConfigPage(parent)
        , m_plugin(plugin)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(8, 8, 8, 8);

        auto *title = new QLabel(QStringLiteral("<b>CRT Scanline Overlay</b>"), this);
        layout->addWidget(title);

        auto *form = new QFormLayout;
        layout->addLayout(form);

        // Coverage
        auto *coverageRow = new QWidget(this);
        auto *coverageH   = new QHBoxLayout(coverageRow);
        coverageH->setContentsMargins(0, 0, 0, 0);
        m_editorOnlyRadio = new QRadioButton(QStringLiteral("Editor only"), coverageRow);
        m_fullWindowRadio = new QRadioButton(QStringLiteral("Full window  (toolbar, sidebar, status bar…)"), coverageRow);
        m_coverageGroup   = new QButtonGroup(this);
        m_coverageGroup->addButton(m_editorOnlyRadio, 0);
        m_coverageGroup->addButton(m_fullWindowRadio, 1);
        coverageH->addWidget(m_editorOnlyRadio);
        coverageH->addWidget(m_fullWindowRadio);
        coverageH->addStretch(1);
        form->addRow(QStringLiteral("Coverage:"), coverageRow);

        // Band color
        m_colorBtn = new KColorButton(this);
        m_colorBtn->setAlphaChannelEnabled(false);
        form->addRow(QStringLiteral("Band color:"), m_colorBtn);

        // Opacity (slider + spinbox)
        auto *opacityRow = new QWidget(this);
        auto *opacityH   = new QHBoxLayout(opacityRow);
        opacityH->setContentsMargins(0, 0, 0, 0);
        m_alphaSlider = new QSlider(Qt::Horizontal, opacityRow);
        m_alphaSlider->setRange(0, 255);
        m_alphaSlider->setTickPosition(QSlider::TicksBelow);
        m_alphaSlider->setTickInterval(32);
        m_alphaSpin = new QSpinBox(opacityRow);
        m_alphaSpin->setRange(0, 255);
        m_alphaSpin->setSuffix(QStringLiteral("  (0–255)"));
        m_alphaSpin->setFixedWidth(110);
        opacityH->addWidget(m_alphaSlider, 1);
        opacityH->addWidget(m_alphaSpin);
        form->addRow(QStringLiteral("Band opacity:"), opacityRow);

        // Band height
        m_heightSpin = new QSpinBox(this);
        m_heightSpin->setRange(1, 8);
        m_heightSpin->setSuffix(QStringLiteral(" px"));
        form->addRow(QStringLiteral("Band height:"), m_heightSpin);

        // Pitch
        m_pitchSpin = new QSpinBox(this);
        m_pitchSpin->setRange(2, 16);
        m_pitchSpin->setSuffix(QStringLiteral(" px  (period — band + gap)"));
        form->addRow(QStringLiteral("Pitch:"), m_pitchSpin);

        layout->addStretch(1);

        connect(m_coverageGroup, &QButtonGroup::idClicked,
                this, &ScanlineConfigPage::changed);
        connect(m_colorBtn,    &KColorButton::changed,
                this, &ScanlineConfigPage::changed);
        connect(m_alphaSlider, &QSlider::valueChanged,
                m_alphaSpin,   &QSpinBox::setValue);
        connect(m_alphaSpin,   qOverload<int>(&QSpinBox::valueChanged),
                m_alphaSlider, &QSlider::setValue);
        connect(m_alphaSlider, &QSlider::valueChanged,
                this, &ScanlineConfigPage::changed);
        connect(m_heightSpin,  qOverload<int>(&QSpinBox::valueChanged),
                this, &ScanlineConfigPage::changed);
        connect(m_pitchSpin,   qOverload<int>(&QSpinBox::valueChanged),
                this, &ScanlineConfigPage::changed);

        reset();
    }

    QString name()     const override { return QStringLiteral("Scanlines"); }
    QString fullName() const override { return QStringLiteral("CRT Scanline Overlay"); }
    QIcon   icon()     const override { return QIcon::fromTheme(QStringLiteral("view-filter")); }

public Q_SLOTS:
    void apply() override
    {
        m_plugin->settings().fullWindow = (m_coverageGroup->checkedId() == 1);
        m_plugin->settings().color      = m_colorBtn->color();
        m_plugin->settings().alpha      = m_alphaSpin->value();
        m_plugin->settings().bandHeight = m_heightSpin->value();
        m_plugin->settings().pitch      = m_pitchSpin->value();
        m_plugin->applySettings();
    }

    void reset() override
    {
        const ScanlineSettings &s = m_plugin->settings();
        m_coverageGroup->button(s.fullWindow ? 1 : 0)->setChecked(true);
        m_colorBtn->setColor(s.color);
        m_alphaSlider->setValue(s.alpha);
        m_alphaSpin->setValue(s.alpha);
        m_heightSpin->setValue(s.bandHeight);
        m_pitchSpin->setValue(s.pitch);
    }

    void defaults() override
    {
        ScanlineSettings def;
        m_coverageGroup->button(0)->setChecked(true);
        m_colorBtn->setColor(def.color);
        m_alphaSlider->setValue(def.alpha);
        m_alphaSpin->setValue(def.alpha);
        m_heightSpin->setValue(def.bandHeight);
        m_pitchSpin->setValue(def.pitch);
    }

private:
    ScanlinePlugin *m_plugin;
    QRadioButton *m_editorOnlyRadio;
    QRadioButton *m_fullWindowRadio;
    QButtonGroup *m_coverageGroup;
    KColorButton *m_colorBtn;
    QSlider  *m_alphaSlider;
    QSpinBox *m_alphaSpin;
    QSpinBox *m_heightSpin;
    QSpinBox *m_pitchSpin;
};

// ---------------------------------------------------------------------------
// ScanlinePlugin::configPage — defined after ScanlineConfigPage is complete
// ---------------------------------------------------------------------------

KTextEditor::ConfigPage *ScanlinePlugin::configPage(int number, QWidget *parent)
{
    if (number != 0) {
        return nullptr;
    }
    return new ScanlineConfigPage(this, parent);
}

// ---------------------------------------------------------------------------
// Plugin registration
// ---------------------------------------------------------------------------

K_PLUGIN_CLASS_WITH_JSON(ScanlinePlugin, "scanlineplugin.json")

#include "scanlineplugin.moc"
