// SPDX-License-Identifier: GPL-3.0-or-later
#include "LDrawImportDialog.h"

#include "forge/core/LDraw.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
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
    holder->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    return holder;
}

QLabel* wrapped(const QString& text)
{
    auto* l = new QLabel(text);
    l->setWordWrap(true);
    return l;
}

}  // namespace

LDrawImportDialog::LDrawImportDialog(const QStringList& files, const QString& library, bool perPart, bool objLdu,
                                     bool objYUp, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Import from LDraw"));
    setMinimumWidth(520);
    bool anyModel = false, anyObj = false;
    QStringList names;
    for (const QString& f : files) {
        const QString ext = QFileInfo(f).suffix().toLower();
        (ext == QLatin1String("obj") ? anyObj : anyModel) = true;
        names << QFileInfo(f).fileName();
    }
    m_needsLibrary = anyModel;
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(wrapped(tr("<b>%1</b><br>LDraw models (from LeoCAD, BrickLink Studio, LDCad, MLCad...) measure in "
                                 "LDraw units, where studs are 20 units apart: they come in at real brick size, a stud "
                                 "8 mm from the next and a brick 9.6 mm tall (1 unit = 0.4 mm), standing up the right "
                                 "way.").arg(names.join(QStringLiteral(", ")).toHtmlEscaped())));

    if (anyModel) {
        auto* box = new QGroupBox(tr("LDraw parts library"));
        auto* col = new QVBoxLayout(box);
        col->addWidget(wrapped(tr("An LDraw model names its parts rather than holding their shapes; the shapes come "
                                  "from the LDraw parts library: a folder (ldraw.org's complete.zip, unzipped), the zip "
                                  "itself, or LeoCAD's library.bin (in LeoCAD's folder).")));
        auto* row = new QHBoxLayout;
        auto* libLabel = new QLabel(tr("Library:"));
        row->addWidget(libLabel);
        m_library = new QLineEdit(library);
        m_library->setPlaceholderText(tr("Choose the LDraw folder, complete.zip or LeoCAD's library.bin"));
        m_library->setToolTip(tr("The LDraw parts library: a folder with parts and p folders in it, ldraw.org's "
                                 "complete.zip, or LeoCAD's library.bin"));
        row->addWidget(m_library, 1);
        auto* folder = new QPushButton(tr("Folder..."));
        folder->setToolTip(tr("Choose the LDraw library's folder"));
        row->addWidget(folder);
        auto* file = new QPushButton(tr("Zip / library.bin..."));
        file->setToolTip(tr("Choose ldraw.org's complete.zip or LeoCAD's library.bin"));
        row->addWidget(file);
        col->addLayout(row);
        m_libraryState = wrapped({});
        col->addWidget(m_libraryState);
        layout->addWidget(box);
        connect(folder, &QPushButton::clicked, this, [this] {
            const QString d = QFileDialog::getExistingDirectory(this, tr("The LDraw library's folder"), m_library->text());
            if (!d.isEmpty())
                m_library->setText(QDir::toNativeSeparators(d));
        });
        connect(file, &QPushButton::clicked, this, [this] {
            const QString f = QFileDialog::getOpenFileName(this, tr("The LDraw library"), m_library->text(),
                                                           tr("LDraw library (*.zip *.bin);;All files (*)"));
            if (!f.isEmpty())
                m_library->setText(QDir::toNativeSeparators(f));
        });
        connect(m_library, &QLineEdit::textChanged, this, &LDrawImportDialog::checkLibrary);

        m_make = new QComboBox;
        m_make->addItem(tr("Each part its own shape, in its colour"));
        m_make->addItem(tr("The whole model as one shape"));
        m_make->setCurrentIndex(perPart ? 0 : 1);
        m_make->setToolTip(tr("Each part: every brick a shape of its own you can move, hide or recolour. One shape: "
                              "the model as a single mesh to print"));
        layout->addWidget(labelled(tr("Make:"), m_make));
    }
    if (anyObj) {
        auto* box = new QGroupBox(tr("OBJ exported from LeoCAD"));
        auto* col = new QVBoxLayout(box);
        m_objUnits = new QComboBox;
        m_objUnits->addItem(tr("LDraw units (x0.4: a 2 x 4 brick 80 units long)"));
        m_objUnits->addItem(tr("Millimetres (as they are)"));
        m_objUnits->setCurrentIndex(objLdu ? 0 : 1);
        col->addWidget(labelled(tr("Units in the OBJ:"), m_objUnits));
        m_objUp = new QComboBox;
        m_objUp->addItem(tr("Z up (as LeoCAD's view)"));
        m_objUp->addItem(tr("Y up (as many OBJ files)"));
        m_objUp->setCurrentIndex(objYUp ? 1 : 0);
        m_objUp->setToolTip(tr("If the model comes in lying on its back, import it again the other way"));
        col->addWidget(labelled(tr("Up in the OBJ:"), m_objUp));
        layout->addWidget(box);
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Import"));
    m_okButton = buttons->button(QDialogButtonBox::Ok);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    checkLibrary();
}

void LDrawImportDialog::checkLibrary()
{
    if (!m_needsLibrary)
        return;
    const QString path = m_library->text().trimmed();
    const bool ok = !path.isEmpty() && ldraw::isLibrary(std::filesystem::path(path.toStdWString()));
    m_libraryState->setText(ok ? tr("Found: the parts will be taken from here.")
                               : tr("<span style='color:#b04000'>Not an LDraw parts library yet.</span> Get it from "
                                    "ldraw.org (Parts → complete.zip), or use LeoCAD's library.bin."));
    m_okButton->setEnabled(ok);
}

QString LDrawImportDialog::library() const
{
    return m_library ? m_library->text().trimmed() : QString();
}

bool LDrawImportDialog::perPart() const
{
    return !m_make || m_make->currentIndex() == 0;
}

bool LDrawImportDialog::objInLdu() const
{
    return !m_objUnits || m_objUnits->currentIndex() == 0;
}

bool LDrawImportDialog::objYUp() const
{
    return m_objUp && m_objUp->currentIndex() == 1;
}

}  // namespace forge::app
