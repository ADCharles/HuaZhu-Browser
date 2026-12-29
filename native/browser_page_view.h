#ifndef CHROME_BROWSER_UI_HUAZHU_BROWSER_PAGE_VIEW_H_
#define CHROME_BROWSER_UI_HUAZHU_BROWSER_PAGE_VIEW_H_

#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/view_tracker.h"

namespace huazhu {

class BrowserPageView final : public ContentsWebView,
                              private TabStripModelObserver {
  METADATA_HEADER(BrowserPageView, ContentsWebView)

 public:
  BrowserPageView(content::BrowserContext* context,
                  TabStripModel& tabs,
                  bool transparent_picture_in_picture);
  BrowserPageView(const BrowserPageView&) = delete;
  BrowserPageView& operator=(const BrowserPageView&) = delete;
  ~BrowserPageView() override;
  void SetModalScrim(views::View* scrim);

 private:
  void OnTabStripModelChanged(TabStripModel* model,
                              const TabStripModelChange& change,
                              const TabStripSelectionChange& selection) override;
  void OnTabBlockedStateChanged(tabs::TabInterface* tab) override;
  void WillCloseAllTabs(TabStripModel* model) override;
  void CloseAllTabsStopped(TabStripModel* model,
                           CloseAllStoppedReason reason) override;
  void OnTabStripModelDestroyed(TabStripModel* model) override;
  void SelectContents(content::WebContents* contents);
  views::ViewTracker modal_scrim_;
};

}  // namespace huazhu

#endif  // CHROME_BROWSER_UI_HUAZHU_BROWSER_PAGE_VIEW_H_
