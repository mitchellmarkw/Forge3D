// SPDX-License-Identifier: GPL-3.0-or-later
#include "MegaFigureDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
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
                                "on a ball, the torso, a T connector and waist, lower legs pegged into the thighs at the knee "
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

    // The joints, in groups, two columns.
    using S = megafig::Settings;
    struct Field {
        QString label, tip;
        double S::*member;
        double lo, hi;
    };
    struct Group {
        QString title;
        std::vector<Field> fields;
    };
    const std::vector<Group> groups{
        {tr("Neck (head on the torso)"),
         {{tr("Ball:"), tr("The ball on the torso's neck"), &S::neckBall, 2.0, 6.0},
          {tr("Socket in the head:"), tr("A little more than the ball"), &S::neckSocket, 2.0, 7.0},
          {tr("Socket opening:"), tr("Less than the ball, so it snaps on and stays (more: easier on, looser)"), &S::neckMouth, 1.5, 6.0}}},
        {tr("Hips (T connector)"),
         {{tr("Balls:"), tr("The T connector's two balls"), &S::hipBall, 2.0, 6.0},
          {tr("Sockets in the thighs:"), tr("A little more than the balls"), &S::hipSocket, 2.0, 7.0},
          {tr("Socket openings:"), tr("Less than the balls, so they snap in"), &S::hipMouth, 1.5, 6.0},
          {tr("Balls across their outsides:"), tr("From the outside of one ball to the outside of the other"), &S::hipSpan, 5.0, 20.0},
          {tr("Bar between the balls:"), tr("The bar's diameter"), &S::hipAxle, 1.0, 6.0},
          {tr("Length, balls to peg tip:"), tr("The whole T connector, from the bottom of the balls to the tip of its peg"), &S::tLength, 10.0, 25.0}}},
        {tr("Waist peg (T connector into the torso)"),
         {{tr("Peg:"), tr("The T connector's peg up through the waist into the torso"), &S::waistPeg, 1.5, 4.5},
          {tr("Collar:"), tr("The ring round the peg that clicks into a groove in the torso"), &S::waistCollar, 1.5, 5.5},
          {tr("Collar from the tip:"), tr("From the peg's tip to the top of the collar"), &S::waistCollarFromTip, 0.0, 6.0},
          {tr("Hole in the torso:"), tr("The hole the peg goes in (the collar's groove is made in it)"), &S::waistHole, 1.5, 5.0}}},
        {tr("Arm connectors' pegs"),
         {{tr("Pegs:"), tr("The connectors' pegs (the hands' and knees' too)"), &S::pin, 1.0, 3.0},
          {tr("Their holes:"), tr("The holes those pegs go in (each with a groove for its collar)"), &S::pinHole, 1.0, 3.5},
          {tr("Torso peg's length:"), tr("The connector's peg out of its edge, into the torso (and the upper arm at the elbow)"), &S::torsoPegLength, 2.0, 7.0},
          {tr("Torso peg's collar:"), tr("Its collar's diameter"), &S::torsoPegCollar, 1.0, 4.0},
          {tr("Torso peg's collar from the tip:"), tr("From the peg's tip to the collar"), &S::torsoPegCollarFromTip, 0.0, 6.0},
          {tr("Arm peg's length:"), tr("The connector's peg out of its flat face, into the arm (the hands' and knees' are the same)"), &S::armPegLength, 1.5, 5.0},
          {tr("Arm peg's collar:"), tr("Its collar's diameter"), &S::armPegCollar, 1.0, 4.0},
          {tr("Arm peg's collar from the tip:"), tr("From the peg's tip to the collar (0: at the tip)"), &S::armPegCollarFromTip, 0.0, 4.0}}},
        {tr("Hands, back and feet"),
         {{tr("Hand grip and back hole:"), tr("The hands' grip and the hole in the back for accessories, for a brick bar or peg (0: none)"), &S::grip, 0.0, 4.0},
          {tr("Stud hole under each foot:"), tr("The hole under each foot for a brick stud (0: none)"), &S::studHole, 0.0, 6.0},
          {tr("Extra fit for your printer:"), tr("More room in every hole and socket, if your printer makes them tight (Mega's sizes already have their own play)"), &S::fit, 0.0, 0.5}}},
    };
    auto* grid = new QGridLayout;
    for (std::size_t g = 0; g < groups.size(); ++g) {
        auto* box = new QGroupBox(groups[g].title);
        auto* form = new QFormLayout(box);
        for (const Field& fd : groups[g].fields) {
            QDoubleSpinBox* sp = spin(fd.lo, fd.hi, start.*(fd.member), 2, 0.05, fd.tip);
            if (fd.member == &S::grip || fd.member == &S::studHole)
                sp->setSpecialValueText(tr("None"));
            form->addRow(fd.label, sp);
            m_joints.push_back({sp, fd.member});
        }
        // (balanced so the dialog stays short: the hips and the waist peg down the left, the arm pegs and the neck
        // down the right, the hands, back and feet across the bottom)
        static constexpr int kRow[] = {1, 0, 1, 0, 2}, kColumn[] = {1, 0, 0, 1, 0};
        grid->addWidget(box, kRow[g], kColumn[g], 1, g == 4 ? 2 : 1);
    }
    grid->setRowStretch(3, 1);
    layout->addLayout(grid);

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
    for (const auto& [box, member] : m_joints)
        box->setValue(d.*member);
}

megafig::Settings MegaFigureDialog::settings() const
{
    megafig::Settings s;
    s.build = m_build->currentIndex() == 0 ? megafig::Build::Heroic : megafig::Build::Realistic;
    s.height = m_height->value();
    for (const auto& [box, member] : m_joints)
        s.*member = box->value();
    return s;
}

}  // namespace forge::app
