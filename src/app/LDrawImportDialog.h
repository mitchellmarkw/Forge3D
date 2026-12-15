// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;

namespace forge::app {

// Import from LDraw (slice 190): where the LDraw parts library is, whether each brick is its own
// shape, and (for a LeoCAD OBJ export) its units and which way is up.
class LDrawImportDialog : public QDialog {
    Q_OBJECT
public:
    LDrawImportDialog(const QStringList& files, const QString& library, bool perPart, bool objLdu, bool objYUp,
                      QWidget* parent = nullptr);

    QString library() const;
    bool perPart() const;
    bool objInLdu() const;  // (else millimetres)
    bool objYUp() const;    // (else Z up)

private:
    void checkLibrary();

    bool m_needsLibrary = false;
    QLineEdit* m_library = nullptr;
    QLabel* m_libraryState = nullptr;
    QComboBox* m_make = nullptr;
    QComboBox* m_objUnits = nullptr;
    QComboBox* m_objUp = nullptr;
    QWidget* m_okButton = nullptr;
};

}  // namespace forge::app
