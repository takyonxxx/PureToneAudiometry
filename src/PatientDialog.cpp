#include "PatientDialog.h"

#include <QLineEdit>
#include <QDateEdit>
#include <QComboBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

PatientDialog::PatientDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Patient Information"));
    setModal(true);

    m_name = new QLineEdit(this);
    m_birth = new QDateEdit(this);
    m_birth->setCalendarPopup(true);
    m_birth->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    m_birth->setDateRange(QDate(1900, 1, 1), QDate::currentDate());
    m_birth->setDate(QDate(1990, 1, 1));

    m_gender = new QComboBox(this);
    m_gender->addItem(tr("Female"));
    m_gender->addItem(tr("Male"));
    m_gender->addItem(tr("Other"));

    m_notes = new QPlainTextEdit(this);
    m_notes->setMaximumHeight(90);

    auto* form = new QFormLayout;
    form->addRow(tr("Name:"), m_name);
    form->addRow(tr("Birth date:"), m_birth);
    form->addRow(tr("Gender:"), m_gender);
    form->addRow(tr("Notes:"), m_notes);

    auto* okBtn = new QPushButton(tr("OK"), this);
    auto* cancelBtn = new QPushButton(tr("Cancel"), this);
    okBtn->setDefault(true);
    connect(okBtn, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    buttons->addWidget(okBtn);
    buttons->addWidget(cancelBtn);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addLayout(buttons);

    resize(420, 300);
}

void PatientDialog::setInfo(const PatientInfo& info)
{
    m_name->setText(info.name);
    if (info.birthDate.isValid()) {
        m_birth->setDate(info.birthDate);
    }
    const int idx = m_gender->findText(info.gender);
    if (idx >= 0) {
        m_gender->setCurrentIndex(idx);
    }
    m_notes->setPlainText(info.notes);
}

PatientInfo PatientDialog::info() const
{
    PatientInfo out;
    out.name = m_name->text().trimmed();
    out.birthDate = m_birth->date();
    out.gender = m_gender->currentText();
    out.notes = m_notes->toPlainText();
    return out;
}
