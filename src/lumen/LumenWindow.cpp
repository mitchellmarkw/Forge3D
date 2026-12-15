// SPDX-License-Identifier: GPL-3.0-or-later
#include "LumenWindow.h"

#include "BuildInfo.h"
#include "SettingsPanel.h"
#include "Slicer.h"
#include "Theme.h"
#include "Viewport.h"

#include "forge/core/Updates.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QImageReader>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>
#include <QtDebug>

#include <algorithm>
#include <cmath>

namespace forge::lumen {

namespace {

QSettings preferences()
{
    return QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Forge3D"),
                     QStringLiteral("Forge3D Lumen"));
}

QString versionText()
{
    const QString label = QString::fromLatin1(build::kReleaseLabel);
    return label.isEmpty() ? QString::fromLatin1(build::kVersion)
                           : QStringLiteral("%1 %2").arg(QString::fromLatin1(build::kVersion), label);
}

std::filesystem::path toPath(const QString& text)
{
    return std::filesystem::path(text.toStdU16String());
}

std::shared_ptr<const colourpicture::Pixels> toPixels(const QImage& image)
{
    const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
    std::vector<std::uint8_t> bytes;
    bytes.reserve(std::size_t(rgba.width()) * std::size_t(rgba.height()) * 4);
    for (int y = 0; y < rgba.height(); ++y)
        bytes.insert(bytes.end(), rgba.constScanLine(y), rgba.constScanLine(y) + rgba.width() * 4);
    return std::make_shared<colourpicture::Pixels>(colourpicture::fromRgba(rgba.width(), rgba.height(), bytes));
}

QImage toImage(const colourpicture::Pixels& p)
{
    return QImage(p.rgb.data(), p.width, p.height, p.width * 3, QImage::Format_RGB888).copy();
}

constexpr double kGramsPerMm3 = 1.24e-3;  // PLA

}  // namespace

// A picture, as big as fits, with its title over it.
class PictureView : public QWidget {
public:
    PictureView(const QString& title, const QString& empty) : m_title(title), m_empty(empty)
    {
        setMinimumSize(200, 160);
    }
    void setImage(const QImage& image)
    {
        m_image = image;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const int line = fontMetrics().height() + 8;
        p.drawText(QRect(0, 0, width(), line), Qt::AlignCenter, m_title);
        const QRect room = rect().adjusted(6, line, -6, -6);
        if (m_image.isNull()) {
            p.drawText(room, Qt::AlignCenter | Qt::TextWordWrap, m_empty);
            return;
        }
        const QSize size = m_image.size().scaled(room.size(), Qt::KeepAspectRatio);
        p.drawImage(QRect(room.center() - QPoint(size.width() / 2, size.height() / 2), size), m_image);
    }

private:
    QString m_title, m_empty;
    QImage m_image;
};

LumenWindow::LumenWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowIcon(QIcon(QStringLiteral(":/lumen/lumen.png")));
    setWindowTitle(QStringLiteral("Forge3D Lumen %1").arg(versionText()));
    resize(1200, 780);
    setAcceptDrops(true);

    m_tabs = new QTabWidget;
    auto* flat = new QWidget;
    auto* side = new QHBoxLayout(flat);
    m_original = new PictureView(tr("Your picture"), tr("Open a picture, paste one, or drop one here."));
    m_lit = new PictureView(tr("The print with a light behind it (estimate)"), tr("It shows here once there's a picture."));
    side->addWidget(m_original, 1);
    side->addWidget(m_lit, 1);
    m_tabs->addTab(flat, tr("Picture"));
    auto* solid = new QWidget;
    auto* column = new QVBoxLayout(solid);
    m_light = new QCheckBox(tr("Light on"));
    m_light->setChecked(true);
    m_light->setToolTip(tr("Off: the white relief, as it looks with no light behind it"));
    column->addWidget(m_light);
    m_viewport = new app::Viewport;
    column->addWidget(m_viewport, 1);
    m_tabs->addTab(solid, tr("3D"));

    auto* middle = new QWidget;
    auto* all = new QVBoxLayout(middle);
    all->addWidget(m_tabs, 1);
    m_facts = new QLabel(tr("No picture yet."));
    m_facts->setWordWrap(true);
    m_facts->setTextInteractionFlags(Qt::TextSelectableByMouse);
    all->addWidget(m_facts);
    setCentralWidget(middle);

    const QSettings forge(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Forge3D"),
                          QStringLiteral("Forge3D"));
    m_viewport->setPlateSize(forge.value(QStringLiteral("plate/x"), 220.0).toFloat(),
                             forge.value(QStringLiteral("plate/y"), 220.0).toFloat());

    auto* dock = new QDockWidget(tr("Settings"), this);
    dock->setObjectName(QStringLiteral("settings"));
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    m_panel = new SettingsPanel;
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(m_panel);
    scroll->setMinimumWidth(330);
    dock->setWidget(scroll);
    addDockWidget(Qt::RightDockWidgetArea, dock);

    makeMenus();

    // Worked out again a moment after the last change, away from the window.
    m_wait = new QTimer(this);
    m_wait->setSingleShot(true);
    m_wait->setInterval(250);
    connect(m_wait, &QTimer::timeout, this, &LumenWindow::work);
    m_poll = new QTimer(this);
    m_poll->setInterval(30);
    connect(m_poll, &QTimer::timeout, this, &LumenWindow::workDone);
    connect(m_panel, &SettingsPanel::changed, this, &LumenWindow::settingsChanged);
    connect(m_panel, &SettingsPanel::shapePictureWanted, this, &LumenWindow::chooseShapePicture);
    connect(m_light, &QCheckBox::toggled, this, &LumenWindow::show3d);

    statusBar()->showMessage(tr("Welcome to Forge3D Lumen. Open a picture to start."), 12000);
    if (preferences().value(QStringLiteral("updates/checkAtStart"), true).toBool())
        checkForUpdates(true);
}

LumenWindow::~LumenWindow()
{
    if (m_job.valid())
        m_job.wait();
}

void LumenWindow::makeMenus()
{
    QMenu* file = menuBar()->addMenu(tr("&File"));
    QAction* open = file->addAction(tr("&Open Picture..."), QKeySequence::Open, this, [this] { openPicture(); });
    QAction* paste = file->addAction(tr("&Paste Picture"), QKeySequence::Paste, this, [this] { pastePicture(); });
    file->addSeparator();
    m_export = file->addAction(tr("&Export for Printing..."), QKeySequence(Qt::CTRL | Qt::Key_E), this,
                               [this] { exportFile(); });
    m_export->setToolTip(tr("One 3MF with each colour set to its filament, or an STL for each colour"));
    m_send = file->addAction(tr("&Send to Slicer"), this, [this] { sendToSlicer(); });
    file->addAction(tr("&Choose Slicer..."), this, [this] { chooseSlicer(); });
    file->addSeparator();
    file->addAction(tr("E&xit"), this, [this] { close(); });
    m_export->setEnabled(false);
    m_send->setEnabled(false);

    QMenu* view = menuBar()->addMenu(tr("&View"));
    view->addAction(tr("&Fit the 3D View"), QKeySequence(Qt::Key_F), this, [this] { m_viewport->fitView(); });
    QMenu* theme = view->addMenu(tr("&Theme"));
    const auto setTheme = [this](app::theme::Choice c) {
        app::theme::save(c);
        app::theme::apply(*qApp, c);
        m_viewport->themeChanged();
    };
    theme->addAction(tr("Like &Windows"), this, [setTheme] { setTheme(app::theme::Choice::System); });
    theme->addAction(tr("&Light"), this, [setTheme] { setTheme(app::theme::Choice::Light); });
    theme->addAction(tr("&Dark"), this, [setTheme] { setTheme(app::theme::Choice::Dark); });

    QMenu* help = menuBar()->addMenu(tr("&Help"));
    help->addAction(tr("Check for &Updates..."), this, [this] { checkForUpdates(false); });
    QAction* atStart = help->addAction(tr("Check for Updates at &Start"));
    atStart->setCheckable(true);
    atStart->setChecked(preferences().value(QStringLiteral("updates/checkAtStart"), true).toBool());
    connect(atStart, &QAction::toggled, this,
            [](bool on) { preferences().setValue(QStringLiteral("updates/checkAtStart"), on); });
    help->addSeparator();
    help->addAction(tr("&About Forge3D Lumen"), this, [this] { showAbout(); });

    QToolBar* bar = addToolBar(tr("Main"));
    bar->setObjectName(QStringLiteral("main"));
    bar->setMovable(false);
    bar->addActions({open, paste});
    bar->addSeparator();
    bar->addActions({m_export, m_send});
}

QString LumenWindow::readImage(const QString& path, QImage& image) const
{
    QImageReader reader(path);
    reader.setAutoTransform(true);  // a phone photo taken sideways shows the right way up
    reader.setDecideFormatFromContent(true);
    image = reader.read();
    if (image.isNull())
        return tr("Can't read %1 (%2).").arg(QFileInfo(path).fileName(), reader.errorString());
    return {};
}

void LumenWindow::openPicture()
{
    const QString folder =
        preferences()
            .value(QStringLiteral("folder/open"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation))
            .toString();
    const QString path = QFileDialog::getOpenFileName(this, tr("Open a picture"), folder,
                                                      tr("Pictures (*.png *.jpg *.jpeg *.bmp *.gif);;All files (*)"));
    if (!path.isEmpty())
        openFile(path);
}

void LumenWindow::openFile(const QString& path)
{
    QImage image;
    if (const QString problem = readImage(path, image); !problem.isEmpty()) {
        QMessageBox::warning(this, tr("Forge3D Lumen"), problem);
        return;
    }
    preferences().setValue(QStringLiteral("folder/open"), QFileInfo(path).absolutePath());
    usePicture(image, QFileInfo(path).completeBaseName());
}

void LumenWindow::pastePicture()
{
    const QImage image = QGuiApplication::clipboard()->image();
    if (image.isNull()) {
        statusBar()->showMessage(tr("There's no picture on the clipboard."), 6000);
        return;
    }
    usePicture(image, tr("Pasted picture"));
}

void LumenWindow::usePicture(const QImage& image, const QString& name)
{
    // More than anyone can print: shrunk, so a camera's full size doesn't slow every change.
    constexpr int kMost = 3000;
    const QImage kept = image.width() > kMost || image.height() > kMost
                            ? image.scaled(kMost, kMost, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                            : image;
    m_name = name;
    m_picture = toPixels(kept);
    m_original->setImage(kept);
    m_fit = true;
    // A shape picture belongs to the picture before.
    m_shape.reset();
    m_panel->setShapeName({});
    setWindowTitle(QStringLiteral("%1 - Forge3D Lumen %2").arg(name, versionText()));
    qInfo().noquote() << "Picture:" << name << image.size();
    settingsChanged();
}

void LumenWindow::chooseShapePicture()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Choose the depth picture"), preferences().value(QStringLiteral("folder/open")).toString(),
        tr("Pictures (*.png *.jpg *.jpeg *.bmp *.gif);;All files (*)"));
    if (path.isEmpty())
        return;
    QImage image;
    if (const QString problem = readImage(path, image); !problem.isEmpty()) {
        QMessageBox::warning(this, tr("Forge3D Lumen"), problem);
        return;
    }
    m_shape = toPixels(image);
    m_panel->setShapeName(QFileInfo(path).fileName());
    settingsChanged();
}

void LumenWindow::settingsChanged()
{
    m_current = false;
    m_export->setEnabled(false);
    m_send->setEnabled(false);
    if (!m_picture)
        return;
    m_panel->setHeightText(
        tr("%1 mm").arg(m_panel->settings().width * m_picture->height / m_picture->width, 0, 'f', 1));
    m_wait->start();
}

void LumenWindow::work()
{
    if (!m_picture)
        return;
    if (m_job.valid()) {
        m_again = true;
        return;
    }
    const colourpicture::Settings s = m_panel->settings();
    if (s.shape > 0 && s.shapeFrom == colourpicture::ShapeFrom::Picture && !m_shape) {
        m_facts->setText(tr("Choose a depth picture for the shape (Relief), or have it come from the picture."));
        return;
    }
    m_facts->setText(tr("Working it out..."));
    m_job = std::async(std::launch::async, [s, f = m_panel->filaments(), picture = m_picture, shape = m_shape] {
        Result r;
        r.filaments = f;
        try {
            const auto plan = std::make_shared<colourpicture::Plan>(
                colourpicture::plan(*picture, shape ? *shape : colourpicture::Pixels{}, f, s));
            r.lit = toImage(colourpicture::lit(*plan, f));
            r.difference = colourpicture::difference(*plan, *picture, f);
            r.lightOn = std::make_shared<Mesh>(colourpicture::displayMesh(*plan, f, true));
            r.lightOff = std::make_shared<Mesh>(colourpicture::displayMesh(*plan, f, false));
            r.plan = plan;
        } catch (const std::exception& e) {
            r.problem = QString::fromUtf8(e.what());
        }
        return r;
    });
    m_poll->start();
}

void LumenWindow::workDone()
{
    if (!m_job.valid() || m_job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;
    m_poll->stop();
    Result r = m_job.get();
    if (m_again) {
        m_again = false;
        work();
        return;
    }
    if (m_wait->isActive())
        return;  // changed again meanwhile: that answer is on its way
    if (!r.problem.isEmpty()) {
        m_facts->setText(r.problem);
        return;
    }
    m_result = std::move(r);
    m_current = true;
    m_export->setEnabled(true);
    m_send->setEnabled(true);
    m_lit->setImage(m_result.lit);
    show3d();

    const colourpicture::Plan& p = *m_result.plan;
    const colourpicture::Settings& s = p.settings;
    const double cell = s.cell * s.cell;
    std::array<double, 4> volume{};
    for (std::size_t i = 0; i < p.white.size(); ++i) {
        volume[0] += cell * (p.coloursTo() + p.white[i]);
        for (std::size_t c = 0; c < 3; ++c) {
            const double v = cell * p.layers[c][i] * s.layer;
            volume[c + 1] += v;
            volume[0] -= v;
        }
    }
    QStringList grams;
    for (std::size_t i = 0; i < 4; ++i)
        grams << tr("%1 %2 g").arg(QString::fromStdString(i == 0 ? m_result.filaments.white.name
                                                                 : m_result.filaments.colours[i - 1].name))
                     .arg(volume[i] * kGramsPerMm3, 0, 'f', 1);
    const int layers = 1 + int(std::lround((p.thickness() - s.firstLayer) / s.layer));
    const QString close = m_result.difference < 4    ? tr("very close to the picture")
                          : m_result.difference < 9  ? tr("close to the picture")
                          : m_result.difference < 16 ? tr("some colours are off")
                                                     : tr("a long way from the picture");
    m_facts->setText(tr("%1 x %2 mm with its frame, %3 mm thick, %4 layers.  %5 (without the waste from changing "
                        "colour).  Estimated colours: %6.")
                         .arg(p.width(), 0, 'f', 1)
                         .arg(p.height(), 0, 'f', 1)
                         .arg(p.thickness(), 0, 'f', 2)
                         .arg(layers)
                         .arg(grams.join(QStringLiteral(", ")), close));
}

void LumenWindow::show3d()
{
    if (!m_result.plan)
        return;
    app::DisplayItem item;
    item.id = 1;
    item.mesh = m_light->isChecked() ? m_result.lightOn : m_result.lightOff;
    item.color = {0.92f, 0.92f, 0.90f};
    m_viewport->setItems({item});
    if (m_fit) {
        m_fit = false;
        m_viewport->fitView();
    }
}

bool LumenWindow::partsReady(std::vector<colourpicture::Part>& parts)
{
    if (!m_current)
        return false;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        parts = colourpicture::parts(*m_result.plan, m_result.filaments);
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, tr("Forge3D Lumen"),
                             tr("Could not make the parts:\n%1").arg(QString::fromUtf8(e.what())));
        return false;
    }
    QApplication::restoreOverrideCursor();
    return true;
}

void LumenWindow::exportFile()
{
    if (!m_current)
        return;
    const QString folder =
        preferences()
            .value(QStringLiteral("folder/export"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
            .toString();
    const QString orca = tr("3MF for Bambu Studio, OrcaSlicer, Creality Print (*.3mf)");
    const QString prusa = tr("3MF for PrusaSlicer, SuperSlicer (*.3mf)"), stl = tr("An STL for each colour (*.stl)");
    // The kind used last, or the one for the slicer chosen.
    const QStringList kinds{orca, prusa, stl};
    QString kind = kinds[std::clamp(
        preferences().value(QStringLiteral("export/kind"), app::slicer::prusaFamily() ? 1 : 0).toInt(), 0, 2)];
    QString path = QFileDialog::getSaveFileName(this, tr("Export for printing"),
                                                QDir(folder).filePath(m_name + (kind == stl ? QStringLiteral(".stl")
                                                                                            : QStringLiteral(".3mf"))),
                                                kinds.join(QStringLiteral(";;")), &kind);
    if (path.isEmpty())
        return;
    const bool separate = kind == stl;
    const QFileInfo info(path);
    const bool known = info.suffix().compare(QLatin1String("3mf"), Qt::CaseInsensitive) == 0 ||
                       info.suffix().compare(QLatin1String("stl"), Qt::CaseInsensitive) == 0;
    const QString base = info.dir().filePath(known ? info.completeBaseName() : info.fileName());
    std::vector<colourpicture::Part> parts;
    if (!partsReady(parts))
        return;
    preferences().setValue(QStringLiteral("folder/export"), info.absolutePath());
    preferences().setValue(QStringLiteral("export/kind"), kinds.indexOf(kind));
    try {
        if (separate) {
            QStringList there;
            const auto fileFor = [&base](const colourpicture::Part& p) {
                return QStringLiteral("%1 - %2 %3.stl").arg(base).arg(p.filament).arg(
                    QString::fromStdString(p.mesh.name));
            };
            for (const auto& p : parts)
                if (QFileInfo::exists(fileFor(p)))
                    there << QFileInfo(fileFor(p)).fileName();
            if (!there.isEmpty() &&
                QMessageBox::question(this, tr("Export for printing"),
                                      tr("These files are already there. Replace them?\n%1")
                                          .arg(there.join(QLatin1Char('\n')))) != QMessageBox::Yes)
                return;
            for (const auto& p : parts)
                writeMeshes({p.mesh}, toPath(fileFor(p)), ExportFormat::Stl);
            statusBar()->showMessage(tr("Exported %1 STL files. In the slicer, add them together as one object with "
                                        "several parts.")
                                         .arg(parts.size()),
                                     12000);
        } else {
            const QString file = base + QStringLiteral(".3mf");
            // The dialog asked about the name it was given; ask again if ours is different.
            if (file != path && QFileInfo::exists(file) &&
                QMessageBox::question(this, tr("Export for printing"),
                                      tr("%1 is already there. Replace it?").arg(QFileInfo(file).fileName())) !=
                    QMessageBox::Yes)
                return;
            colourpicture::write3mf(parts, *m_result.plan, m_name.toStdString(),
                                    kind == prusa ? colourpicture::SlicerFamily::Prusa
                                                  : colourpicture::SlicerFamily::Orca,
                                    toPath(file));
            statusBar()->showMessage(tr("Exported %1").arg(QDir::toNativeSeparators(file)), 8000);
        }
    } catch (const std::exception& e) {
        qWarning() << "Export failed:" << e.what();
        QMessageBox::warning(this, tr("Forge3D Lumen"),
                             tr("Export did not work:\n%1").arg(QString::fromUtf8(e.what())));
    }
}

void LumenWindow::chooseSlicer()
{
    if (const QString picked = app::slicer::choose(this); !picked.isEmpty())
        statusBar()->showMessage(tr("Send to Slicer will use: %1").arg(picked), 6000);
}

void LumenWindow::sendToSlicer()
{
    if (!m_current || !app::slicer::ready(this))
        return;
    std::vector<colourpicture::Part> parts;
    if (!partsReady(parts))
        return;
    const QString path = app::slicer::temporaryFile(m_name);
    try {
        colourpicture::write3mf(parts, *m_result.plan, m_name.toStdString(),
                                app::slicer::prusaFamily() ? colourpicture::SlicerFamily::Prusa
                                                           : colourpicture::SlicerFamily::Orca,
                                toPath(path));
    } catch (const std::exception& e) {
        QMessageBox::warning(this, tr("Forge3D Lumen"), tr("Could not prepare the file for the slicer:\n%1")
                                                            .arg(QString::fromUtf8(e.what())));
        return;
    }
    if (app::slicer::open(this, path))
        statusBar()->showMessage(tr("Sent to the slicer. Set its layer height to %1 mm and first layer to %2 mm.")
                                     .arg(m_result.plan->settings.layer, 0, 'f', 2)
                                     .arg(m_result.plan->settings.firstLayer, 0, 'f', 2),
                                 15000);
}

void LumenWindow::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasImage() ||
        (event->mimeData()->hasUrls() && event->mimeData()->urls().constFirst().isLocalFile()))
        event->acceptProposedAction();
}

void LumenWindow::dropEvent(QDropEvent* event)
{
    if (event->mimeData()->hasUrls() && event->mimeData()->urls().constFirst().isLocalFile())
        openFile(event->mimeData()->urls().constFirst().toLocalFile());
    else if (const QImage image = qvariant_cast<QImage>(event->mimeData()->imageData()); !image.isNull())
        usePicture(image, tr("Dropped picture"));
}

void LumenWindow::checkForUpdates(bool quietly)
{
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    QNetworkRequest request(QUrl(QString::fromLatin1(updates::kReleasesApi)));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("Forge3D-Lumen/%1").arg(QString::fromLatin1(build::kVersion)));
    request.setTransferTimeout(15000);
    QNetworkReply* reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, quietly] {
        reply->deleteLater();
        std::optional<updates::Release> newer;
        QString problem;
        if (reply->error() != QNetworkReply::NoError) {
            problem = reply->errorString();
        } else {
            try {
                newer = updates::newerRelease(reply->readAll().toStdString(), build::kVersion, updates::kLumenTags,
                                              build::kAppName);
            } catch (const std::exception& e) {
                problem = QString::fromUtf8(e.what());
            }
        }
        if (!problem.isEmpty()) {
            qWarning().noquote() << "Update check failed:" << problem;
            if (!quietly)
                QMessageBox::warning(this, tr("Check for Updates"),
                                     tr("Couldn't check for updates (%1).").arg(problem.toHtmlEscaped()));
            return;
        }
        if (!newer) {
            qInfo() << "Update check: up to date";
            if (!quietly)
                QMessageBox::information(this, tr("Check for Updates"),
                                         tr("You have the newest Forge3D Lumen (%1).").arg(versionText()));
            return;
        }
        const QString name = QString::fromStdString(newer->name), url = QString::fromStdString(newer->url);
        qInfo().noquote() << "Update check: newer release" << name << url;
        if (quietly) {
            auto* note = new QLabel(tr("<a href=\"%1\">%2 is out: download</a>").arg(url, name.toHtmlEscaped()));
            note->setOpenExternalLinks(true);
            statusBar()->addPermanentWidget(note);
            return;
        }
        if (QMessageBox::question(this, tr("Check for Updates"),
                                  tr("%1 is out (you have %2). Download it?").arg(name, versionText())) ==
            QMessageBox::Yes)
            QDesktopServices::openUrl(QUrl(url));
    });
}

void LumenWindow::showAbout()
{
    QMessageBox::about(
        this, tr("About Forge3D Lumen"),
        tr("<b>Forge3D Lumen %1</b><p>Turns a picture into layers of cyan, magenta, yellow and white filament with a "
           "raised front: hold it up to a light and it shows in full colour. The companion to Forge3D and Forge3D "
           "Scenery.</p><p>Free software under the GNU General Public License, version 3 or later.</p>")
            .arg(versionText()));
}

}  // namespace forge::lumen
