#pragma once

#include "model/imports/codexcatalog.h"
#include "model/imports/importqueue.h"

#include <QDialog>

class QComboBox;
class QLineEdit;
class QSpinBox;
class QLabel;
class QPushButton;

class CodexDialog final : public QDialog
{
public:
    /*! Offers local CLI choices and an optional image connection test. */
    CodexDialog(const QString &folder, bool test, QWidget *parent);

private:
    /*! Reads the current draft without changing the stored settings. */
    CodexSettings draft() const;

    /*! Tests the selected model on two synthetic panels. */
    void probe();

    QLineEdit *m_path;
    QComboBox *m_model;
    QComboBox *m_effort;
    QSpinBox *m_timeout;
    QSpinBox *m_reviewers;
    QLabel *m_status;
    QPushButton *m_test;
    CodexCatalog m_catalog;
    ImportQueue m_probe;
};
