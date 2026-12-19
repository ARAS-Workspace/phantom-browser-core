// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {SettingsProxyServerInputElement} from './proxy_server_input.js';

export function getHtml(this: SettingsProxyServerInputElement) {
  // clang-format off
  return html`<!--_html_template_start_-->
<div class="fields">
  <cr-input id="host" label="${this.label}" .value="${this.server.host}"
      @value-changed="${this.onHostValueChanged_}" spellcheck="false"
      ?invalid="${!!this.getHostError_()}"
      error-message="${this.getHostError_()}">
  </cr-input>
  <cr-input id="port" label="$i18n{proxyPort}" inputmode="numeric"
      .value="${this.getPort_()}" maxlength="5"
      @value-changed="${this.onPortValueChanged_}"
      ?invalid="${!!this.getPortError_()}"
      error-message="${this.getPortError_()}">
  </cr-input>
</div>
${this.supportsCredentials && this.server.host ? html`
  <div class="fields">
    <cr-input id="username" label="$i18n{proxyUsername}"
        placeholder="$i18n{proxyOptional}"
        .value="${this.server.username}" spellcheck="false"
        @value-changed="${this.onUsernameValueChanged_}"
        ?invalid="${!!this.getCredentialsError_()}"
        error-message="${this.getCredentialsError_()}">
    </cr-input>
    <cr-input id="password" type="password" label="$i18n{proxyPassword}"
        .value="${this.server.password ?? ''}"
        placeholder="${this.getPasswordPlaceholder_()}"
        @value-changed="${this.onPasswordValueChanged_}"
        ?disabled="${!this.server.username}">
    </cr-input>
  </div>
  ${!this.server.passwordKept ? html`
    <div id="sessionNote">$i18n{proxyPasswordSessionNote}</div>
  ` : ''}
` : ''}
<!--_html_template_end_-->`;
  // clang-format on
}
