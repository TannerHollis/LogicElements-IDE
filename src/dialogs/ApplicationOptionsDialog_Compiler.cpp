#include "stdafx.h"
#include "ApplicationOptionsDialog.h"
#include "../compiler/CompilerLibrary.h"
#include "../widgets/Messages.h"
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

QWidget* ApplicationOptionsDialog::createCompilerTab()
{
    auto* tab = new QWidget(this);
    auto* page = new QVBoxLayout(tab);
    page->setContentsMargins(14, 14, 14, 14);
    auto* group = new QGroupBox("Compiler", tab);
    page->addWidget(group);
    page->addStretch();
    auto* layout = new QVBoxLayout(group);
    layout->setContentsMargins(12, 16, 12, 12);
    layout->setSpacing(8);

    auto* about = new QLabel(QString("Makes the program for the board. To use a newer one without a new IDE, choose its %1.").arg(CompilerLibrary::fileName()), group);
    about->setWordWrap(true);
    layout->addWidget(about);

    auto* row = new QHBoxLayout();
    row->setSpacing(6);
    m_compilerEdit = new QLineEdit(group);
    m_compilerEdit->setPlaceholderText("The one that comes with the IDE");
    connect(m_compilerEdit, &QLineEdit::editingFinished, this, &ApplicationOptionsDialog::showCompiler);
    row->addWidget(m_compilerEdit, 1);
    auto* browse = new QPushButton("Browse...", group);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString file = QFileDialog::getOpenFileName(this, "Choose the Compiler", QFileInfo(m_compilerEdit->text()).path(),
                                                          QString("Compiler (%1);;All files (*)").arg("*." + QFileInfo(CompilerLibrary::fileName()).suffix()));
        if (file.isEmpty()) return;
        m_compilerEdit->setText(QDir::toNativeSeparators(file));
        showCompiler();
    });
    row->addWidget(browse);
    auto* reset = new QPushButton("Default", group);
    reset->setToolTip("Use the one that comes with the IDE");
    connect(reset, &QPushButton::clicked, this, [this] {
        m_compilerEdit->clear();
        showCompiler();
    });
    row->addWidget(reset);
    layout->addLayout(row);

    m_compilerStatus = new QLabel(group);
    m_compilerStatus->setWordWrap(true);
    layout->addWidget(m_compilerStatus);
    return tab;
}

/** The version of the compiler in the field, or why it can't be used */
void ApplicationOptionsDialog::showCompiler()
{
    const QString chosen = QDir::fromNativeSeparators(m_compilerEdit->text().trimmed());
    try {
        m_compilerStatus->setText(CompilerLibrary(chosen.isEmpty() ? CompilerLibrary::defaultPlace() : chosen).description());
        setRole(m_compilerStatus, "muted small");
    } catch (const CompilerProblem& problem) {
        m_compilerStatus->setText(problem.text());
        setRole(m_compilerStatus, "problem");
    }
}
