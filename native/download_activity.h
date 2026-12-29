#ifndef CHROME_BROWSER_UI_HUAZHU_DOWNLOAD_ACTIVITY_H_
#define CHROME_BROWSER_UI_HUAZHU_DOWNLOAD_ACTIVITY_H_

#include <cstdint>
#include <map>
#include <string>

#include "base/functional/callback.h"
#include "base/timer/timer.h"
#include "components/download/content/public/all_download_item_notifier.h"

namespace huazhu {

class DownloadActivity final : public download::AllDownloadItemNotifier::Observer {
 public:
  DownloadActivity(content::DownloadManager* manager, base::RepeatingClosure changed);
  ~DownloadActivity() override;

  const std::u16string& label() const { return label_; }

 private:
  using Item = download::DownloadItem;
  struct State {
    int64_t received;
    int64_t total;
    bool paused;
    bool attention;
  };

  void OnManagerInitialized(content::DownloadManager* manager) override;
  void OnManagerGoingDown(content::DownloadManager*) override;
  void OnDownloadCreated(content::DownloadManager*, Item* item) override;
  void OnDownloadUpdated(content::DownloadManager*, Item* item) override;
  void OnDownloadRemoved(content::DownloadManager*, Item* item) override;
  void OnDownloadDestroyed(content::DownloadManager*, Item* item) override;
  void Track(Item* item);
  void Forget(Item* item);
  void Schedule();
  std::u16string Describe() const;
  void Publish();

  std::map<uint32_t, State> active_;
  std::u16string label_;
  base::RepeatingClosure changed_;
  base::OneShotTimer timer_;
  download::AllDownloadItemNotifier notifier_;
};

}  // namespace huazhu

#endif  // CHROME_BROWSER_UI_HUAZHU_DOWNLOAD_ACTIVITY_H_
