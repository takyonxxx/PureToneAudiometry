#pragma once

#include <QDialog>
#include <QDate>
#include <QString>

class QLineEdit;
class QDateEdit;
class QComboBox;
class QPlainTextEdit;

struct PatientInfo {
    QString name;
    QDate birthDate;
    QString gender;
    QString notes;
};

class PatientDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PatientDialog(QWidget* parent = nullptr);

    void setInfo(const PatientInfo& info);
    PatientInfo info() const;

private:
    QLineEdit* m_name = nullptr;
    QDateEdit* m_birth = nullptr;
    QComboBox* m_gender = nullptr;
    QPlainTextEdit* m_notes = nullptr;
};
