// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

/**
 * @fileoverview 'settings-proxy-server-input' has the fields for one proxy
 * server of the proxy dialog: the address, the port, and the username and the
 * password if the proxy can have them.
 */

import 'chrome://resources/cr_elements/cr_input/cr_input.js';

import type {CrInputElement} from 'chrome://resources/cr_elements/cr_input/cr_input.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import {loadTimeData} from '../i18n_setup.js';

import {getCss} from './proxy_server_input.css.js';
import {getHtml} from './proxy_server_input.html.js';
import type {ProxyServer} from './system_page_browser_proxy.js';

export interface SettingsProxyServerInputElement {
  $: {
    host: CrInputElement,
    port: CrInputElement,
  };
}

export class SettingsProxyServerInputElement extends CrLitElement {
  static get is() {
    return 'settings-proxy-server-input';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      label: {type: String},
      server: {type: Object},
      supportsCredentials: {type: Boolean},
      errorCode: {type: String},
    };
  }

  accessor label: string = '';
  accessor server: ProxyServer = {
    host: '',
    port: 0,
    username: '',
    hasPassword: false,
    passwordKept: true,
  };
  accessor supportsCredentials: boolean = false;
  // The code of ProxySettingsError, or empty.
  accessor errorCode: string = '';

  protected getHostError_(): string {
    switch (this.errorCode) {
      case 'host':
        return loadTimeData.getString('proxyErrorHost');
      case 'noServer':
        return loadTimeData.getString('proxyErrorNoServer');
      case 'httpUncovered':
        return loadTimeData.getString('proxyErrorHttpUncovered');
      case 'httpsUncovered':
        return loadTimeData.getString('proxyErrorHttpsUncovered');
      default:
        return '';
    }
  }

  protected getPortError_(): string {
    return this.errorCode === 'port' ?
        loadTimeData.getString('proxyErrorPort') :
        '';
  }

  protected getCredentialsError_(): string {
    return this.errorCode === 'credentials' ?
        loadTimeData.getString('proxyErrorCredentials') :
        '';
  }

  protected getPort_(): string {
    return this.server.port ? String(this.server.port) : '';
  }

  protected getPasswordPlaceholder_(): string {
    return this.server.hasPassword ?
        loadTimeData.getString('proxyPasswordStored') :
        '';
  }

  // The event goes out at once and not with the next update: until then the
  // dialog would hand its old value down again, for example when another field
  // changes at the same time.
  private update_(change: Partial<ProxyServer>) {
    this.server = {...this.server, ...change};
    this.fire('server-changed', {value: this.server});
  }

  // A stored password belongs to one server, so another address has none.
  protected onHostValueChanged_(e: CustomEvent<{value: string}>) {
    if (e.detail.value !== this.server.host) {
      this.update_(
          {host: e.detail.value, hasPassword: false, passwordKept: true});
    }
  }

  protected onPortValueChanged_(e: CustomEvent<{value: string}>) {
    const port = Number.parseInt(e.detail.value, 10) || 0;
    if (port !== this.server.port) {
      this.update_({port, hasPassword: false, passwordKept: true});
    }
  }

  protected onUsernameValueChanged_(e: CustomEvent<{value: string}>) {
    if (e.detail.value !== this.server.username) {
      this.update_({username: e.detail.value});
    }
  }

  // An untouched field sends no password, and the stored one stays in use.
  protected onPasswordValueChanged_(e: CustomEvent<{value: string}>) {
    if (e.detail.value !== (this.server.password ?? '')) {
      this.update_({password: e.detail.value});
    }
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'settings-proxy-server-input': SettingsProxyServerInputElement;
  }
}

customElements.define(
    SettingsProxyServerInputElement.is, SettingsProxyServerInputElement);
