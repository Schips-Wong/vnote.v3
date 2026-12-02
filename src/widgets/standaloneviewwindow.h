#ifndef STANDALONEVIEWWINDOW_H
#define STANDALONEVIEWWINDOW_H

#include <QWidget>

#include <QSharedPointer>

namespace vnotex {
class Buffer;
class ViewWindow;
class OutlineViewer;
class Event;

// A standalone top-level window holding a ViewWindow and the outline of its buffer.
// It shares the same Buffer with other ViewWindows, so contents are synced automatically.
class StandaloneViewWindow : public QWidget {
  Q_OBJECT
public:
  // @p_source: the ViewWindow this window is detached from. It is used to inherit
  // the view mode and position.
  explicit StandaloneViewWindow(Buffer *p_buffer, ViewWindow *p_source = nullptr,
                                QWidget *p_parent = nullptr);

  ~StandaloneViewWindow();

  ViewWindow *getViewWindow() const;

  // Close this window. Return false if it is not OK to close.
  bool closeWindow(bool p_force);

protected:
  void closeEvent(QCloseEvent *p_event) Q_DECL_OVERRIDE;

private:
  void setupUI();

  void setupSignals();

  void updateWindowTitle();

  // Return true if it is OK to close.
  bool aboutToClose(bool p_force);

  // Close this window and set the response of @p_event accordingly.
  void closeAndHandleEvent(const QSharedPointer<Event> &p_event);

  ViewWindow *m_viewWindow = nullptr;

  OutlineViewer *m_outlineViewer = nullptr;

  bool m_closing = false;
};
} // namespace vnotex

#endif // STANDALONEVIEWWINDOW_H
