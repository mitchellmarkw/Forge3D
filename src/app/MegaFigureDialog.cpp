// SPDX-License-Identifier: GPL-3.0-or-later
#include "MegaFigureDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace forge::app {

namespace {

// A label with its combobox right under it (the label resting on top of the box).
QWidget* labelled(const QString& text, QComboBox* box)
{
    auto* holder = new QWidget;
    auto* column = new QVBoxLayout(holder);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(new QLabel(text));
    column->addWidget(box);
    return holder;
}

QDoubleSpinBox* spin(double lo, double hi, double value, int decimals, double step, const QString& tip)
{
    auto* s = new QDoubleSpinBox;
    s->setRange(lo, hi);
    s->setDecimals(decimals);
    s->setSingleStep(step);
    s->setSuffix(QStringLiteral(" mm"));
    s->setValue(value);
    s->setToolTip(tip);
    return s;
}

}  // namespace

MegaFigureDialog::MegaFigureDialog(const megafig::Settings& start, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Mega-Style Figure"));
    auto* layout = new QVBoxLayout(this);
    auto* intro = new QLabel(tr("A blank figure to sculpt on, in separate pieces that take Mega Construx's joints: a head "
                                "on a ball, the torso, a T connector and waist, thighs and lower legs pegged at the knee "
                                "(a stud hole under each foot), and arms of an upper arm, a lower arm, a hand and two "
                                "connectors each. It's made standing on the plate, put together."));
    intro->setWordWrap(true);
    layout->addWidget(intro);

    m_build = new QComboBox;
    m_build->addItem(tr("Heroic (muscular)"));
    m_build->addItem(tr("Realistic"));
    m_build->setCurrentIndex(start.build == megafig::Build::Heroic ? 0 : 1);
    m_build->setToolTip(tr("Heroic: big chest, arms and legs, like the Masters of the Universe figures. Realistic: "
                           "trimmer, like the Halo and Call of Duty figures."));
    layout->addWidget(labelled(tr("Build:"), m_build));
    m_buildNote = new QLabel;
    m_buildNote->setWordWrap(true);
    layout->addWidget(m_buildNote);

    auto* sizeForm = new QFormLayout;
    m_height = spin(megafig::kLeastHeight, megafig::kMostHeight, start.height, 1, 1.0,
                    tr("From the soles to the top of the head. Mega's figures are 50 mm; the joints stay their "
                       "sizes at any height"));
    sizeForm->addRow(tr("Height:"), m_height);
    layout->addLayout(sizeForm);

    auto* joints = new QGroupBox(tr("Joints (Mega Construx's sizes)"));
    auto* form = new QFormLayout(joints);
    m_ball = spin(2.0, 6.0, start.ball, 2, 0.05, tr("The balls the head and the thighs snap onto"));
    form->addRow(tr("Neck and hip balls:"), m_ball);
    m_socket = spin(2.0, 7.0, start.socket, 2, 0.05, tr("The sockets in the head and the thighs (a little more than the ball)"));
    form->addRow(tr("Their sockets:"), m_socket);
    m_mouth = spin(1.5, 6.0, start.socketMouth, 2, 0.05,
                   tr("The sockets' openings: less than the ball, so it snaps in and stays (more: easier on, looser)"));
    form->addRow(tr("Socket openings:"), m_mouth);
    m_waistPeg = spin(1.5, 4.0, start.waistPeg, 2, 0.05, tr("The T connector's peg, up through the waist into the torso"));
    form->addRow(tr("Waist peg:"), m_waistPeg);
    m_waistRib = spin(1.5, 4.6, start.waistRib, 2, 0.05, tr("The rib round the waist peg that holds it in the torso"));
    form->addRow(tr("Waist peg's rib:"), m_waistRib);
    m_waistHole = spin(1.5, 4.5, start.waistHole, 2, 0.05, tr("The hole in the torso's bottom for the waist peg"));
    form->addRow(tr("Waist peg's hole:"), m_waistHole);
    m_pin = spin(1.0, 3.0, start.pin, 2, 0.05,
                 tr("The pegs on the shoulder and elbow connectors, the hands and the knees"));
    form->addRow(tr("Arm, hand and knee pegs:"), m_pin);
    m_pinRib = spin(1.0, 3.5, start.pinRib, 2, 0.05, tr("The rib round each of those pegs that holds it"));
    form->addRow(tr("Their ribs:"), m_pinRib);
    m_pinHole = spin(1.0, 3.5, start.pinHole, 2, 0.05, tr("The holes those pegs go in"));
    form->addRow(tr("Their holes:"), m_pinHole);
    m_grip = spin(0.0, 4.0, start.grip, 2, 0.05,
                  tr("The hands' grip and the hole in the back for accessories, for a brick bar (0: none)"));
    m_grip->setSpecialValueText(tr("None"));
    form->addRow(tr("Hand grip and back hole:"), m_grip);
    m_stud = spin(0.0, 6.0, start.studHole, 2, 0.05, tr("The hole under each foot for a brick stud (0: none)"));
    m_stud->setSpecialValueText(tr("None"));
    form->addRow(tr("Stud hole under each foot:"), m_stud);
    m_fit = spin(0.0, 0.5, start.fit, 2, 0.05,
                 tr("More room in every hole and socket, if your printer makes them tight (Mega's sizes "
                    "already have their own play)"));
    form->addRow(tr("Extra fit for your printer:"), m_fit);
    layout->addWidget(joints);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Make Figure"));
    auto* defaults = buttons->addButton(tr("Mega's Sizes"), QDialogButtonBox::ResetRole);
    defaults->setToolTip(tr("Set the joints back to Mega Construx's sizes"));
    connect(defaults, &QPushButton::clicked, this, &MegaFigureDialog::setDefaults);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    connect(m_build, &QComboBox::currentIndexChanged, this, &MegaFigureDialog::showBuild);
    showBuild();
}

void MegaFigureDialog::showBuild()
{
    m_buildNote->setText(m_build->currentIndex() == 0
                             ? tr("A broad chest with pecs and abs, big arms and legs, a square jaw and heavy boots.")
                             : tr("A trimmer, straighter body, arms and legs, a rounder head and plainer boots: "
                                  "ready to sculpt armour or gear on."));
}

void MegaFigureDialog::setDefaults()
{
    const megafig::Settings d;
    m_ball->setValue(d.ball);
    m_socket->setValue(d.socket);
    m_mouth->setValue(d.socketMouth);
    m_waistPeg->setValue(d.waistPeg);
    m_waistRib->setValue(d.waistRib);
    m_waistHole->setValue(d.waistHole);
    m_pin->setValue(d.pin);
    m_pinRib->setValue(d.pinRib);
    m_pinHole->setValue(d.pinHole);
    m_grip->setValue(d.grip);
    m_stud->setValue(d.studHole);
    m_fit->setValue(d.fit);
}

megafig::Settings MegaFigureDialog::settings() const
{
    megafig::Settings s;
    s.build = m_build->currentIndex() == 0 ? megafig::Build::Heroic : megafig::Build::Realistic;
    s.height = m_height->value();
    s.ball = m_ball->value();
    s.socket = m_socket->value();
    s.socketMouth = m_mouth->value();
    s.waistPeg = m_waistPeg->value();
    s.waistRib = m_waistRib->value();
    s.waistHole = m_waistHole->value();
    s.pin = m_pin->value();
    s.pinRib = m_pinRib->value();
    s.pinHole = m_pinHole->value();
    s.grip = m_grip->value();
    s.studHole = m_stud->value();
    s.fit = m_fit->value();
    return s;
}

}  // namespace forge::app
