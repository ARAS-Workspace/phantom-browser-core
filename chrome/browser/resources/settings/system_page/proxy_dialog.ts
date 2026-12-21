// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

/**
 * @fileoverview 'settings-proxy-dialog' sets the proxy of the browser. The
 * fields are checked in the browser process (proxy_handler.cc), which answers
 * with the field that cannot be used.
 */

import 'chrome://resources/cr_elements/cr_button/cr_button.js';
import 'chrome://resources/cr_elements/cr_checkbox/cr_checkbox.js';
import 'chrome://resources/cr_elements/cr_dialog/cr_dialog.js';
import 'chrome://resources/cr_elements/cr_input/cr_input.js';
import 'chrome://resources/cr_elements/cr_radio_button/cr_radio_button.js';
import 'chrome://resources/cr_elements/cr_radio_group/cr_radio_group.js';
import 'chrome://resources/cr_elements/cr_textarea/cr_textarea.js';
import './proxy_server_input.js';

import type {CrButtonElement} from 'chrome://resources/cr_elements/cr_button/cr_button.js';
import type {CrDialogElement} from 'chrome://resources/cr_elements/cr_dialog/cr_dialog.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import {loadTimeData} from '../i18n_setup.js';

import {getCss} from './proxy_dialog.css.js';
import {getHtml} from './proxy_dialog.html.js';
import type {ProxyMode, ProxyServer, ProxySettings, ProxySettingsError} from './system_page_browser_proxy.js';
import {SystemPageBrowserProxyImpl} from './system_page_browser_proxy.js';

export interface SettingsProxyDialogElement {
  $: {
    dialog: CrDialogElement,
    save: CrButtonElement,
  };
}

export class SettingsProxyDialogElement extends CrLitElement {
  static get is() {
    return 'settings-proxy-dialog';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      settings_: {type: Object},
      error_: {type: Object},
      saving_: {type: Boolean},
    };
  }

  // Null until the browser process has answered.
  protected accessor settings_: ProxySettings|null = null;
  protected accessor error_: Partial<ProxySettingsError>|null = null;
  protected accessor saving_: boolean = false;

  override connectedCallback() {
    super.connectedCallback();
    SystemPageBrowserProxyImpl.getInstance().getProxySettings().then(
        settings => {
          // The protection is off without a proxy, and offered with a new one.
          if (!this.hasProxy_(settings.mode)) {
            settings.protectWebRtc = true;
          }
          this.settings_ = settings;
        });
    this.$.dialog.showModal();
  }

  private hasProxy_(mode: ProxyMode): boolean {
    return mode === 'fixed_servers' || mode === 'pac_script';
  }

  protected isProtectWebRtcShown_(): boolean {
    return !!this.settings_ && this.hasProxy_(this.settings_.mode);
  }

  private update_(change: Partial<ProxySettings>) {
    if (this.settings_) {
      this.settings_ = {...this.settings_, ...change};
      this.error_ = null;
    }
  }

  protected getErrorCode_(field: string): string {
    return this.error_?.field === field ? this.error_.code ?? '' : '';
  }

  protected getPacError_(): string {
    return this.getErrorCode_('pacUrl') &&
        loadTimeData.getString('proxyErrorPac');
  }

  protected getBypassError_(): string {
    return this.getErrorCode_('bypassList') &&
        loadTimeData.getStringF('proxyErrorBypass', this.error_?.detail ?? '');
  }

  protected isSocksV4NoteShown_(): boolean {
    return !!this.settings_?.socks.host && !this.settings_.socksV5;
  }

  protected isSocksV5NoteShown_(): boolean {
    return !!this.settings_?.socks.host && this.settings_.socksV5 &&
        !!this.settings_.socks.username;
  }

  protected onModeSelectedChanged_(e: CustomEvent<{value: string}>) {
    if (e.detail.value !== this.settings_?.mode) {
      this.update_({mode: e.detail.value as ProxyMode});
    }
  }

  protected onHttpServerChanged_(e: CustomEvent<{value: ProxyServer}>) {
    if (e.detail.value !== this.settings_?.http) {
      this.update_({http: e.detail.value});
    }
  }

  protected onHttpsServerChanged_(e: CustomEvent<{value: ProxyServer}>) {
    if (e.detail.value !== this.settings_?.https) {
      this.update_({https: e.detail.value});
    }
  }

  protected onSocksServerChanged_(e: CustomEvent<{value: ProxyServer}>) {
    if (e.detail.value !== this.settings_?.socks) {
      this.update_({socks: e.detail.value});
    }
  }

  protected onShareHttpCheckedChanged_(e: CustomEvent<{value: boolean}>) {
    if (e.detail.value !== this.settings_?.shareHttp) {
      this.update_({shareHttp: e.detail.value});
    }
  }

  protected onSocksVersionSelectedChanged_(e: CustomEvent<{value: string}>) {
    const socksV5 = e.detail.value === '5';
    if (this.settings_ && socksV5 !== this.settings_.socksV5) {
      this.update_({socksV5});
    }
  }

  protected onBypassListValueChanged_(e: CustomEvent<{value: string}>) {
    if (e.detail.value !== this.settings_?.bypassList) {
      this.update_({bypassList: e.detail.value});
    }
  }

  protected onPacUrlValueChanged_(e: CustomEvent<{value: string}>) {
    if (e.detail.value !== this.settings_?.pacUrl) {
      this.update_({pacUrl: e.detail.value});
    }
  }

  protected onProtectWebRtcCheckedChanged_(e: CustomEvent<{value: boolean}>) {
    if (e.detail.value !== this.settings_?.protectWebRtc) {
      this.update_({protectWebRtc: e.detail.value});
    }
  }

  protected onOpenSystemClick_() {
    SystemPageBrowserProxyImpl.getInstance().showProxySettings();
  }

  protected onCancelClick_() {
    this.$.dialog.cancel();
  }

  protected async onSaveClick_() {
    if (!this.settings_) {
      return;
    }
    this.saving_ = true;
    const error = await SystemPageBrowserProxyImpl.getInstance()
                      .setProxySettings(this.settings_);
    this.saving_ = false;
    if (error.field) {
      this.error_ = error;
      return;
    }
    this.$.dialog.close();
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'settings-proxy-dialog': SettingsProxyDialogElement;
  }
}

customElements.define(
    SettingsProxyDialogElement.is, SettingsProxyDialogElement);
