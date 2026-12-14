// SPDX-License-Identifier: GPL-3.0-or-later
#include "BrickFigurePanel.h"

#include <cmath>

#include "forge/core/FigureStyle.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace forge::app {
namespace {

QSettings preferences()
{
    return QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Forge3D"), QStringLiteral("Forge3D"));
}

QLabel* wrapped(const QString& text)
{
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    return label;
}

QDoubleSpinBox* spin(double lo, double hi, int decimals, double step, const QString& suffix, const QString& tip)
{
    auto* box = new QDoubleSpinBox;
    box->setRange(lo, hi);
    box->setDecimals(decimals);
    box->setSingleStep(step);
    box->setSuffix(suffix);
    box->setKeyboardTracking(false);
    box->setToolTip(tip);
    return box;
}

}  // namespace

BrickFigurePanel::BrickFigurePanel(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_title = new QLabel;
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    m_title->setWordWrap(true);
    layout->addWidget(m_title);
    layout->addWidget(wrapped(tr("Puts the figure's own head on a new toy body in the build of the brick-compatible "
                                 "figures. The figure stays as it is; the brick figure is made beside it.")));

    // The head: the figure's own, or a standard brick head with its face on it (slice 183).
    auto* styleBox = new QGroupBox(tr("The head"));
    auto* styleColumn = new QVBoxLayout(styleBox);
    m_headStyle = new QComboBox;
    m_headStyle->addItem(tr("The figure's own head"));
    m_headStyle->addItem(tr("A standard brick head, the face wrapped round its front"));
    m_headStyle->addItem(tr("A standard brick head, the face on a flat front"));
    m_headStyle->setToolTip(tr("The figure's own head, cut off and sized; or the toys' standard head (10.11 mm across, a hollow "
                               "stud on top for their hair and hats) with the figure's face transplanted onto it: wrapped "
                               "round its front (it looks like a toy head; hats and hair fit), or on a flat front"));
    auto* styleList = new QVBoxLayout;
    styleList->setSpacing(0);
    styleList->addWidget(new QLabel(tr("Head:")));
    styleList->addWidget(m_headStyle);
    styleColumn->addLayout(styleList);
    layout->addWidget(styleBox);

    m_faceBox = new QGroupBox(tr("The face"));
    auto* faceColumn = new QVBoxLayout(m_faceBox);
    m_facePick = new QComboBox;
    m_facePick->addItem(tr("Painting over it"));
    m_facePick->addItem(tr("Clicking its eyes and chin"));
    m_facePick->setToolTip(tr("Paint over the face (eyes, nose, mouth and chin; it's made as wide as the head's face), or click "
                              "the two eyes and the chin (an oval from the brows to under the chin; the eyes set the toys' "
                              "apart)"));
    auto* pickList = new QVBoxLayout;
    pickList->setSpacing(0);
    pickList->addWidget(new QLabel(tr("Choose the face by:")));
    pickList->addWidget(m_facePick);
    faceColumn->addLayout(pickList);
    m_faceHint = wrapped({});
    faceColumn->addWidget(m_faceHint);
    m_faceState = wrapped({});
    faceColumn->addWidget(m_faceState);
    m_faceAction = new QPushButton;
    faceColumn->addWidget(m_faceAction);
    auto* faceForm = new QFormLayout;
    m_faceDepth = new QSpinBox;
    m_faceDepth->setRange(20, 300);
    m_faceDepth->setSingleStep(10);
    m_faceDepth->setSuffix(tr(" %"));
    m_faceDepth->setKeyboardTracking(false);
    m_faceDepth->setToolTip(tr("How deep the face is: 100% is the face as it is, its depth in proportion to its size on the head; "
                               "less makes it shallower, more deeper"));
    faceForm->addRow(tr("Face depth:"), m_faceDepth);
    m_faceIn = spin(0.0, 3.0, 2, 0.1, tr(" mm"),
                    tr("Sinks the whole face into the head by this much (0: its edges on the head's surface)"));
    faceForm->addRow(tr("Set into the head by:"), m_faceIn);
    m_faceOut = spin(0.0, 5.0, 2, 0.1, tr(" mm"),
                     tr("If set, nothing stands out of the head further than this: what would is pressed in, not cut off. "
                        "About 0.8 mm lets the toys' hats sit low over the face; the face is from the brows down, so "
                        "their hair and hats usually fit without a limit"));
    m_faceOut->setSpecialValueText(tr("No limit"));
    faceForm->addRow(tr("Stands out at most:"), m_faceOut);
    faceColumn->addLayout(faceForm);
    layout->addWidget(m_faceBox);

    // The hair (or a hat) as a piece that goes on the brick head (slice 185).
    m_hairBox = new QGroupBox(tr("Hair or headgear"));
    auto* hairColumn = new QVBoxLayout(m_hairBox);
    m_hairPiece = new QCheckBox(tr("Make the hair (or hat) a piece that fits on the head"));
    m_hairPiece->setToolTip(tr("Paints over the figure's hair (or hat) to make it a piece of its own that goes on the brick "
                               "head as the toys' hair does: its shape as on the figure, made big enough to cover the head, "
                               "at least 0.8 mm thick, hollow inside with the fit, gripping the head's stud"));
    hairColumn->addWidget(m_hairPiece);
    m_hairHint = wrapped(tr("Paint over all the hair (or the hat), not the face: from the eyebrows up, round the back "
                            "and sides, and down past the shoulders for long hair."));
    hairColumn->addWidget(m_hairHint);
    m_hairState = wrapped({});
    hairColumn->addWidget(m_hairState);
    m_hairBelow = new QCheckBox(tr("Let it hang below the head (long hair)"));
    m_hairBelow->setToolTip(tr("Keeps the hair painted below the head, past the shoulders, as on the figure: none where the torso "
                               "goes or round the tops of the arms, with the fit. Otherwise the hair stops at the head"));
    hairColumn->addWidget(m_hairBelow);
    m_hairPaint = new QPushButton(tr("Paint the Hair..."));
    m_hairPaint->setToolTip(tr("Paint the mask over the hair (or hat), then come back here"));
    hairColumn->addWidget(m_hairPaint);
    layout->addWidget(m_hairBox);

    auto* cutBox = new QGroupBox(tr("Where the head comes off"));
    m_cutBox = cutBox;
    auto* cut = new QVBoxLayout(cutBox);
    // The way it's chosen, its label resting on its list.
    m_headCut = new QComboBox;
    m_headCut->addItem(tr("A flat cut at the neck (the orange disc)"));
    m_headCut->addItem(tr("A mask painted over the head"));
    m_headCut->addItem(tr("The flat cut, and long hair painted below it"));
    m_headCut->setToolTip(tr("A flat cut you move up or down the neck and tip (everything above it is the head); a mask "
                             "you paint over the head (for a collar a flat cut wouldn't follow): the cut goes flat "
                             "through the paint's edge; or the flat cut with long hair painted below it kept too, "
                             "squared off round the torso"));
    auto* headCutColumn = new QVBoxLayout;
    headCutColumn->setSpacing(0);
    headCutColumn->addWidget(new QLabel(tr("Choose the head by:")));
    headCutColumn->addWidget(m_headCut);
    cut->addLayout(headCutColumn);
    m_cutPlace = new QWidget;
    auto* cutColumn = new QVBoxLayout(m_cutPlace);
    cutColumn->setContentsMargins(0, 0, 0, 0);
    cutColumn->addWidget(wrapped(tr("The orange disc on the figure is the cut: found under the chin, where the neck "
                                    "is narrowest. Move it until it's where the head should come off: drag it in the view (by its "
                                    "middle or sides to slide it up or down the neck, by its front or back edge "
                                    "to tip it), or set it here.")));
    auto* cutForm = new QFormLayout;
    m_raise = spin(-figurestyle::kMostRaise, figurestyle::kMostRaise, 1, 0.5, tr(" mm"),
                   tr("Move the cut up the neck (more) or down it (less than 0) from where Forge3D found it"));
    cutForm->addRow(tr("Cut higher by:"), m_raise);
    m_tilt = spin(-figurestyle::kMostTilt, figurestyle::kMostTilt, 0, 5.0, tr("°"),
                  tr("Tip the cut forward, lower at the front (more), or back (less than 0): under a chin, or along "
                     "a jaw"));
    cutForm->addRow(tr("Tip forward:"), m_tilt);
    cutColumn->addLayout(cutForm);
    cut->addWidget(m_cutPlace);
    m_maskPlace = new QWidget;
    auto* maskColumn = new QVBoxLayout(m_maskPlace);
    maskColumn->setContentsMargins(0, 0, 0, 0);
    m_maskHint = wrapped({});
    maskColumn->addWidget(m_maskHint);
    m_maskState = wrapped({});
    maskColumn->addWidget(m_maskState);
    m_paint = new QPushButton(tr("Paint the Head..."));
    auto* paint = m_paint;
    maskColumn->addWidget(paint);
    cut->addWidget(m_maskPlace);
    layout->addWidget(cutBox);

    auto* headBox = new QGroupBox(tr("The head on the body"));
    m_headBox = headBox;
    auto* headForm = new QFormLayout(headBox);
    m_headSize = new QSpinBox;
    m_headSize->setRange(int(brickfig::kLeastHeadSize * 100), int(brickfig::kMostHeadSize * 100));
    m_headSize->setSingleStep(5);
    m_headSize->setSuffix(tr(" %"));
    m_headSize->setToolTip(tr("The head's size: 100% is the usual (the top 27% of the height, as the toys); more makes a bigger "
                              "head on the same body"));
    headForm->addRow(tr("Head size:"), m_headSize);
    // Sized by two points across the face instead (slice 163), not fooled by hair or a hat.
    auto* widthHint = wrapped(tr("Hair or a hat making the head the wrong size? Size it across the face instead: "
                                 "click Pick Two Points, then (looking at the face straight on) click its left and "
                                 "right temple, or its cheeks."));
    headForm->addRow(widthHint);
    m_pickWidth = new QPushButton(tr("Pick Two Points"));
    m_pickWidth->setToolTip(tr("Turns the view to the front; then click one side of the face and the other"));
    m_clearWidth = new QPushButton(tr("Size by Height"));
    m_clearWidth->setToolTip(tr("Forget the two points: size the head by its height again"));
    auto* widthButtons = new QHBoxLayout;
    widthButtons->addWidget(m_pickWidth);
    widthButtons->addWidget(m_clearWidth);
    headForm->addRow(widthButtons);
    m_widthState = wrapped({});
    headForm->addRow(m_widthState);
    m_headWidth = spin(0.0, 200.0, 1, 0.5, tr(" mm"),
                       tr("How far apart the two points are on the brick head; the toys' face is 10.11 mm across at their 41.83 mm "
                          "(Head size still makes it bigger or smaller)"));
    m_headWidth->setSpecialValueText(tr("As the toys' face"));
    headForm->addRow(tr("Between the points:"), m_headWidth);
    connect(m_pickWidth, &QPushButton::clicked, this, &BrickFigurePanel::pickWidthRequested);
    connect(m_clearWidth, &QPushButton::clicked, this, &BrickFigurePanel::clearWidthRequested);
    m_forward = spin(-40.0, 40.0, 1, 0.5, tr(" mm"),
                     tr("The middle of the head's neck sits on the post's middle; move the head forward (more) or "
                        "back (less than 0) from there"));
    headForm->addRow(tr("Head forward by:"), m_forward);
    m_side = spin(-40.0, 40.0, 1, 0.5, tr(" mm"),
                  tr("Move the head to the right as you face it (more) or to the left (less than 0), to centre the "
                     "face over the post"));
    headForm->addRow(tr("Head sideways by:"), m_side);
    // Or by a feature in the middle of the face (slice 176).
    m_centreOn = new QPushButton(tr("Centre on a Feature"));
    m_centreOn->setToolTip(tr("Turns the view to the front; then click a feature in the middle of the face (its nose, "
                              "say): the head's moved left or right to put it over the middle of the torso"));
    headForm->addRow(m_centreOn);
    connect(m_centreOn, &QPushButton::clicked, this, &BrickFigurePanel::centreRequested);
    layout->addWidget(headBox);

    auto* bodyBox = new QGroupBox(tr("The body"));
    auto* bodyLayout = new QVBoxLayout(bodyBox);
    // The build list, its label resting on it.
    m_build = new QComboBox;
    m_build->addItem(tr("Parts that go together (the arms, legs and head turn)"));
    m_build->addItem(tr("One piece"));
    m_build->setToolTip(tr("Parts: the head, torso, two arms and two legs: the arms turn on pegs, the legs on the "
                           "hips' axle, the head on its post. One piece: the whole figure as a single shape"));
    auto* buildColumn = new QVBoxLayout;
    buildColumn->setSpacing(0);
    buildColumn->addWidget(new QLabel(tr("Build as:")));
    buildColumn->addWidget(m_build);
    bodyLayout->addLayout(buildColumn);
    auto* bodyForm = new QFormLayout;
    m_height = spin(brickfig::kLeastHeight, brickfig::kMostHeight, 2, 5.0, tr(" mm"),
                    tr("How tall the brick figure is printed, head included (the toys are 41.83 mm, to the top of their head's stud)"));
    bodyForm->addRow(tr("Height:"), m_height);
    auto* standard = new QPushButton(tr("Standard Size (41.83 mm)"));
    standard->setToolTip(tr("The height of the brick-compatible toys, so it stands with them"));
    connect(standard, &QPushButton::clicked, this, [this] { m_height->setValue(brickfig::kStandardHeight); });
    bodyForm->addRow(QString(), standard);
    m_fit = spin(0.0, 1.0, 2, 0.05, tr(" mm"),
                 tr("Room round each peg and the axle in their holes, and round the head's post: more if the parts "
                    "are tight"));
    bodyForm->addRow(tr("Fit:"), m_fit);
    m_post = spin(0.5, 80.0, 1, 0.1, tr(" mm"), tr("How tall the post the head sits on stands above the torso"));
    bodyForm->addRow(tr("Head post height:"), m_post);
    m_postWidth = spin(0.0, 40.0, 2, 0.05, tr(" mm"),
                       tr("How thick the post the head goes on is: 4.9 mm fits the toys' heads and bodies. 0: in proportion "
                          "to the figure's height (4.9 mm at the toys' 41.83 mm)"));
    m_postWidth->setSpecialValueText(tr("In proportion"));
    bodyForm->addRow(tr("Head post diameter:"), m_postWidth);
    m_studHoles = spin(0.0, 20.0, 2, 0.05, tr(" mm"),
                       tr("Holes for the toys' studs, as their legs have: one up into each foot, and one in the back of each "
                          "leg, a stud's pitch (8 mm) apart, so the figure stands on bricks and against them. 5 mm fits the "
                          "toys' studs; 0: none"));
    m_studHoles->setSpecialValueText(tr("None"));
    bodyForm->addRow(tr("Stud holes (feet, backs of legs):"), m_studHoles);
    m_grip = spin(0.0, 10.0, 1, 0.5, tr(" mm"),
                  tr("The hole through each C-shaped hand, for an accessory's handle (Accessories makes handles 3 mm "
                     "across). None: solid hands"));
    m_grip->setSpecialValueText(tr("None"));
    bodyForm->addRow(tr("Grip holes:"), m_grip);
    bodyLayout->addLayout(bodyForm);
    layout->addWidget(bodyBox);

    m_preview = new QCheckBox(tr("Show the brick figure beside the figure"));
    m_preview->setToolTip(tr("A quick, rougher look at the brick figure where it will be made, following every change "
                             "(the head's socket isn't shown)"));
    m_preview->setChecked(preferences().value(QStringLiteral("brickFigure/preview"), true).toBool());
    layout->addWidget(m_preview);
    m_status = wrapped({});
    m_status->hide();
    layout->addWidget(m_status);
    auto* buttons = new QHBoxLayout;
    auto* cancel = new QPushButton(tr("Cancel"));
    auto* apply = new QPushButton(tr("Make Brick Figure"));
    apply->setDefault(true);
    buttons->addStretch(1);
    buttons->addWidget(cancel);
    buttons->addWidget(apply);
    layout->addLayout(buttons);
    layout->addStretch(1);

    for (QDoubleSpinBox* box : {m_raise, m_tilt})
        connect(box, &QDoubleSpinBox::valueChanged, this, &BrickFigurePanel::cutChanged);
    for (QDoubleSpinBox* box : {m_raise, m_tilt, m_forward, m_side, m_post, m_postWidth, m_studHoles, m_height, m_fit, m_grip, m_headWidth,
                                m_faceIn, m_faceOut})
        connect(box, &QDoubleSpinBox::valueChanged, this, &BrickFigurePanel::changed);
    connect(m_headSize, &QSpinBox::valueChanged, this, &BrickFigurePanel::changed);
    connect(m_faceDepth, &QSpinBox::valueChanged, this, &BrickFigurePanel::changed);
    connect(m_build, &QComboBox::currentIndexChanged, this, &BrickFigurePanel::changed);
    connect(m_headCut, &QComboBox::currentIndexChanged, this, [this] {
        showHeadCut();
        emit cutChanged();
        emit changed();
    });
    connect(m_preview, &QCheckBox::toggled, this, [this](bool on) {
        preferences().setValue(QStringLiteral("brickFigure/preview"), on);
        emit changed();
    });
    connect(paint, &QPushButton::clicked, this, &BrickFigurePanel::paintHeadRequested);
    showHeadCut();
    connect(m_headStyle, &QComboBox::currentIndexChanged, this, [this] {
        showHeadStyle();
        emit cutChanged();
        emit changed();
    });
    connect(m_facePick, &QComboBox::currentIndexChanged, this, [this] {
        setFaceState(m_faceStrokes, m_facePoints, 0);
        emit changed();
    });
    connect(m_faceAction, &QPushButton::clicked, this, [this] {
        if (facePainted())
            emit paintFaceRequested();
        else
            emit pickFaceRequested();
    });
    connect(m_hairPiece, &QCheckBox::toggled, this, [this] {
        setHairStrokes(m_hairStrokes);
        emit changed();
    });
    connect(m_hairBelow, &QCheckBox::toggled, this, &BrickFigurePanel::changed);
    connect(m_hairPaint, &QPushButton::clicked, this, &BrickFigurePanel::paintHairRequested);
    showHeadStyle();
    connect(apply, &QPushButton::clicked, this, [this] {
        remember();
        emit applyRequested();
    });
    connect(cancel, &QPushButton::clicked, this, &BrickFigurePanel::cancelRequested);
}

void BrickFigurePanel::start(const QString& title, double figureHeight)
{
    m_title->setText(title);
    const auto s = preferences();
    const QSignalBlocker e(m_height), f(m_headSize), g(m_build), h(m_fit), i(m_grip);
    const QSignalBlocker a(m_raise), b(m_tilt);
    m_raise->setValue(0.0);  // each figure's own cut
    m_tilt->setValue(0.0);
    const QSignalBlocker c(m_forward), d(m_headCut), sideBlock(m_side), postBlock(m_post), widthBlock(m_headWidth);
    m_forward->setValue(0.0);
    m_side->setValue(0.0);
    m_headWidth->setValue(0.0);
    setWidthPicking(0, 0);
    m_headCut->setCurrentIndex(0);
    showHeadCut();
    setMaskStrokes(0);
    (void)figureHeight;
    const double offered = brickfig::kStandardHeight;  // (the toys' own size the first time: slice 162)
    double height = s.value(QStringLiteral("brickFigure/height"), offered).toDouble();
    if (std::abs(height - 41.0) < 1e-6)
        height = brickfig::kStandardHeight;  // (the old standard size, before slice 182: the toys' size now)
    m_height->setValue(height);
    m_headSize->setValue(s.value(QStringLiteral("brickFigure/headSize"), 100).toInt());
    m_build->setCurrentIndex(s.value(QStringLiteral("brickFigure/onePiece"), false).toBool() ? 1 : 0);
    m_fit->setValue(s.value(QStringLiteral("brickFigure/fit"), 0.15).toDouble());
    m_grip->setValue(s.value(QStringLiteral("brickFigure/grip"), 3.0).toDouble());
    m_post->setValue(s.value(QStringLiteral("brickFigure/postHeight"), 5.8).toDouble());
    m_postWidth->setValue(s.value(QStringLiteral("brickFigure/postDiameter"), 4.9).toDouble());
    m_studHoles->setValue(s.value(QStringLiteral("brickFigure/studHole"), 5.0).toDouble());
    {
        const QSignalBlocker j(m_headStyle), k(m_facePick), l(m_faceIn), m(m_faceOut), n(m_faceDepth);
        m_headStyle->setCurrentIndex(std::clamp(s.value(QStringLiteral("brickFigure/headStyle"), 0).toInt(), 0, 2));
        m_facePick->setCurrentIndex(std::clamp(s.value(QStringLiteral("brickFigure/facePick"), 0).toInt(), 0, 1));
        // (slice 184: the face as it is, new keys: the old ones pressed it flat)
        m_faceDepth->setValue(s.value(QStringLiteral("brickFigure/faceDepth"), 100).toInt());
        m_faceIn->setValue(s.value(QStringLiteral("brickFigure/faceSetIn"), 0.0).toDouble());
        m_faceOut->setValue(s.value(QStringLiteral("brickFigure/faceMostOut"), 0.0).toDouble());
    }
    setFaceState(0, 0, 0);
    {
        const QSignalBlocker b(m_hairPiece);
        m_hairPiece->setChecked(s.value(QStringLiteral("brickFigure/hairPiece"), false).toBool());
        const QSignalBlocker c(m_hairBelow);
        m_hairBelow->setChecked(s.value(QStringLiteral("brickFigure/hairBelow"), false).toBool());
    }
    setHairStrokes(0);
    showHeadStyle();
    setStatus({}, false);
}

bool BrickFigurePanel::headByMask() const
{
    return headStyle() == brickfig::HeadStyle::Own && m_headCut->currentIndex() == 1;
}

bool BrickFigurePanel::longHair() const
{
    return headStyle() == brickfig::HeadStyle::Own && m_headCut->currentIndex() == 2;
}

brickfig::HeadStyle BrickFigurePanel::headStyle() const
{
    switch (m_headStyle->currentIndex()) {
    case 1: return brickfig::HeadStyle::BrickRound;
    case 2: return brickfig::HeadStyle::BrickFlat;
    default: return brickfig::HeadStyle::Own;
    }
}

bool BrickFigurePanel::facePainted() const
{
    return m_facePick->currentIndex() == 0;
}

void BrickFigurePanel::showHeadStyle()
{
    const bool own = headStyle() == brickfig::HeadStyle::Own;
    m_cutBox->setVisible(own);
    m_headBox->setVisible(own);
    m_faceBox->setVisible(!own);
    m_hairBox->setVisible(!own);
}

bool BrickFigurePanel::hairBelow() const
{
    return m_hairBelow->isChecked();
}

bool BrickFigurePanel::hairPiece() const
{
    return headStyle() != brickfig::HeadStyle::Own && m_hairPiece->isChecked();
}

void BrickFigurePanel::setHairStrokes(int strokes)
{
    m_hairStrokes = strokes;
    const bool on = m_hairPiece->isChecked();
    m_hairHint->setVisible(on);
    m_hairState->setVisible(on);
    m_hairPaint->setVisible(on);
    m_hairBelow->setVisible(on);
    m_hairState->setText(strokes > 0 ? tr("Painted (%n stroke(s)): the piece is made as \"Hair\", on the head.", nullptr, strokes)
                                     : tr("Nothing painted yet: click Paint the Hair."));
}

void BrickFigurePanel::setFaceState(int strokes, int points, int picking)
{
    m_faceStrokes = strokes;
    m_facePoints = points;
    m_facePicking = picking;
    if (facePainted()) {
        m_faceHint->setText(tr("Paint over the figure's face: its eyes, nose, mouth and chin, not its hair or ears."));
        m_faceAction->setText(tr("Paint the Face..."));
        m_faceAction->setToolTip(tr("Paint the mask over the face, then come back here"));
        m_faceState->setText(strokes > 0 ? tr("Painted (%n stroke(s)).", nullptr, strokes) : tr("Nothing painted yet: click Paint the Face."));
    } else {
        m_faceHint->setText(tr("Looking at the face straight on, click one eye, the other eye, then the chin."));
        m_faceAction->setText(picking ? tr("Stop Picking") : tr("Click Eyes and Chin"));
        m_faceAction->setToolTip(tr("Turns the view to the front; then click an eye, the other eye and the chin"));
        m_faceState->setText(picking == 1   ? tr("Click one eye.")
                             : picking == 2 ? tr("Now the other eye.")
                             : picking == 3 ? tr("Now the chin.")
                             : points == 3  ? tr("The face is chosen (1, 2 and 3 in the view).")
                                            : tr("Not chosen yet: click Click Eyes and Chin."));
    }
}

void BrickFigurePanel::setCentrePicking(bool picking)
{
    m_centreOn->setText(picking ? tr("Stop Picking") : tr("Centre on a Feature"));
}

void BrickFigurePanel::setSide(double side)
{
    m_side->setValue(std::clamp(side, m_side->minimum(), m_side->maximum()));
}

bool BrickFigurePanel::showPreview() const
{
    return m_preview->isChecked();
}

void BrickFigurePanel::showHeadCut()
{
    m_cutPlace->setVisible(!headByMask());
    m_maskPlace->setVisible(headByMask() || longHair());
    m_maskHint->setText(longHair() ? tr("Paint over the hair that hangs below the cut (the head above the cut is kept "
                                        "whatever's painted). Whatever's where the torso goes is cut away, squared "
                                        "off round it. A hollow scan? Make it solid first (Sculpt, Make Solid).")
                                   : tr("Paint over the whole head, down to where it should come off the neck. The "
                                        "cut goes flat through the paint's edge."));
    m_paint->setText(longHair() ? tr("Paint the Hair...") : tr("Paint the Head..."));
    setMaskStrokes(m_strokes);
    m_paint->setToolTip(longHair() ? tr("Paint the mask over the long hair below the cut, then come back here")
                                   : tr("Paint the mask over the head (the lasso works well from the front), then come "
                                        "back here"));
}

void BrickFigurePanel::setMaskStrokes(int strokes)
{
    m_strokes = strokes;
    m_maskState->setText(strokes > 0  ? tr("Painted (%n stroke(s)).", nullptr, strokes)
                         : longHair() ? tr("Nothing painted yet: click Paint the Hair (or just the cut, if it's short).")
                                      : tr("Nothing painted yet: click Paint the Head."));
}

void BrickFigurePanel::remember() const
{
    auto p = preferences();
    p.setValue(QStringLiteral("brickFigure/height"), m_height->value());
    p.setValue(QStringLiteral("brickFigure/headSize"), m_headSize->value());
    p.setValue(QStringLiteral("brickFigure/onePiece"), m_build->currentIndex() == 1);
    p.setValue(QStringLiteral("brickFigure/fit"), m_fit->value());
    p.setValue(QStringLiteral("brickFigure/grip"), m_grip->value());
    p.setValue(QStringLiteral("brickFigure/postHeight"), m_post->value());
    p.setValue(QStringLiteral("brickFigure/postDiameter"), m_postWidth->value());
    p.setValue(QStringLiteral("brickFigure/studHole"), m_studHoles->value());
    p.setValue(QStringLiteral("brickFigure/headStyle"), m_headStyle->currentIndex());
    p.setValue(QStringLiteral("brickFigure/facePick"), m_facePick->currentIndex());
    p.setValue(QStringLiteral("brickFigure/faceDepth"), m_faceDepth->value());
    p.setValue(QStringLiteral("brickFigure/faceSetIn"), m_faceIn->value());
    p.setValue(QStringLiteral("brickFigure/faceMostOut"), m_faceOut->value());
    p.setValue(QStringLiteral("brickFigure/hairPiece"), m_hairPiece->isChecked());
    p.setValue(QStringLiteral("brickFigure/hairBelow"), m_hairBelow->isChecked());
}

void BrickFigurePanel::setWidthPicking(int stage, int points)
{
    m_pickWidth->setText(stage == 0 ? tr("Pick Two Points") : tr("Stop Picking"));
    m_clearWidth->setEnabled(points == 2 && stage == 0);
    m_headWidth->setEnabled(points == 2);
    m_widthState->setText(stage == 1   ? tr("Click one side of the face (a temple or a cheek).")
                          : stage == 2 ? tr("Now the other side, level with it.")
                          : points == 2 ? tr("Sized across the face, by the two points (1 and 2 in the view).")
                                        : tr("Sized by its height."));
}

void BrickFigurePanel::setCut(double raise, double tilt)
{
    m_raise->setValue(raise);
    m_tilt->setValue(tilt);
}

brickfig::Settings BrickFigurePanel::settings() const
{
    brickfig::Settings s;
    s.height = m_height->value();
    s.headSize = m_headSize->value() / 100.0;
    s.build = m_build->currentIndex() == 1 ? brickfig::Build::OnePiece : brickfig::Build::Parts;
    s.fit = m_fit->value();
    s.grip = m_grip->value();
    s.raise = m_raise->value();
    s.tilt = m_tilt->value();
    s.headForward = m_forward->value();
    s.headSide = m_side->value();
    s.longHair = longHair();
    s.headWidth = m_headWidth->value();
    s.postHeight = m_post->value();
    s.postDiameter = m_postWidth->value();
    s.studHole = m_studHoles->value();
    s.headStyle = headStyle();
    s.faceDepth = m_faceDepth->value() / 100.0;
    s.faceInset = m_faceIn->value();
    s.faceStandOut = m_faceOut->value();
    return s;
}

void BrickFigurePanel::setStatus(const QString& text, bool problem)
{
    m_status->setText(text);
    m_status->setStyleSheet(problem ? QStringLiteral("color: #d04020;") : QString());
    m_status->setVisible(!text.isEmpty());
}

}  // namespace forge::app
