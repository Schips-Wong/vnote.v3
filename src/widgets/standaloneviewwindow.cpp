#include "standaloneviewwindow.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QSplitter>

#include "outlineprovider.h"
#include "outlineviewer.h"
#include "viewwindow.h"
#include <buffer/buffer.h>
#include <core/configmgr.h>
#include <core/events.h>
#include <core/fileopenparameters.h>
#include <core/notebookmgr.h>
#include <core/vnotex.h>
#include <core/widgetconfig.h>
#include <notebook/node.h>

using namespace vnotex;

StandaloneViewWindow::StandaloneViewWindow(ViewWindow *p_win, QWidget *p_parent)
    : QWidget(p_parent, Qt::Window) {
  Q_ASSERT(p_win);

  setAttribute(Qt::WA_DeleteOnClose);

  m_viewWindow = p_win;
  m_viewWindow->setParent(this);

  init();
}

StandaloneViewWindow::StandaloneViewWindow(Buffer *p_buffer, ViewWindow *p_source,
                                           QWidget *p_parent)
    : QWidget(p_parent, Qt::Window) {
  Q_ASSERT(p_buffer);

  setAttribute(Qt::WA_DeleteOnClose);

  auto paras = QSharedPointer<FileOpenParameters>::create();
  // Do not save this window into the main window's session.
  paras->m_sessionEnabled = false;

  if (p_source) {
    const auto mode = p_source->getMode();
    if (mode != ViewWindowMode::Invalid) {
      paras->m_mode = mode;
      paras->m_forceMode = true;
    }
    paras->m_lineNumber = p_source->getCurrentLineNumber();
  }

  m_viewWindow = p_buffer->createViewWindow(paras, this);

  init();
}

void StandaloneViewWindow::init() {
  setupUI();

  // The ViewWindow may be hidden when taken out of its ViewSplit or reparented to the splitter.
  m_viewWindow->show();

  setupSignals();

  updateWindowTitle();

  resize(900, 700);
}

StandaloneViewWindow::~StandaloneViewWindow() {
  if (m_viewWindow && !m_closing) {
    // The window is destroyed without a proper close, such as the application is quitting.
    m_viewWindow->aboutToClose(true);
  }
}

void StandaloneViewWindow::setupUI() {
  auto layout = new QHBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);

  auto splitter = new QSplitter(Qt::Horizontal, this);
  layout->addWidget(splitter);

  auto createOutlineViewer = [this](const QSharedPointer<OutlineProvider> &p_provider) {
    auto viewer = new OutlineViewer(tr("Outline"), this);
    viewer->setOutlineProvider(p_provider);
    viewer->setMinimumWidth(120);
    connect(viewer, &OutlineViewer::focusViewArea, m_viewWindow,
            [this]() { m_viewWindow->setFocus(); });
    return viewer;
  };

  const auto provider = m_viewWindow->getOutlineProvider();
  const int outlinePosition =
      ConfigMgr::getInst().getWidgetConfig().getStandaloneViewWindowOutlinePosition();
  const bool showOutline =
      !provider.isNull() && outlinePosition != WidgetConfig::OutlinePositionHidden;
  const bool outlineOnLeft =
      showOutline && outlinePosition == WidgetConfig::OutlinePositionLeft;

  if (outlineOnLeft) {
    m_outlineViewer = createOutlineViewer(provider);
    splitter->addWidget(m_outlineViewer);
    splitter->addWidget(m_viewWindow);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes(QList<int>() << 250 << 650);
  } else {
    splitter->addWidget(m_viewWindow);
    splitter->setStretchFactor(0, 1);

    if (showOutline) {
      m_outlineViewer = createOutlineViewer(provider);
      splitter->addWidget(m_outlineViewer);
      splitter->setStretchFactor(1, 0);
      splitter->setSizes(QList<int>() << 650 << 250);
    }
  }
}

void StandaloneViewWindow::setupSignals() {
  connect(m_viewWindow, &ViewWindow::nameChanged, this, &StandaloneViewWindow::updateWindowTitle);
  connect(m_viewWindow, &ViewWindow::bufferChanged, this,
          &StandaloneViewWindow::updateWindowTitle);

  auto handleNodeChange = [this](Node *p_node, const QSharedPointer<Event> &p_event) {
    if (p_event->m_handled) {
      return;
    }

    auto buffer = m_viewWindow ? m_viewWindow->getBuffer() : nullptr;
    if (!buffer || !(buffer->match(p_node) || buffer->isChildOf(p_node))) {
      return;
    }

    closeAndHandleEvent(p_event);
  };

  auto &vnotex = VNoteX::getInst();
  connect(&vnotex, &VNoteX::nodeAboutToMove, this, handleNodeChange);
  connect(&vnotex, &VNoteX::nodeAboutToRemove, this, handleNodeChange);
  connect(&vnotex, &VNoteX::nodeAboutToRename, this, handleNodeChange);
  connect(&vnotex, &VNoteX::nodeAboutToReload, this, handleNodeChange);

  connect(&vnotex, &VNoteX::closeFileRequested, this,
          [this](const QString &p_filePath, const QSharedPointer<Event> &p_event) {
            if (p_event->m_handled) {
              return;
            }

            auto buffer = m_viewWindow ? m_viewWindow->getBuffer() : nullptr;
            if (!buffer || !buffer->match(p_filePath)) {
              return;
            }

            closeAndHandleEvent(p_event);
          });

  // Keep consistent with MainWindow, which force closes the views of a closing notebook.
  auto handleNotebookChange = [this](const Notebook *p_notebook) {
    auto buffer = m_viewWindow ? m_viewWindow->getBuffer() : nullptr;
    auto node = buffer ? buffer->getNode() : nullptr;
    if (node && node->getNotebook() == p_notebook) {
      closeWindow(true);
    }
  };
  auto &notebookMgr = vnotex.getNotebookMgr();
  connect(&notebookMgr, &NotebookMgr::notebookAboutToClose, this, handleNotebookChange);
  connect(&notebookMgr, &NotebookMgr::notebookAboutToRemove, this, handleNotebookChange);
}

void StandaloneViewWindow::updateWindowTitle() {
  const QString name = m_viewWindow ? m_viewWindow->getName() : QString();
  setWindowTitle(name.isEmpty() ? ConfigMgr::c_appName
                                : tr("%1 - %2").arg(name, ConfigMgr::c_appName));
}

bool StandaloneViewWindow::aboutToClose(bool p_force) {
  if (m_closing) {
    return true;
  }

  if (m_viewWindow && !m_viewWindow->aboutToClose(p_force)) {
    return false;
  }

  m_closing = true;
  return true;
}

void StandaloneViewWindow::closeAndHandleEvent(const QSharedPointer<Event> &p_event) {
  if (aboutToClose(false)) {
    p_event->m_response = true;
    p_event->m_handled = true;
    close();
  } else {
    p_event->m_response = false;
    p_event->m_handled = true;
  }
}

void StandaloneViewWindow::closeEvent(QCloseEvent *p_event) {
  if (!aboutToClose(false)) {
    p_event->ignore();
    return;
  }

  QWidget::closeEvent(p_event);
}

bool StandaloneViewWindow::closeWindow(bool p_force) {
  if (!aboutToClose(p_force)) {
    return false;
  }

  close();
  return true;
}

ViewWindow *StandaloneViewWindow::getViewWindow() const { return m_viewWindow; }
