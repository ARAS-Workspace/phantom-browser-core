// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

/** @fileoverview Handles interprocess communication for the site info. */

import {sendWithPromise} from 'chrome://resources/js/cr.js';

export type SiteInfoSetting =
    'timeZone'|'formatLanguage'|'keyboardLayout'|'osVersion';

export interface SiteInfoChoice {
  /** Empty for the real value of the computer. */
  value: string;
  /** The real value is the first one. Empty where sites do not get it. */
  options: Array<{value: string, name: string}>;
}

export type SiteInfo = Record<SiteInfoSetting, SiteInfoChoice>;

export interface SiteInfoBrowserProxy {
  getSiteInfo(): Promise<SiteInfo>;
  setSiteInfo(values: Record<SiteInfoSetting, string>): void;
}

export class SiteInfoBrowserProxyImpl implements SiteInfoBrowserProxy {
  getSiteInfo() {
    return sendWithPromise<SiteInfo>('getSiteInfo');
  }

  setSiteInfo(values: Record<SiteInfoSetting, string>) {
    chrome.send('setSiteInfo', [values]);
  }

  static getInstance(): SiteInfoBrowserProxy {
    return instance || (instance = new SiteInfoBrowserProxyImpl());
  }

  static setInstance(obj: SiteInfoBrowserProxy) {
    instance = obj;
  }
}

let instance: SiteInfoBrowserProxy|null = null;
