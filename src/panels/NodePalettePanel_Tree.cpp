#include "stdafx.h"
#include "NodePalettePanel.h"
#include "../canvas/NodeGraphicsScene.h"
#include "../nodes/NodeFactory.h"
#include "../models/ProjectModel.h"
#include "../modules/ModuleDefinition.h"
#include "../styles/ThemeManager.h"
#include "../utils/HelpManager.h"
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtGui/QIcon>
#include <QtCore/QDebug>

void NodePalettePanel::refreshProjectModules()
{
    if (!m_nodeTree) return;
    const auto& theme = ThemeManager::instance()->currentTheme();

    QTreeWidgetItem* categoryItem = m_categoryItems.value("Project Modules", nullptr);

    if (!m_projectModel || m_projectModel->modules().isEmpty()) {
        if (categoryItem) {
            int idx = m_nodeTree->indexOfTopLevelItem(categoryItem);
            if (idx >= 0) {
                m_nodeTree->takeTopLevelItem(idx);
            }
            delete categoryItem;
            m_categoryItems.remove("Project Modules");
        }
        return;
    }

    if (!categoryItem) {
        categoryItem = new QTreeWidgetItem();
        categoryItem->setText(0, "Project Modules");
        categoryItem->setData(0, Qt::UserRole, "category");
        categoryItem->setFont(0, QFont("Segoe UI", 9, QFont::Bold));
        categoryItem->setForeground(0, theme.textPrimary);
        categoryItem->setExpanded(true);
        m_nodeTree->insertTopLevelItem(0, categoryItem);
        m_categoryItems["Project Modules"] = categoryItem;
    } else {
        while (categoryItem->childCount() > 0) {
            delete categoryItem->takeChild(0);
        }
    }

    for (ModuleDefinition* mod : m_projectModel->modules()) {
        if (!mod) continue;
        QTreeWidgetItem* nodeItem = new QTreeWidgetItem(categoryItem);
        nodeItem->setText(0, mod->moduleName());
        nodeItem->setData(0, Qt::UserRole, "node");
        nodeItem->setData(0, Qt::UserRole + 1, "Module:" + mod->moduleId());
        nodeItem->setIcon(0, QIcon(":/LogicElementsUI/resources/icons/node.svg"));
        nodeItem->setFont(0, QFont("Segoe UI", 9));
        nodeItem->setForeground(0, theme.textPrimary);
        nodeItem->setToolTip(0, QString("Project Module: %1 (%2 input ports, %3 output ports)\nDouble-click or drag onto canvas.\nRight-click to edit, delete, or save to 'My Modules'.")
            .arg(mod->moduleName())
            .arg(mod->inputPins().size())
            .arg(mod->outputPins().size()));
    }

    filterNodes(m_searchEdit ? m_searchEdit->text() : QString());
}

void NodePalettePanel::addCategory(const QString& category)
{
    if (m_categoryItems.contains(category)) return;

    const auto& theme = ThemeManager::instance()->currentTheme();
    QTreeWidgetItem* categoryItem = new QTreeWidgetItem(m_nodeTree);
    categoryItem->setText(0, category);
    categoryItem->setData(0, Qt::UserRole, "category");
    categoryItem->setData(0, Qt::UserRole + 1, category);
    
    // Set category styling using uniform theme colors
    categoryItem->setFont(0, QFont("Segoe UI", 9, QFont::Bold));
    categoryItem->setForeground(0, theme.textPrimary);
    
    m_categoryItems[category] = categoryItem;
}

void NodePalettePanel::addNodeType(const QString& typeId, const QString& category)
{
    QTreeWidgetItem* categoryItem = m_categoryItems.value(category);
    if (!categoryItem) {
        addCategory(category);
        categoryItem = m_categoryItems.value(category);
    }
    if (!categoryItem) return;
    
    NodeInfo info = m_factory->getNodeInfo(typeId);
    const auto& theme = ThemeManager::instance()->currentTheme();
    
    QTreeWidgetItem* nodeItem = new QTreeWidgetItem(categoryItem);
    nodeItem->setText(0, info.name);
    nodeItem->setData(0, Qt::UserRole, "node");
    nodeItem->setData(0, Qt::UserRole + 1, typeId);
    
    // Set node icon and styling
    nodeItem->setIcon(0, QIcon(":/LogicElementsUI/resources/icons/node.svg"));
    nodeItem->setFont(0, QFont("Segoe UI", 9));
    nodeItem->setForeground(0, theme.textSecondary);
    
    // Add rich tooltip with description, pin specs, parameters, and documentation shortcut
    nodeItem->setToolTip(0, HelpManager::generateRichTooltip(typeId));
}

void NodePalettePanel::updateFilterButtons()
{
    if (m_boardProfile.name().isEmpty()) return;

    BoardFeatures feat = m_boardProfile.features();
    if (m_btnFilterDsp) {
        m_btnFilterDsp->blockSignals(true);
        m_btnFilterDsp->setChecked(feat.dsp);
        m_btnFilterDsp->blockSignals(false);
    }
    if (m_btnFilterProtection) {
        m_btnFilterProtection->blockSignals(true);
        m_btnFilterProtection->setChecked(feat.protection);
        m_btnFilterProtection->blockSignals(false);
    }
    if (m_btnFilterAnalog) {
        m_btnFilterAnalog->blockSignals(true);
        m_btnFilterAnalog->setChecked(feat.analog && m_boardProfile.limits().analogInputs > 0);
        m_btnFilterAnalog->blockSignals(false);
    }
    if (m_btnFilterComplex) {
        m_btnFilterComplex->blockSignals(true);
        m_btnFilterComplex->setChecked(feat.complex);
        m_btnFilterComplex->blockSignals(false);
    }
}

void NodePalettePanel::onFilterToggled()
{
    filterNodes(m_searchEdit ? m_searchEdit->text() : QString());
}

bool NodePalettePanel::isNodeAllowedByGuardFilters(const QString& typeId, const QString& category) const
{
    // PortInput and PortOutput boundary elements are only usable when editing a module
    bool isModuleContext = (m_scene && m_scene->isInModuleEditMode());
    bool isPort = NodeFactory::isPortNodeType(typeId) || (category.compare("Module Ports", Qt::CaseInsensitive) == 0);
    if (isPort && !isModuleContext) {
        return false;
    }

    // Custom nodes defined by board profiles are explicitly configured for this board and must always be visible
    if (m_factory && m_factory->isCustomNodeType(typeId)) {
        return true;
    }

    QString uType = typeId.toUpper();
    QString uCat = category.toUpper();

    // 1. DSP Filter check (LE_ENABLE_DSP)
    bool isDsp = (uCat.contains("DSP") || uType.contains("FILTER") || uType == "LPF" || uType == "BIQUAD" ||
                  uType == "MOVING_AVG" || uType == "RATE_LIMITER" || uType == "DEADBAND" ||
                  uType == "WASHOUT" || uType == "PEAK_DETECTOR" || uType == "RMS" ||
                  uType == "MEDIAN" || uType == "MEDIAN_FILTER" || uType == "DERIVATIVE" ||
                  uType == "ZERO_CROSSING" || uType == "PID");
    if (isDsp && m_btnFilterDsp && !m_btnFilterDsp->isChecked()) {
        return false;
    }

    // 2. Protection Filter check (LE_ENABLE_PROTECTION)
    bool isProtection = (uCat.contains("PROTECTION") || uType == "OVERCURRENT" ||
                         uType == "OVERCURRENT_51" || uType == "PHASOR_1P" || uType == "PHASOR_3P" ||
                         uType == "FREQ_EST" || uType == "SYM_COMP" || uType == "DIFF_87" ||
                         uType == "DIST_21" || uType == "PHASE_COMP");
    if (isProtection && m_btnFilterProtection && !m_btnFilterProtection->isChecked()) {
        return false;
    }

    // 3. Analog Filter check (LE_ENABLE_ANALOG)
    bool isAnalog = (uType == "ANALOGINPUT" || uType == "AIN" || uType == "ANALOGOUTPUT" ||
                     uType == "AOUT" || uType == "FLOATTAG" || uType == "FLOATREGISTER");
    if (isAnalog && m_btnFilterAnalog && !m_btnFilterAnalog->isChecked()) {
        return false;
    }

    // 4. Complex Math & Phasors check (LE_ENABLE_COMPLEX)
    bool isComplex = (uCat.contains("COMPLEX") || uType.startsWith("CADD") || uType.startsWith("CSUB") ||
                      uType.startsWith("CMUL") || uType.startsWith("CDIV") || uType.contains("POLAR") ||
                      uType.contains("RECT") || uType == "PHASOR_SHIFT" || uType == "COMPLEXREGISTER" ||
                      uType == "COMPLEXTAG");
    if (isComplex && m_btnFilterComplex && !m_btnFilterComplex->isChecked()) {
        return false;
    }

    return true;
}

void NodePalettePanel::filterNodes(const QString& filter)
{
    QString lowerFilter = filter.trimmed().toLower();
    
    for (int i = 0; i < m_nodeTree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* categoryItem = m_nodeTree->topLevelItem(i);
        QString categoryName = categoryItem->text(0);
        bool anyChildVisible = false;
        
        // Check child nodes
        for (int j = 0; j < categoryItem->childCount(); ++j) {
            QTreeWidgetItem* nodeItem = categoryItem->child(j);
            QString nodeName = nodeItem->text(0).toLower();
            QString nodeType = nodeItem->data(0, Qt::UserRole + 1).toString();
            
            // First check board guard filters
            bool guardAllowed = isNodeAllowedByGuardFilters(nodeType, categoryName);
            
            // Then check text search
            bool textMatches = lowerFilter.isEmpty() ||
                               nodeName.contains(lowerFilter) ||
                               nodeType.toLower().contains(lowerFilter) ||
                               categoryName.toLower().contains(lowerFilter);
            
            bool nodeVisible = guardAllowed && textMatches;
            nodeItem->setHidden(!nodeVisible);
            
            if (nodeVisible) {
                anyChildVisible = true;
            }
        }
        
        categoryItem->setHidden(!anyChildVisible);
    }
}

void NodePalettePanel::onSearchTextChanged(const QString& text)
{
    filterNodes(text);
}

void NodePalettePanel::onItemDoubleClicked(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column)
    
    if (!item) return;
    
    QString itemType = item->data(0, Qt::UserRole).toString();
    if (itemType == "node") {
        QString nodeType = item->data(0, Qt::UserRole + 1).toString();
        
        bool isModuleContext = (m_scene && m_scene->isInModuleEditMode());
        if (!isModuleContext && NodeFactory::isPortNodeType(nodeType)) {
            return;
        }

        // Emit signal to create node at center of scene
        QPointF position(0, 0);
        if (m_scene) {
            QRectF sceneRect = m_scene->sceneRect();
            position = sceneRect.center();
        }
        
        emit nodeRequested(nodeType, position);
    }
}

void NodePalettePanel::onItemClicked(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column)
    
    if (!item) return;
    
    QString itemType = item->data(0, Qt::UserRole).toString();
    if (itemType == "node") {
        QString nodeType = item->data(0, Qt::UserRole + 1).toString();
        NodeInfo info = m_factory->getNodeInfo(nodeType);
        
        // Update status bar or show info
        qDebug() << "Selected node:" << info.name << "-" << info.description;
    }
}
