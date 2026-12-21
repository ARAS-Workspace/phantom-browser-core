// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_NET_PROXY_LOGIN_DELEGATE_H_
#define CHROME_BROWSER_NET_PROXY_LOGIN_DELEGATE_H_

#include <memory>

#include "base/memory/weak_ptr.h"
#include "content/public/browser/login_delegate.h"
#include "net/base/auth.h"

namespace content {
class BrowserContext;
}

namespace phantom_proxy {

// Answers the challenge of an HTTP or HTTPS proxy with the credentials from the
// settings page, without a prompt.
class ProxyLoginDelegate : public content::LoginDelegate {
 public:
  // Returns nullptr, with `callback` left in place, if there are no credentials
  // for the proxy, or if this is not the first attempt: the proxy rejected them
  // then, and the prompt of the browser takes over.
  static std::unique_ptr<ProxyLoginDelegate> MaybeCreate(
      content::BrowserContext* browser_context,
      const net::AuthChallengeInfo& auth_info,
      bool first_auth_attempt,
      LoginAuthRequiredCallback& callback);

  ProxyLoginDelegate(const net::AuthCredentials& credentials,
                     LoginAuthRequiredCallback callback);
  ~ProxyLoginDelegate() override;

 private:
  void Answer(const net::AuthCredentials& credentials);

  LoginAuthRequiredCallback callback_;
  base::WeakPtrFactory<ProxyLoginDelegate> weak_factory_{this};
};

}  // namespace phantom_proxy

#endif  // CHROME_BROWSER_NET_PROXY_LOGIN_DELEGATE_H_
