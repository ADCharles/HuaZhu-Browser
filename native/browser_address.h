#ifndef CHROME_BROWSER_UI_HUAZHU_BROWSER_ADDRESS_H_
#define CHROME_BROWSER_UI_HUAZHU_BROWSER_ADDRESS_H_

#include <string>
#include <string_view>

namespace huazhu {

constexpr bool IsBrowserPage(std::string_view host) {
  return host == "history" || host == "downloads" || host == "extensions" ||
         host == "settings" || host == "newtab" || host == "bookmarks";
}

constexpr bool IsBrowserExtensionId(std::string_view id) {
  return id.size() == 32 &&
         id.find_first_not_of("abcdefghijklmnop") == std::string_view::npos;
}

// Check the entire authority before letting
// Chromium normalize a non-standard scheme, ports or escaped host names.
constexpr std::string BrowserNavigationAddress(std::string_view address) {
  if (address.starts_with("https://") || address.starts_with("http://")) {
    return std::string(address);
  }
  constexpr std::string_view prefix = "huazhu://";
  if (!address.starts_with(prefix) ||
      address.find_first_of("\r\n\t\\ ") != std::string_view::npos) {
    return {};
  }
  address.remove_prefix(prefix.size());
  constexpr std::string_view extension = "extension/";
  if (address.starts_with(extension)) {
    address.remove_prefix(extension.size());
    const auto id = address.substr(0, address.find_first_of("/?#"));
    if (!IsBrowserExtensionId(id)) return {};
    return std::string("chrome-extension://").append(address);
  }
  const auto host = address.substr(0, address.find_first_of("/?#"));
  if (!IsBrowserPage(host)) return {};
  address.remove_prefix(host.size());
  std::string result("chrome://");
  result.append(host);
  if (!address.starts_with('/')) result += '/';
  result.append(address);
  return result;
}

// Only use this on the presentation channel. Navigation, extension APIs and
// document identity checks operate on the original URL.
constexpr std::string BrowserDisplayAddress(std::string_view address) {
  const auto original = address;
  constexpr std::string_view source = "view-source:";
  const bool viewing_source = address.starts_with(source);
  if (viewing_source) address.remove_prefix(source.size());
  const auto scheme = address.substr(0, address.find(':'));
  if (scheme == "about" || scheme == "devtools" || scheme == "edge") return {};
  if (scheme != "chrome" && !scheme.starts_with("chrome-")) {
    return std::string(original);
  }
  std::string result(viewing_source ? source : std::string_view());
  if (address.substr(scheme.size(), 3) != "://") return {};
  address.remove_prefix(scheme.size() + 3);
  auto host = address.substr(0, address.find_first_of("/?#"));
  address.remove_prefix(host.size());
  result.append("huazhu://");
  if (scheme == "chrome-extension") {
    if (!IsBrowserExtensionId(host)) return {};
    result.append("extension/");
  } else if (scheme == "chrome" || scheme == "chrome-untrusted" ||
             scheme == "chrome-search") {
    if (host == "new-tab-page" || host == "new-tab-page-third-party" ||
        host == "new-tab-page-incognito" || host == "local-ntp") {
      host = "newtab";
    }
    if (!IsBrowserPage(host)) return {};
  } else {
    return {};
  }
  result.append(host);
  if (!address.starts_with('/')) result += '/';
  result.append(address);
  return result;
}

}  // namespace huazhu

#endif  // CHROME_BROWSER_UI_HUAZHU_BROWSER_ADDRESS_H_
