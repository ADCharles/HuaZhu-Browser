#include "download_activity.h"

#include <utility>

#include "base/location.h"
#include "base/strings/string_number_conversions.h"
#include "base/time/time.h"
#include "components/download/public/common/download_item.h"
#include "content/public/browser/download_manager.h"

namespace huazhu {

DownloadActivity::DownloadActivity(content::DownloadManager* manager,
                                   base::RepeatingClosure changed)
    : changed_(std::move(changed)), notifier_(manager, this) {}

DownloadActivity::~DownloadActivity() = default;

void DownloadActivity::OnManagerInitialized(content::DownloadManager* manager) {
  content::DownloadManager::DownloadVector items;
  manager->GetAllDownloads(&items);
  for (const auto& item : items) {
    if (item->GetState() == Item::IN_PROGRESS) Track(item);
  }
}

void DownloadActivity::OnManagerGoingDown(content::DownloadManager*) {
  active_.clear();
  timer_.Stop();
  label_.clear();
}

void DownloadActivity::OnDownloadCreated(content::DownloadManager*, Item* item) {
  Track(item);
}
void DownloadActivity::OnDownloadUpdated(content::DownloadManager*, Item* item) {
  Track(item);
}
void DownloadActivity::OnDownloadRemoved(content::DownloadManager*, Item* item) {
  Forget(item);
}
void DownloadActivity::OnDownloadDestroyed(content::DownloadManager*, Item* item) {
  Forget(item);
}

void DownloadActivity::Track(Item* item) {
  if (item->GetState() != Item::IN_PROGRESS) {
    Forget(item);
    return;
  }
  active_[item->GetId()] = {item->GetReceivedBytes(), item->GetTotalBytes(),
                            item->IsPaused(), item->IsDangerous() || item->IsInsecure()};
  Schedule();
}

void DownloadActivity::Forget(Item* item) {
  if (active_.erase(item->GetId())) Schedule();
}

void DownloadActivity::Schedule() {
  if (!timer_.IsRunning()) {
    timer_.Start(FROM_HERE, base::Milliseconds(160), this, &DownloadActivity::Publish);
  }
}

std::u16string DownloadActivity::Describe() const {
  if (active_.empty()) return {};
  double received = 0;
  double total = 0;
  bool unknown = false;
  bool running = false;
  for (const auto& [id, state] : active_) {
    if (state.attention) return u"查看下载";
    if (state.paused) continue;
    running = true;
    unknown |= state.total <= 0 || state.received < 0;
    total += state.total;
    received += state.received;
  }
  if (!running) return u"已暂停";
  if (unknown || total <= 0) return u"下载中";
  if (received >= total) return u"正在保存";
  return u"下载 " + base::NumberToString16(static_cast<int>(received * 100 / total)) + u"%";
}

void DownloadActivity::Publish() {
  auto next = Describe();
  if (label_ == next) return;
  label_ = std::move(next);
  changed_.Run();
}

}  // namespace huazhu
