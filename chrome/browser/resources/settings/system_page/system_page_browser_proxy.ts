// Copyright 2016 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

/** @fileoverview Handles interprocess communication for the system page. */

// clang-format on
import {sendWithPromise} from 'chrome://resources/js/cr.js';

import {loadTimeData} from '../i18n_setup.js';
// clang-format off

/** The modes of the `proxy` pref. */
export type ProxyMode =
    'direct'|'auto_detect'|'pac_script'|'fixed_servers'|'system';

export interface ProxyServer {
  host: string;
  port: number;
  username: string;
  /** Set when the user typed a password. */
  password?: string;
  /** Whether the browser has a password for this server. */
  hasPassword: boolean;
  /** False if the password ends with the session. */
  passwordKept: boolean;
}

/** The fields of the proxy dialog. */
export interface ProxySettings {
  mode: ProxyMode;
  http: ProxyServer;
  https: ProxyServer;
  socks: ProxyServer;
  shareHttp: boolean;
  socksV5: boolean;
  bypassList: string;
  pacUrl: string;
  protectWebRtc: boolean;
}

/** The field that cannot be used, and the part of the input that is wrong. */
export interface ProxySettingsError {
  field: string;
  code: string;
  detail: string;
}

export interface SystemPageBrowserProxy {
  /** Shows the native system proxy settings. */
  showProxySettings(): void;

  getProxySettings(): Promise<ProxySettings>;

  /** Resolves with an empty object when the settings are in effect. */
  setProxySettings(settings: ProxySettings):
      Promise<Partial<ProxySettingsError>>;

  /**
   * @return Whether hardware acceleration was enabled when the user
   *     started Chrome.
   */
  wasHardwareAccelerationEnabledAtStartup(): boolean;
}

export class SystemPageBrowserProxyImpl implements SystemPageBrowserProxy {
  showProxySettings() {
    chrome.send('showProxySettings');
  }

  getProxySettings() {
    return sendWithPromise<ProxySettings>('getProxySettings');
  }

  setProxySettings(settings: ProxySettings) {
    return sendWithPromise<Partial<ProxySettingsError>>(
        'setProxySettings', settings);
  }

  wasHardwareAccelerationEnabledAtStartup() {
    return loadTimeData.getBoolean('hardwareAccelerationEnabledAtStartup');
  }

  static getInstance(): SystemPageBrowserProxy {
    return instance || (instance = new SystemPageBrowserProxyImpl());
  }

  static setInstance(obj: SystemPageBrowserProxy) {
    instance = obj;
  }
}

let instance: SystemPageBrowserProxy|null = null;
