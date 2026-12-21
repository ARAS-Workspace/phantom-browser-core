// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {SettingsProxyDialogElement} from './proxy_dialog.js';

export function getHtml(this: SettingsProxyDialogElement) {
  // clang-format off
  return html`<!--_html_template_start_-->
<cr-dialog id="dialog" close-text="$i18n{close}">
  <div slot="title">$i18n{proxyDialogTitle}</div>
  <div slot="body">
    ${this.settings_ ? html`
      <cr-radio-group id="mode" .selected="${this.settings_.mode}"
          @selected-changed="${this.onModeSelectedChanged_}">
        <cr-radio-button name="direct" label="$i18n{proxyModeDirect}">
        </cr-radio-button>
        <cr-radio-button name="auto_detect" label="$i18n{proxyModeAutoDetect}">
        </cr-radio-button>
        <cr-radio-button name="system" label="$i18n{proxyModeSystem}">
        </cr-radio-button>
        ${this.settings_.mode === 'system' ? html`
          <div class="section">
            <cr-button id="openSystem" @click="${this.onOpenSystemClick_}">
              $i18n{proxyOpenSystem}
            </cr-button>
          </div>
        ` : ''}
        <cr-radio-button name="fixed_servers" label="$i18n{proxyModeManual}">
        </cr-radio-button>
        ${this.settings_.mode === 'fixed_servers' ? html`
          <div id="manual" class="section">
            <settings-proxy-server-input id="http" label="$i18n{proxyHttpHost}"
                supports-credentials .server="${this.settings_.http}"
                @server-changed="${this.onHttpServerChanged_}"
                error-code="${this.getErrorCode_('http')}">
            </settings-proxy-server-input>
            <cr-checkbox id="shareHttp" ?checked="${this.settings_.shareHttp}"
                @checked-changed="${this.onShareHttpCheckedChanged_}">
              $i18n{proxyShareHttp}
            </cr-checkbox>
            ${!this.settings_.shareHttp ? html`
              <settings-proxy-server-input id="https"
                  label="$i18n{proxyHttpsHost}" supports-credentials
                  .server="${this.settings_.https}"
                  @server-changed="${this.onHttpsServerChanged_}"
                  error-code="${this.getErrorCode_('https')}">
              </settings-proxy-server-input>
            ` : ''}
            <settings-proxy-server-input id="socks"
                label="$i18n{proxySocksHost}"
                ?supports-credentials="${this.settings_.socksV5}"
                .server="${this.settings_.socks}"
                @server-changed="${this.onSocksServerChanged_}"
                error-code="${this.getErrorCode_('socks')}">
            </settings-proxy-server-input>
            <cr-radio-group id="socksVersion"
                .selected="${this.settings_.socksV5 ? '5' : '4'}"
                @selected-changed="${this.onSocksVersionSelectedChanged_}">
              <cr-radio-button name="4" label="$i18n{proxySocksV4}">
              </cr-radio-button>
              <cr-radio-button name="5" label="$i18n{proxySocksV5}">
              </cr-radio-button>
            </cr-radio-group>
            ${this.isSocksV4NoteShown_() ? html`
              <div id="socksV4Note" class="note">$i18n{proxySocksV4Note}</div>
            ` : ''}
            ${this.isSocksV5NoteShown_() ? html`
              <div id="socksV5Note" class="note">$i18n{proxySocksV5Note}</div>
            ` : ''}
            <cr-textarea id="bypassList" label="$i18n{proxyBypassList}"
                rows="2" .value="${this.settings_.bypassList}"
                spellcheck="false"
                @value-changed="${this.onBypassListValueChanged_}"
                ?invalid="${!!this.getBypassError_()}">
            </cr-textarea>
            ${this.getBypassError_() ? html`
              <div id="bypassError" class="note error">
                ${this.getBypassError_()}
              </div>
            ` : ''}
            <div class="note">$i18n{proxyBypassHint}</div>
          </div>
        ` : ''}
        <cr-radio-button name="pac_script" label="$i18n{proxyModePac}">
        </cr-radio-button>
        ${this.settings_.mode === 'pac_script' ? html`
          <div class="section">
            <cr-input id="pacUrl" .value="${this.settings_.pacUrl}" type="url"
                placeholder="https://" spellcheck="false"
                aria-label="$i18n{proxyModePac}"
                @value-changed="${this.onPacUrlValueChanged_}"
                ?invalid="${!!this.getPacError_()}"
                error-message="${this.getPacError_()}">
            </cr-input>
          </div>
        ` : ''}
      </cr-radio-group>
      ${this.isProtectWebRtcShown_() ? html`
        <div id="webRtc">
          <cr-checkbox id="protectWebRtc"
              ?checked="${this.settings_.protectWebRtc}"
              @checked-changed="${this.onProtectWebRtcCheckedChanged_}">
            $i18n{proxyProtectWebRtc}
          </cr-checkbox>
          <div class="note">$i18n{proxyProtectWebRtcNote}</div>
        </div>
      ` : ''}
    ` : ''}
  </div>
  <div slot="button-container">
    <cr-button id="cancel" class="cancel-button"
        @click="${this.onCancelClick_}">$i18n{cancel}</cr-button>
    <cr-button id="save" class="action-button" @click="${this.onSaveClick_}"
        ?disabled="${!this.settings_ || this.saving_}">$i18n{save}</cr-button>
  </div>
</cr-dialog>
<!--_html_template_end_-->`;
  // clang-format on
}
