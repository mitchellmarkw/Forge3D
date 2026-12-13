// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/BrickFigure.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QGroupBox;
class QPushButton;
class QSpinBox;

namespace forge::app {

// Brick Figure (slice 107; a panel in 108): where the head comes off (a disc shown on the
// figure, moved up or down the neck and tipped), how it sits on the body, and the body.
class BrickFigurePanel : public QWidget {
    Q_OBJECT

public:
    explicit BrickFigurePanel(QWidget* parent = nullptr);
    // `figureHeight`: offered as the height the first time.
    void start(const QString& title, double figureHeight);
    brickfig::Settings settings() const;  // the head's mask isn't here (MainWindow has it)
    bool headByMask() const;  // the head chosen by a mask alone, cut flat through its edge
    bool longHair() const;    // the neck's cut, and long hair painted below it (slice 176)
    // Slice 183: a standard brick head with the face transplanted, the face painted or clicked.
    brickfig::HeadStyle headStyle() const;
    bool facePainted() const;
    void setFaceState(int strokes, int points, int picking);
    // Slice 185: the hair (or a hat) made a piece that goes on the brick head; how much is painted.
    bool hairPiece() const;
    bool hairBelow() const;  // slice 186
    void setHairStrokes(int strokes);
    // Centre on a Feature (slice 176): picking the point; the Head sideways by it sets.
    void setCentrePicking(bool picking);
    void setSide(double side);
    bool showPreview() const;
    // How much of the head is painted (0: none yet).
    void setMaskStrokes(int strokes);
    void setStatus(const QString& text, bool problem);
    // The head's cut, dragged in the view (slice 159).
    void setCut(double raise, double tilt);
    // The head's width points (slice 163): 0 not picking, 1 or 2 the point wanted next; `points`
    // how many are set (2: the head's sized by them).
    void setWidthPicking(int stage, int points);

signals:
    void cutChanged();
    void changed();  // anything that changes the brick figure (its preview follows)
    void paintHeadRequested();
    void applyRequested();
    void cancelRequested();
    void pickWidthRequested();   // Pick Two Points (or Stop Picking)
    void clearWidthRequested();  // back to sizing by the head's height
    void centreRequested();      // Centre on a Feature (or Stop Picking), slice 176
    void paintFaceRequested();   // slice 183
    void pickFaceRequested();    // Click Eyes and Chin (or Stop Picking)
    void paintHairRequested();   // slice 185

private:
    QLabel* m_title = nullptr;
    QComboBox* m_headCut = nullptr;
    QComboBox* m_headStyle = nullptr;  // slice 183
    QGroupBox* m_cutBox = nullptr;
    QGroupBox* m_headBox = nullptr;
    QGroupBox* m_faceBox = nullptr;
    QComboBox* m_facePick = nullptr;
    QLabel* m_faceHint = nullptr;
    QLabel* m_faceState = nullptr;
    QPushButton* m_faceAction = nullptr;
    QSpinBox* m_faceDepth = nullptr;  // slice 184
    QDoubleSpinBox* m_faceIn = nullptr;
    QDoubleSpinBox* m_faceOut = nullptr;
    int m_faceStrokes = 0, m_facePoints = 0, m_facePicking = 0;
    QGroupBox* m_hairBox = nullptr;  // slice 185
    QCheckBox* m_hairPiece = nullptr;
    QCheckBox* m_hairBelow = nullptr;
    QLabel* m_hairHint = nullptr;
    QLabel* m_hairState = nullptr;
    QPushButton* m_hairPaint = nullptr;
    int m_hairStrokes = 0;
    void showHeadStyle();
    QWidget* m_cutPlace = nullptr;
    QWidget* m_maskPlace = nullptr;
    QLabel* m_maskState = nullptr;
    QCheckBox* m_preview = nullptr;
    void showHeadCut();
    QDoubleSpinBox* m_raise = nullptr;
    QDoubleSpinBox* m_tilt = nullptr;
    QSpinBox* m_headSize = nullptr;
    QDoubleSpinBox* m_forward = nullptr;
    QDoubleSpinBox* m_side = nullptr;  // slice 160
    QPushButton* m_centreOn = nullptr;  // slice 176
    QLabel* m_maskHint = nullptr;
    QPushButton* m_paint = nullptr;
    int m_strokes = 0;
    QPushButton* m_pickWidth = nullptr;  // slice 163
    QPushButton* m_clearWidth = nullptr;
    QLabel* m_widthState = nullptr;
    QDoubleSpinBox* m_headWidth = nullptr;
    QDoubleSpinBox* m_post = nullptr;
    QDoubleSpinBox* m_postWidth = nullptr;  // slice 177
    QDoubleSpinBox* m_studHoles = nullptr;  // slice 180
    QComboBox* m_build = nullptr;
    QDoubleSpinBox* m_height = nullptr;
    QDoubleSpinBox* m_fit = nullptr;
    QDoubleSpinBox* m_grip = nullptr;
    QLabel* m_status = nullptr;
    void remember() const;
};

}  // namespace forge::app
