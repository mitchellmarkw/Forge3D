// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/ColourPicture.h"

#include <QImage>
#include <QMainWindow>

#include <future>
#include <memory>

class QAction;
class QCheckBox;
class QLabel;
class QNetworkAccessManager;
class QTabWidget;
class QTimer;

namespace forge::app {
class Viewport;
}

namespace forge::lumen {

class PictureView;
class SettingsPanel;

// Forge3D Lumen's window: the picture, how its print should look with the light on (and
// in 3D), and its settings.
class LumenWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit LumenWindow(QWidget* parent = nullptr);
    ~LumenWindow() override;

    void openFile(const QString& path);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    // One answer from the background: the stack, and how it looks.
    struct Result {
        std::shared_ptr<const colourpicture::Plan> plan;
        colourpicture::Filaments filaments;
        QImage lit;
        std::shared_ptr<const Mesh> lightOn, lightOff;
        double difference = 0;
        QString problem;
    };

    void makeMenus();
    void openPicture();
    void pastePicture();
    void usePicture(const QImage& image, const QString& name);
    void chooseShapePicture();
    void settingsChanged();
    void work();
    void workDone();
    void show3d();
    bool partsReady(std::vector<colourpicture::Part>& parts);
    void exportFile();
    void sendToSlicer();
    void chooseSlicer();
    void checkForUpdates(bool quietly);
    void showAbout();
    QString readImage(const QString& path, QImage& image) const;  // a problem, in words

    SettingsPanel* m_panel = nullptr;
    QTabWidget* m_tabs = nullptr;
    PictureView* m_original = nullptr;
    PictureView* m_lit = nullptr;
    app::Viewport* m_viewport = nullptr;
    QCheckBox* m_light = nullptr;
    QLabel* m_facts = nullptr;
    QAction *m_export = nullptr, *m_send = nullptr;
    QTimer *m_wait = nullptr, *m_poll = nullptr;
    QNetworkAccessManager* m_network = nullptr;

    QString m_name;
    std::shared_ptr<const colourpicture::Pixels> m_picture, m_shape;
    std::future<Result> m_job;
    bool m_again = false;   // something changed while the job was running
    bool m_fit = false;     // a new picture: fit the 3D view to it
    Result m_result;
    bool m_current = false;  // m_result is for the settings as they are now
};

}  // namespace forge::lumen
