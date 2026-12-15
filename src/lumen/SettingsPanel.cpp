// SPDX-License-Identifier: GPL-3.0-or-later
#include "SettingsPanel.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace forge::lumen {
namespace {

QSettings preferences()
{
    return QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Forge3D"),
                     QStringLiteral("Forge3D Lumen"));
}

QLabel* wrapped(const QString& text)
{
    auto* l = new QLabel(text);
    l->setWordWrap(true);
    return l;
}

QDoubleSpinBox* millimetres(double lo, double hi, int decimals, double step, const QString& tip)
{
    auto* b = new QDoubleSpinBox;
    b->setRange(lo, hi);
    b->setDecimals(decimals);
    b->setSingleStep(step);
    b->setSuffix(QObject::tr(" mm"));
    b->setKeyboardTracking(false);
    b->setToolTip(tip);
    return b;
}

QSpinBox* whole(int lo, int hi, const QString& suffix, const QString& tip)
{
    auto* b = new QSpinBox;
    b->setRange(lo, hi);
    b->setSuffix(suffix);
    b->setKeyboardTracking(false);
    b->setToolTip(tip);
    return b;
}

}  // namespace

SettingsPanel::SettingsPanel(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    const QString percent = tr(" %");

    auto* pictureBox = new QGroupBox(tr("Picture"));
    auto* picture = new QFormLayout(pictureBox);
    m_width = millimetres(10, 1000, 1, 5, tr("How wide the picture prints, without its frame"));
    picture->addRow(tr("Width:"), m_width);
    m_height = new QLabel(tr("-"));
    picture->addRow(tr("Height:"), m_height);
    m_detail = millimetres(0.1, 5, 2, 0.05, tr("The smallest patch of colour. About your nozzle's width (0.4 mm) is "
                                               "as fine as it can print"));
    picture->addRow(tr("Detail:"), m_detail);
    m_frame = millimetres(0, 50, 1, 0.5, tr("A plain white frame all round (0: none)"));
    picture->addRow(tr("Frame:"), m_frame);
    m_brightness = whole(-100, 100, percent, tr("The whole picture lighter or darker"));
    picture->addRow(tr("Brightness:"), m_brightness);
    m_contrast = whole(-100, 100, percent, tr("More or less between light and dark"));
    picture->addRow(tr("Contrast:"), m_contrast);
    m_saturation = whole(-100, 100, percent, tr("Stronger or softer colours (-100 %: greys only)"));
    picture->addRow(tr("Colour:"), m_saturation);
    layout->addWidget(pictureBox);

    auto* reliefBox = new QGroupBox(tr("Relief"));
    auto* relief = new QVBoxLayout(reliefBox);
    relief->addWidget(wrapped(tr("The raised front follows:")));
    m_shape = new QSlider(Qt::Horizontal);
    m_shape->setRange(0, 100);
    m_shape->setToolTip(tr("Left: the picture's brightness, dark places thick (the truest colours). Right: the "
                           "subject's shape, like a carving. Between: some of each"));
    relief->addWidget(m_shape);
    auto* ends = new QHBoxLayout;
    ends->addWidget(new QLabel(tr("Brightness")));
    ends->addStretch();
    m_shapeText = new QLabel;
    ends->addWidget(m_shapeText);
    ends->addStretch();
    ends->addWidget(new QLabel(tr("Shape")));
    relief->addLayout(ends);
    // Its label rests on the list.
    auto* from = new QVBoxLayout;
    from->setSpacing(0);
    from->addWidget(new QLabel(tr("Shape comes from:")));
    m_shapeFrom = new QComboBox;
    m_shapeFrom->addItem(tr("Light parts raised"));
    m_shapeFrom->addItem(tr("Dark parts raised"));
    m_shapeFrom->addItem(tr("A depth picture (light = near)"));
    m_shapeFrom->setToolTip(tr("A photo doesn't say what's near and what's far. Raising its light (or dark) parts "
                               "often looks right; a depth picture, made in another program, is exact"));
    from->addWidget(m_shapeFrom);
    relief->addLayout(from);
    m_shapePicture = new QPushButton(tr("Choose Depth Picture..."));
    relief->addWidget(m_shapePicture);
    auto* reliefForm = new QFormLayout;
    m_shapeHeight = millimetres(0.1, 10, 2, 0.1, tr("The shape, from its lowest to its highest. Higher shapes need "
                                                    "a brighter light and lose some colour"));
    reliefForm->addRow(tr("Shape height:"), m_shapeHeight);
    m_smoothing = millimetres(0, 50, 1, 0.5, tr("Smooths the shape, so skin and cloth aren't rough"));
    reliefForm->addRow(tr("Smoothing:"), m_smoothing);
    relief->addLayout(reliefForm);
    layout->addWidget(reliefBox);

    auto* filamentBox = new QGroupBox(tr("Filaments"));
    auto* filament = new QVBoxLayout(filamentBox);
    filament->addWidget(wrapped(tr("Load them in this order. If a colour prints too weak, lower its strength here "
                                   "(more of it is then used); too strong, raise it.")));
    auto* filamentForm = new QFormLayout;
    const colourpicture::Filaments f = colourpicture::cmyWhite();
    for (int i = 0; i < 4; ++i) {
        const auto& one = i == 0 ? f.white : f.colours[std::size_t(i - 1)];
        auto* name = new QLabel(tr("<span style='background:#%1; border:1px solid #888'>&nbsp;&nbsp;&nbsp;&nbsp;"
                                   "</span>&nbsp; %2  %3:")
                                    .arg(one.colour, 6, 16, QLatin1Char('0'))
                                    .arg(i + 1)
                                    .arg(QString::fromStdString(one.name)));
        m_strength[std::size_t(i)] =
            whole(20, 500, percent, tr("How strongly it colours (or, for white, dims) the light, next to a typical "
                                       "lithophane filament"));
        filamentForm->addRow(name, m_strength[std::size_t(i)]);
    }
    filament->addLayout(filamentForm);
    layout->addWidget(filamentBox);

    auto* printBox = new QGroupBox(tr("Printing"));
    auto* print = new QVBoxLayout(printBox);
    print->addWidget(wrapped(tr("<b>Set the same two layer heights in your slicer</b>, or the colours land on the "
                                "wrong layers.")));
    auto* printForm = new QFormLayout;
    m_layer = millimetres(0.03, 0.4, 2, 0.02, tr("Thinner layers give more shades (0.08 mm suits most printers)"));
    printForm->addRow(tr("Layer height:"), m_layer);
    m_first = millimetres(0.03, 0.6, 2, 0.02, tr("The slicer's first layer height"));
    printForm->addRow(tr("First layer:"), m_first);
    m_colourLayers = whole(1, 12, QString(), tr("Layers of each colour at its strongest. More give deeper colours and "
                                                "more shades, and take longer"));
    printForm->addRow(tr("Layers per colour:"), m_colourLayers);
    m_thinnest = millimetres(0.03, 5, 2, 0.08, tr("White over the colours at the brightest places"));
    printForm->addRow(tr("Thinnest white:"), m_thinnest);
    m_thickest = millimetres(0.1, 10, 2, 0.2, tr("White over the colours at the darkest places. More gives deeper "
                                                 "blacks and a higher relief"));
    printForm->addRow(tr("Thickest white:"), m_thickest);
    print->addLayout(printForm);
    layout->addWidget(printBox);

    auto* resetButton = new QPushButton(tr("Put Everything Back to Normal"));
    layout->addWidget(resetButton);
    layout->addStretch();

    restore();
    for (auto* b : findChildren<QDoubleSpinBox*>())
        connect(b, &QDoubleSpinBox::valueChanged, this, &SettingsPanel::touched);
    for (auto* b : findChildren<QSpinBox*>())
        connect(b, &QSpinBox::valueChanged, this, &SettingsPanel::touched);
    connect(m_shape, &QSlider::valueChanged, this, &SettingsPanel::touched);
    connect(m_shapeFrom, &QComboBox::currentIndexChanged, this, &SettingsPanel::touched);
    connect(m_shapePicture, &QPushButton::clicked, this, &SettingsPanel::shapePictureWanted);
    connect(resetButton, &QPushButton::clicked, this, &SettingsPanel::reset);
    for (auto* w : findChildren<QWidget*>())
        if (qobject_cast<QAbstractSpinBox*>(w) || qobject_cast<QComboBox*>(w) || qobject_cast<QSlider*>(w)) {
            w->setFocusPolicy(Qt::StrongFocus);
            w->installEventFilter(this);
        }
    enable();
}

bool SettingsPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Wheel && !static_cast<QWidget*>(watched)->hasFocus()) {
        event->ignore();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

colourpicture::Settings SettingsPanel::settings() const
{
    colourpicture::Settings s;
    s.width = m_width->value();
    s.cell = m_detail->value();
    s.frame = m_frame->value();
    s.brightness = m_brightness->value() / 100.0;
    s.contrast = m_contrast->value() / 100.0;
    s.saturation = m_saturation->value() / 100.0;
    s.shape = m_shape->value() / 100.0;
    s.shapeFrom = static_cast<colourpicture::ShapeFrom>(m_shapeFrom->currentIndex());
    s.shapeHeight = m_shapeHeight->value();
    s.smoothing = m_smoothing->value();
    s.layer = m_layer->value();
    s.firstLayer = m_first->value();
    s.colourLayers = m_colourLayers->value();
    s.thinnest = m_thinnest->value();
    s.thickest = m_thickest->value();
    return s;
}

colourpicture::Filaments SettingsPanel::filaments() const
{
    colourpicture::Filaments f = colourpicture::cmyWhite();
    f.white.strength = m_strength[0]->value() / 100.0;
    for (std::size_t i = 0; i < 3; ++i)
        f.colours[i].strength = m_strength[i + 1]->value() / 100.0;
    return f;
}

void SettingsPanel::setShapeName(const QString& name)
{
    m_shapePicture->setText(name.isEmpty() ? tr("Choose Depth Picture...") : tr("Depth picture: %1").arg(name));
}

void SettingsPanel::setHeightText(const QString& text)
{
    m_height->setText(text);
}

void SettingsPanel::enable()
{
    const bool shape = m_shape->value() > 0;
    m_shapeFrom->setEnabled(shape);
    m_shapePicture->setEnabled(shape);
    m_shapePicture->setVisible(m_shapeFrom->currentIndex() == 2);
    m_shapeHeight->setEnabled(shape);
    m_smoothing->setEnabled(shape);
    m_shapeText->setText(tr("%1 % shape").arg(m_shape->value()));
}

void SettingsPanel::touched()
{
    enable();
    if (m_quiet)
        return;
    save();
    emit changed();
}

void SettingsPanel::restore()
{
    const colourpicture::Settings d;
    const QSettings p = preferences();
    const auto get = [&p](const char* key, double normal) {
        return p.value(QStringLiteral("picture/") + QLatin1String(key), normal).toDouble();
    };
    m_width->setValue(get("width", d.width));
    m_detail->setValue(get("detail", d.cell));
    m_frame->setValue(get("frame", d.frame));
    m_brightness->setValue(0);  // these three belong to one picture: not remembered
    m_contrast->setValue(0);
    m_saturation->setValue(0);
    m_shape->setValue(int(get("shape", 0)));
    m_shapeFrom->setCurrentIndex(std::clamp(int(get("shapeFrom", 0)), 0, 2));
    m_shapeHeight->setValue(get("shapeHeight", d.shapeHeight));
    m_smoothing->setValue(get("smoothing", d.smoothing));
    m_layer->setValue(get("layer", d.layer));
    m_first->setValue(get("firstLayer", d.firstLayer));
    m_colourLayers->setValue(int(get("colourLayers", d.colourLayers)));
    m_thinnest->setValue(get("thinnest", d.thinnest));
    m_thickest->setValue(get("thickest", d.thickest));
    for (std::size_t i = 0; i < 4; ++i)
        m_strength[i]->setValue(int(get(qPrintable(QStringLiteral("strength%1").arg(i + 1)), 100)));
}

void SettingsPanel::save() const
{
    QSettings p = preferences();
    const auto put = [&p](const char* key, double value) {
        p.setValue(QStringLiteral("picture/") + QLatin1String(key), value);
    };
    put("width", m_width->value());
    put("detail", m_detail->value());
    put("frame", m_frame->value());
    put("shape", m_shape->value());
    put("shapeFrom", m_shapeFrom->currentIndex());
    put("shapeHeight", m_shapeHeight->value());
    put("smoothing", m_smoothing->value());
    put("layer", m_layer->value());
    put("firstLayer", m_first->value());
    put("colourLayers", m_colourLayers->value());
    put("thinnest", m_thinnest->value());
    put("thickest", m_thickest->value());
    for (std::size_t i = 0; i < 4; ++i)
        put(qPrintable(QStringLiteral("strength%1").arg(i + 1)), m_strength[i]->value());
}

void SettingsPanel::reset()
{
    preferences().remove(QStringLiteral("picture"));
    m_quiet = true;
    restore();
    m_quiet = false;
    touched();
}

}  // namespace forge::lumen
