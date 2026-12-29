#include <memory>
#include <type_traits>

#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "browser_window_widget.h"
#include "ui/aura/client/aura_constants.h"
#include "ui/aura/window.h"
#include "ui/aura/window_occlusion_tracker.h"

static_assert(!std::is_abstract_v<huazhu::BrowserWindowWidget>);

std::unique_ptr<BrowserWindow, BrowserWindowDeleter>
BrowserWindow::CreateBrowserWindow(BrowserWindowInterface* browser,
                                   bool user_gesture,
                                   bool in_tab_dragging) {
  aura::WindowOcclusionTracker::ScopedPause pause_occlusion;
  auto window = std::unique_ptr<BrowserWindow, BrowserWindowDeleter>(
      new huazhu::BrowserWindowWidget(*browser));
  window->GetNativeWindow()->SetProperty(aura::client::kCreatedByUserGesture,
                                         user_gesture);
  window->TabDraggingStatusChanged(in_tab_dragging);
  return window;
}
