// Portions Copyright 2020 The Chromium Authors
// Use of these portions is governed by the BSD-style license in the
// Chromium LICENSE file (licenses/Chromium.txt in HuaZhu Browser).

#include "chrome/browser/ui/webui/signin/profile_picker_ui.h"

#include <memory>
#include <utility>

#include "base/check_deref.h"
#include "base/feature_list.h"
#include "base/functional/bind.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/policy/browser_signin_policy_handler.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profiles_state.h"
#include "chrome/browser/signin/account_consistency_mode_manager.h"
#include "chrome/browser/signin/signin_util.h"
#include "chrome/browser/ui/profiles/profile_picker.h"
#include "chrome/browser/ui/webui/signin/profile_picker_handler.h"
#include "chrome/common/pref_names.h"
#include "chrome/grit/huazhu_profile_picker_resources.h"
#include "chrome/grit/huazhu_profile_picker_resources_map.h"
#include "components/policy/core/common/policy_map.h"
#include "components/policy/core/common/policy_service.h"
#include "components/policy/policy_constants.h"
#include "components/prefs/pref_service.h"
#include "components/signin/public/base/signin_switches.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "ui/webui/webui_util.h"

namespace {

bool IsBrowserSigninAllowed() {
  const auto& service = CHECK_DEREF(g_browser_process->policy_service());
  const auto& policies = service.GetPolicies(
      policy::PolicyNamespace(policy::POLICY_DOMAIN_CHROME, std::string()));
  const auto* value = policies.GetValue(policy::key::kBrowserSignin,
                                        base::Value::Type::INTEGER);
  return !value || static_cast<policy::BrowserSigninMode>(value->GetInt()) !=
                       policy::BrowserSigninMode::kDisabled;
}

}  // namespace

ProfilePickerUI::ProfilePickerUI(content::WebUI* web_ui)
    : TopChromeWebUIController(web_ui, /*enable_chrome_send=*/true) {
  const auto query = web_ui->GetWebContents()->GetVisibleURL().query();
  const bool restricted = query == chrome::kChromeUIProfilePickerGlicQuery;
  auto handler = std::make_unique<ProfilePickerHandler>(restricted);
  profile_picker_handler_ = handler.get();
  web_ui->AddMessageHandler(std::move(handler));
  if (query == chrome::kChromeUIProfilePickerStartupQuery) {
    profile_picker_handler_->EnableStartupMetrics();
  }
  web_ui->OverrideTitle(u"华助浏览器");

  auto* source = content::WebUIDataSource::CreateAndAdd(
      Profile::FromWebUI(web_ui), chrome::kChromeUIProfilePickerHost);
  webui::SetupWebUIDataSource(source, kHuazhuProfilePickerResources,
                             IDR_HUAZHU_PROFILE_PICKER_PROFILE_PICKER_HTML);

  const auto& local_state = CHECK_DEREF(g_browser_process->local_state());
  const auto startup_availability =
      static_cast<ProfilePicker::AvailabilityOnStartup>(local_state.GetInteger(
          prefs::kBrowserProfilePickerAvailabilityOnStartup));
  source->AddBoolean("isGlicVersion", restricted);
  source->AddBoolean("isForceSigninEnabled", signin_util::IsForceSigninEnabled());
  source->AddBoolean(
      "isAskOnStartupAllowed",
      !restricted &&
          startup_availability == ProfilePicker::AvailabilityOnStartup::kEnabled);
  source->AddBoolean(
      "askOnStartup", !restricted && local_state.GetBoolean(
                                         prefs::kBrowserShowProfilePickerOnStartup));
  source->AddBoolean(
      "profilesReorderingEnabled",
      !restricted && base::FeatureList::IsEnabled(switches::kProfilesReordering));
  source->AddBoolean(
      "signInProfileCreationFlowSupported",
      !restricted && AccountConsistencyModeManager::IsDiceSignInAllowed());
  source->AddBoolean("isBrowserSigninAllowed",
                     !restricted && IsBrowserSigninAllowed());
  source->AddBoolean("isGuestModeEnabled",
                     !restricted && profiles::IsGuestModeEnabled());
  source->AddBoolean("isProfileCreationAllowed",
                     !restricted && profiles::IsProfileCreationAllowed());
}

ProfilePickerUI::~ProfilePickerUI() = default;

void ProfilePickerHandler::RegisterMessages() {
  web_ui()->RegisterMessageCallback(
      "mainViewInitialize",
      base::BindRepeating(&ProfilePickerHandler::HandleMainViewInitialize,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "launchSelectedProfile",
      base::BindRepeating(&ProfilePickerHandler::HandleLaunchSelectedProfile,
                          base::Unretained(this), /*open_settings=*/false));
  web_ui()->RegisterMessageCallback(
      "openManageProfileSettingsSubPage",
      base::BindRepeating(&ProfilePickerHandler::HandleLaunchSelectedProfile,
                          base::Unretained(this), /*open_settings=*/true));
  web_ui()->RegisterMessageCallback(
      "launchGuestProfile",
      base::BindRepeating(&ProfilePickerHandler::HandleLaunchGuestProfile,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "askOnStartupChanged",
      base::BindRepeating(&ProfilePickerHandler::HandleAskOnStartupChanged,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "removeProfile",
      base::BindRepeating(&ProfilePickerHandler::HandleRemoveProfile,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "getProfileStatistics",
      base::BindRepeating(&ProfilePickerHandler::HandleGetProfileStatistics,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "closeProfileStatistics",
      base::BindRepeating(&ProfilePickerHandler::HandleCloseProfileStatistics,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "selectNewAccount",
      base::BindRepeating(&ProfilePickerHandler::HandleSelectNewAccount,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "continueWithoutAccount",
      base::BindRepeating(&ProfilePickerHandler::HandleContinueWithoutAccount,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "getProfileState",
      base::BindRepeating(&ProfilePickerHandler::HandleGetProfileState,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "confirmProfileSwitch",
      base::BindRepeating(&ProfilePickerHandler::HandleConfirmProfileSwitch,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "cancelProfileSwitch",
      base::BindRepeating(&ProfilePickerHandler::HandleCancelProfileSwitch,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "updateProfileOrder",
      base::BindRepeating(&ProfilePickerHandler::HandleUpdateProfileOrder,
                          base::Unretained(this)));
}

gfx::Size ProfilePickerUI::GetMinimumSize() {
  return gfx::Size(620, 620);
}

ProfilePickerHandler* ProfilePickerUI::GetProfilePickerHandlerForTesting() {
  return profile_picker_handler_;
}

void ProfilePickerUI::ShowSigninErrorDialog(
    const std::variant<ForceSigninUIError, SigninUIError>& error) {
  profile_picker_handler_->DisplaySigninErrorDialog(base::FilePath(), error);
}

WEB_UI_CONTROLLER_TYPE_IMPL(ProfilePickerUI)
