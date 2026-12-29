#include "browser_page_view.h"

#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/web_contents_close_handler.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/render_widget_host_view.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/views/focus/focus_manager.h"
#include "ui/views/widget/widget.h"

namespace huazhu {

BrowserPageView::BrowserPageView(content::BrowserContext* context,
                                 TabStripModel& tabs,
                                 bool transparent_picture_in_picture)
    : ContentsWebView(context, transparent_picture_in_picture) {
  tabs.AddObserver(this);
  SelectContents(tabs.GetActiveWebContents());
}

BrowserPageView::~BrowserPageView() = default;

void BrowserPageView::SetModalScrim(views::View* scrim) {
  modal_scrim_.SetView(scrim);
  auto* tab = web_contents() ? tabs::TabInterface::MaybeGetFromContents(web_contents()) : nullptr;
  scrim->SetVisible(tab && tab->IsBlocked());
}

void BrowserPageView::SelectContents(content::WebContents* contents) {
  if (contents == web_contents()) {
    return;
  }
  const auto* widget = GetWidget();
  auto* focus_manager = GetFocusManager();
  const bool restore_focus = widget && widget->IsActive() && focus_manager &&
                             Contains(focus_manager->GetFocusedView());
  if (auto* previous = web_contents();
      restore_focus && previous && !previous->IsBeingDestroyed()) {
    previous->StoreFocus();
    focus_manager->ClearFocus();
  }
  if (web_contents()) {
    SetWebContents(nullptr);
  }
  GetWebContentsCloseHandler()->ActiveTabChanged();
  // A pending child surface must not keep the previous tab's root frame alive.
  auto* incoming = contents ? contents->GetRenderWidgetHostView() : nullptr;
  if (incoming)
    incoming->SetForceSpecifiedDeadline(0u);
  SetWebContents(contents);
  if (incoming && web_contents() == contents &&
      contents->GetRenderWidgetHostView() == incoming)
    incoming->SetForceSpecifiedDeadline(std::nullopt);
  if (auto* scrim = modal_scrim_.view()) {
    auto* tab = contents ? tabs::TabInterface::MaybeGetFromContents(contents) : nullptr;
    scrim->SetVisible(tab && tab->IsBlocked());
  }
  if (contents && widget) {
    const bool fast_resize = GetFastResize();
    SetFastResize(false);
    DeprecatedLayoutImmediately();
    SetFastResize(fast_resize);
  }
  if (restore_focus && contents) {
    contents->RestoreFocus();
  }
}

void BrowserPageView::OnTabStripModelChanged(
    TabStripModel* model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  if (change.type() == TabStripModelChange::kInserted) {
    GetWebContentsCloseHandler()->TabInserted();
  }
  if (selection.active_tab_changed()) {
    SelectContents(selection.new_contents);
  }
}

void BrowserPageView::WillCloseAllTabs(TabStripModel* model) {
  GetWebContentsCloseHandler()->WillCloseAllTabs();
}

void BrowserPageView::CloseAllTabsStopped(TabStripModel* model,
                                          CloseAllStoppedReason reason) {
  if (reason == kCloseAllCanceled) {
    GetWebContentsCloseHandler()->CloseAllTabsCanceled();
  }
}

void BrowserPageView::OnTabBlockedStateChanged(tabs::TabInterface* tab) {
  if (tab->GetContents() == web_contents()) {
    UpdateIsBlockedByModal();
    if (auto* scrim = modal_scrim_.view())
      scrim->SetVisible(tab->IsBlocked());
  }
}

void BrowserPageView::OnTabStripModelDestroyed(TabStripModel* model) {
  SetWebContents(nullptr);
}

BEGIN_METADATA(BrowserPageView)
END_METADATA

}  // namespace huazhu
