// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/public/web/web_site_info.h"

#include <utility>

#include "base/no_destructor.h"
#include "base/synchronization/lock.h"
#include "base/synchronization/waitable_event.h"
#include "base/thread_annotations.h"
#include "third_party/blink/renderer/core/frame/site_screen.h"
#include "third_party/blink/renderer/core/inspector/locale_controller.h"
#include "third_party/blink/renderer/core/timezone/timezone_controller.h"
#include "third_party/blink/renderer/platform/network/network_state_notifier.h"
#include "third_party/blink/renderer/platform/wtf/text/wtf_string.h"
#include "third_party/blink/renderer/platform/wtf/wtf.h"

namespace blink {

namespace {

// The pages of all threads share one copy, which Set() replaces.
class Holder {
 public:
  static Holder& Instance() {
    static base::NoDestructor<Holder> holder;
    return *holder;
  }

  void Set(const WebSiteInfo& info) {
    WebSiteInfo::Ref next =
        base::MakeRefCounted<base::RefCountedData<WebSiteInfo>>(info);
    {
      base::AutoLock lock(lock_);
      info_.swap(next);
    }
    is_set_.Signal();
  }

  WebSiteInfo::Ref Get() {
    base::AutoLock lock(lock_);
    return info_;
  }

  bool Wait(base::TimeDelta timeout) { return is_set_.TimedWait(timeout); }

 private:
  base::Lock lock_;
  WebSiteInfo::Ref info_ GUARDED_BY(lock_) =
      base::MakeRefCounted<base::RefCountedData<WebSiteInfo>>(WebSiteInfo());
  base::WaitableEvent is_set_{base::WaitableEvent::ResetPolicy::MANUAL,
                              base::WaitableEvent::InitialState::NOT_SIGNALED};
};

}  // namespace

WebSiteInfo::WebSiteInfo() = default;
WebSiteInfo::WebSiteInfo(const WebSiteInfo&) = default;
WebSiteInfo& WebSiteInfo::operator=(const WebSiteInfo&) = default;
WebSiteInfo::~WebSiteInfo() = default;

// static
void WebSiteInfo::Set(const WebSiteInfo& info) {
  DCHECK(IsMainThread());
  // The controllers tell the workers of the new time zone and locale.
  TimeZoneController::SetSiteTimeZone(String::FromUtf8(info.time_zone));
  LocaleController::instance().SetSiteLocale(String::FromUtf8(info.locale));
  const Ref previous = Get();
  Holder::Instance().Set(info);
  // The observers read the new info, each on its own thread.
  if (previous->data.screen_size != info.screen_size ||
      previous->data.screen_bars != info.screen_bars) {
    SiteScreen::DidChange(previous->data);
  }
  if (previous->data.connection != info.connection) {
    GetNetworkStateNotifier().NotifySiteConnectionChange();
  }
}

// static
WebSiteInfo::Ref WebSiteInfo::Get() {
  return Holder::Instance().Get();
}

// static
bool WebSiteInfo::WaitForFirstSet(base::TimeDelta timeout) {
  DCHECK(!IsMainThread());
  return Holder::Instance().Wait(timeout);
}

}  // namespace blink
