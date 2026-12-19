// Copyright 2018 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/profiles/renderer_updater.h"

#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/functional/callback.h"
#include "base/memory/scoped_refptr.h"
#include "base/task/sequenced_task_runner.h"
#include "build/chromeos_buildflags.h"
#include "chrome/browser/content_settings/content_settings_manager_delegate.h"
#include "chrome/browser/content_settings/host_content_settings_map_factory.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/common/pref_names.h"
#include "chrome/common/renderer_configuration.mojom.h"
#include "components/content_settings/common/content_settings_manager.mojom.h"
#include "components/content_settings/core/browser/content_settings_utils.h"
#include "components/content_settings/core/common/content_settings.h"
#include "components/content_settings/core/common/content_settings_utils.h"
#include "components/language/core/browser/pref_names.h"
#include "components/phantom_site_info/keyboard_layouts.h"
#include "components/phantom_site_info/site_info.h"
#include "components/policy/core/common/policy_pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/signin/public/base/signin_buildflags.h"
#include "content/public/browser/browser_task_traits.h"
#include "content/public/browser/browser_thread.h"
#include "content/public/browser/cpu_performance.h"
#include "content/public/browser/render_process_host.h"
#include "content/public/browser/storage_partition.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/content_features.h"
#include "extensions/buildflags/buildflags.h"
#include "ipc/ipc_channel_proxy.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "services/network/public/cpp/features.h"
#include "storage/browser/quota/quota_manager.h"

#if BUILDFLAG(ENABLE_BOUND_SESSION_CREDENTIALS)
#include "chrome/browser/signin/bound_session_credentials/bound_session_cookie_refresh_service.h"
#include "chrome/browser/signin/bound_session_credentials/bound_session_cookie_refresh_service_factory.h"
#endif  // BUILDFLAG(ENABLE_BOUND_SESSION_CREDENTIALS)

RendererUpdater::RendererUpdater(Profile* profile)
    : profile_(profile),
      is_off_the_record_(profile_->IsOffTheRecord()),
      original_profile_(profile->GetOriginalProfile())
#if BUILDFLAG(ENABLE_BOUND_SESSION_CREDENTIALS)
      ,
      bound_session_cookie_refresh_service_(
          BoundSessionCookieRefreshServiceFactory::GetForProfile(profile))
#endif
{

#if BUILDFLAG(ENABLE_BOUND_SESSION_CREDENTIALS)
  if (bound_session_cookie_refresh_service_) {
    // `base::Unretained` is safe as `this` deregister itself on destruction.
    bound_session_cookie_refresh_service_
        ->SetRendererBoundSessionThrottlerParamsUpdaterDelegate(
            base::BindRepeating(&RendererUpdater::UpdateAllRenderers,
                                base::Unretained(this)));
  }
#endif

  PrefService* pref_service = profile_->GetPrefs();
  force_google_safesearch_.Init(policy::policy_prefs::kForceGoogleSafeSearch,
                                pref_service);
  force_youtube_restrict_.Init(policy::policy_prefs::kForceYouTubeRestrict,
                               pref_service);
  allowed_domains_for_apps_.Init(prefs::kAllowedDomainsForApps, pref_service);
  accept_languages_.Init(language::prefs::kAcceptLanguages, pref_service);

  pref_change_registrar_.Init(pref_service);
  pref_change_registrar_.Add(
      policy::policy_prefs::kForceGoogleSafeSearch,
      base::BindRepeating(&RendererUpdater::UpdateAllRenderers,
                          base::Unretained(this)));
  pref_change_registrar_.Add(
      policy::policy_prefs::kForceYouTubeRestrict,
      base::BindRepeating(&RendererUpdater::UpdateAllRenderers,
                          base::Unretained(this)));
  pref_change_registrar_.Add(
      prefs::kAllowedDomainsForApps,
      base::BindRepeating(&RendererUpdater::UpdateAllRenderers,
                          base::Unretained(this)));
  const auto on_site_info_changed = base::BindRepeating(
      &RendererUpdater::OnSiteInfoChanged, base::Unretained(this));
  pref_change_registrar_.Add(language::prefs::kAcceptLanguages,
                             on_site_info_changed);
  pref_change_registrar_.Add(prefs::kCpuPerformanceTierOverride,
                             on_site_info_changed);
  for (const phantom_site_info::Field& field : phantom_site_info::GetFields()) {
    pref_change_registrar_.Add(field.pref, on_site_info_changed);
  }
}

RendererUpdater::~RendererUpdater() {
#if BUILDFLAG(ENABLE_BOUND_SESSION_CREDENTIALS)
  if (bound_session_cookie_refresh_service_) {
    bound_session_cookie_refresh_service_
        ->SetRendererBoundSessionThrottlerParamsUpdaterDelegate(
            base::RepeatingClosure());
  }
#endif
}

void RendererUpdater::Shutdown() {
  pref_change_registrar_.RemoveAll();
  weak_factory_.InvalidateWeakPtrs();
}

void RendererUpdater::OnSiteInfoChanged() {
  if (is_site_info_update_pending_) {
    return;
  }
  is_site_info_update_pending_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](base::WeakPtr<RendererUpdater> updater) {
                       if (updater) {
                         updater->is_site_info_update_pending_ = false;
                         updater->UpdateAllRenderers();
                         updater->UpdateStorageQuotaAndPosition();
                       }
                     },
                     weak_factory_.GetWeakPtr()));
}

void RendererUpdater::InitializeRenderer(
    content::RenderProcessHost* render_process_host) {
  DCHECK_EQ(profile_, Profile::FromBrowserContext(
                          render_process_host->GetBrowserContext()));
  auto renderer_configuration = GetRendererConfiguration(render_process_host);

  mojo::PendingReceiver<chrome::mojom::ChromeOSListener>
      chromeos_listener_receiver;
  mojo::PendingRemote<content_settings::mojom::ContentSettingsManager>
      content_settings_manager;
  content_settings::ContentSettingsManagerImpl::Create(
      render_process_host,
      content_settings_manager.InitWithNewPipeAndPassReceiver(),
      std::make_unique<ContentSettingsManagerDelegate>());
  mojo::PendingRemote<chrome::mojom::BoundSessionRequestThrottledHandler>
      bound_session_request_throttled_handler;
#if BUILDFLAG(ENABLE_BOUND_SESSION_CREDENTIALS)
  if (bound_session_cookie_refresh_service_) {
    bound_session_cookie_refresh_service_
        ->AddBoundSessionRequestThrottledHandlerReceiver(
            bound_session_request_throttled_handler
                .InitWithNewPipeAndPassReceiver());
  }
#endif
  renderer_configuration->SetInitialConfiguration(
      is_off_the_record_, std::move(chromeos_listener_receiver),
      std::move(content_settings_manager),
      std::move(bound_session_request_throttled_handler));

  renderer_configuration->SetConfiguration(CreateRendererDynamicParams());
}

RendererUpdater::RendererConfigurations
RendererUpdater::GetRendererConfigurations() {
  RendererConfigurations rc;
  for (content::RenderProcessHost::iterator it(
           content::RenderProcessHost::AllHostsIterator());
       !it.IsAtEnd(); it.Advance()) {
    content::RenderProcessHost* render_process_host = it.GetCurrentValue();
    Profile* renderer_profile =
        Profile::FromBrowserContext(render_process_host->GetBrowserContext());
    if (renderer_profile == profile_) {
      auto renderer_configuration =
          GetRendererConfiguration(render_process_host);
      if (renderer_configuration) {
        rc.push_back(std::make_pair(render_process_host,
                                    std::move(renderer_configuration)));
      }
    }
  }
  return rc;
}

mojo::AssociatedRemote<chrome::mojom::RendererConfiguration>
RendererUpdater::GetRendererConfiguration(
    content::RenderProcessHost* render_process_host) {
  IPC::ChannelProxy* channel = render_process_host->GetChannel();
  if (!channel) {
    return mojo::AssociatedRemote<chrome::mojom::RendererConfiguration>();
  }

  mojo::AssociatedRemote<chrome::mojom::RendererConfiguration>
      renderer_configuration;
  channel->GetRemoteAssociatedInterface(&renderer_configuration);
  return renderer_configuration;
}

#if BUILDFLAG(ENABLE_BOUND_SESSION_CREDENTIALS)
std::vector<chrome::mojom::BoundSessionThrottlerParamsPtr>
RendererUpdater::GetBoundSessionThrottlerParams() const {
  if (bound_session_cookie_refresh_service_) {
    return bound_session_cookie_refresh_service_
        ->GetBoundSessionThrottlerParams();
  }
  return {};
}
#endif  // BUILDFLAG(ENABLE_BOUND_SESSION_CREDENTIALS)

void RendererUpdater::UpdateAllRenderers() {
  chrome::mojom::DynamicParamsPtr dynamic_params =
      CreateRendererDynamicParams();
  auto renderer_configurations = GetRendererConfigurations();
  for (auto& renderer_configuration : renderer_configurations) {
    content::RenderProcessHost* render_process_host =
        renderer_configuration.first;
    if (!render_process_host->IsInitializedAndNotDead()) {
      continue;
    }
    renderer_configuration.second->SetConfiguration(dynamic_params.Clone());
  }
}

void RendererUpdater::UpdateStorageQuotaAndPosition() {
  const int64_t quota =
      phantom_site_info::GetValues(*profile_->GetPrefs()).storage_quota;
  profile_->ForEachLoadedStoragePartition(
      [quota](content::StoragePartition* partition) {
        // TestStoragePartition can have none.
        if (storage::QuotaManager* manager = partition->GetQuotaManager()) {
          content::GetIOThreadTaskRunner({})->PostTask(
              FROM_HERE,
              base::BindOnce(&storage::QuotaManager::SetReportedQuota,
                             base::WrapRefCounted(manager), quota));
        }
      });
  content::WebContents::UpdateGeolocationPosition(profile_);
}

chrome::mojom::SiteInfoPtr RendererUpdater::CreateSiteInfo() const {
  const PrefService& prefs = *profile_->GetPrefs();
  const phantom_site_info::Values values = phantom_site_info::GetValues(prefs);
  auto site_info = chrome::mojom::SiteInfo::New();
  site_info->time_zone = values.time_zone;
  site_info->locale = phantom_site_info::GetFormatLanguage(
      values.format_language, accept_languages_.GetValue());
  site_info->keyboard_layout =
      phantom_site_info::GetKeyboardLayout(values.keyboard_layout);
  site_info->platform_version = values.os_version;
  site_info->architecture = values.architecture;
  site_info->webgl_vendor = values.webgl_vendor;
  site_info->webgl_renderer = values.webgl_renderer;
  site_info->webgpu_vendor = values.webgpu_vendor;
  site_info->webgpu_architecture = values.webgpu_architecture;
  site_info->hardware_concurrency = values.hardware_concurrency;
  site_info->device_memory = values.device_memory;
  if (values.hardware_concurrency) {
    // The tier of the performance page comes first.
    const int tier = prefs.GetInteger(prefs::kCpuPerformanceTierOverride);
    site_info->cpu_performance_tier =
        tier != prefs::kCpuPerformanceTierOverrideNone
            ? tier
            : static_cast<int>(content::cpu_performance::GetTierForCores(
                  values.hardware_concurrency));
  }
  site_info->screen_width = values.screen_width;
  site_info->screen_height = values.screen_height;
  site_info->screen_bars = values.screen_bars;
  site_info->connection = values.connection;
  return site_info;
}

chrome::mojom::DynamicParamsPtr RendererUpdater::CreateRendererDynamicParams()
    const {
  return chrome::mojom::DynamicParams::New(
#if BUILDFLAG(ENABLE_BOUND_SESSION_CREDENTIALS)
      GetBoundSessionThrottlerParams(),
#endif
      force_google_safesearch_.GetValue(), force_youtube_restrict_.GetValue(),
      allowed_domains_for_apps_.GetValue(), CreateSiteInfo());
}
