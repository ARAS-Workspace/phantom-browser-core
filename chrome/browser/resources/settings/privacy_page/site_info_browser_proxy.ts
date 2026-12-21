// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

/** @fileoverview Handles interprocess communication for the site info. */

import {sendWithPromise} from 'chrome://resources/js/cr.js';

/** The fields with a list of values. */
export type SiteInfoList = 'timeZone'|'formatLanguage'|'keyboardLayout'|
    'architecture'|'deviceMemory'|'connection';

export type SiteInfoField = SiteInfoList|'osVersion'|'webglVendor'|
    'webglRenderer'|'webgpuVendor'|'webgpuArchitecture'|'hardwareConcurrency'|
    'screenSize'|'screenBars'|'storageQuota'|'location';

export interface SiteInfoOption {
  value: string;
  name: string;
}

export interface SiteInfo {
  /** An empty text is the real value of the computer. */
  values: Record<SiteInfoField, string>;
  /** The real value is the first one. */
  options: Record<SiteInfoList, SiteInfoOption[]>;
  /** The smallest and the largest number. */
  limits: Partial<Record<SiteInfoField, [number, number]>>;
  /** The real version of the system. Empty on Linux. */
  osVersion: string;
  /** The real system, such as "macOS", and processor, such as "arm". */
  system: string;
  processor: string;
  /** The scale of the display. */
  scale: number;
}

export interface CheckedSiteInfo {
  /** The accepted fields in the form that is saved. */
  values: Partial<Record<SiteInfoField, string>>;
  /** The fields that do not take their text. */
  refused: SiteInfoField[];
}

export interface SiteInfoBrowserProxy {
  getSiteInfo(): Promise<SiteInfo>;

  /** Checks the given fields as setSiteInfo() does. Saves nothing. */
  checkSiteInfo(values: Partial<Record<SiteInfoField, string>>):
      Promise<CheckedSiteInfo>;

  /**
   * Saves the given fields. Resolves with the ones that do not take their text.
   * Nothing is saved if there is one.
   */
  setSiteInfo(values: Partial<Record<SiteInfoField, string>>):
      Promise<SiteInfoField[]>;

  /**
   * The number of fields that have a text. The event 'site-info-changed-count'
   * brings each new one.
   */
  getChangedCount(): Promise<number>;
}

export class SiteInfoBrowserProxyImpl implements SiteInfoBrowserProxy {
  getSiteInfo() {
    return sendWithPromise<SiteInfo>('getSiteInfo');
  }

  checkSiteInfo(values: Partial<Record<SiteInfoField, string>>) {
    return sendWithPromise<CheckedSiteInfo>('checkSiteInfo', values);
  }

  setSiteInfo(values: Partial<Record<SiteInfoField, string>>) {
    return sendWithPromise<SiteInfoField[]>('setSiteInfo', values);
  }

  getChangedCount() {
    return sendWithPromise<number>('getSiteInfoChangedCount');
  }

  static getInstance(): SiteInfoBrowserProxy {
    return instance || (instance = new SiteInfoBrowserProxyImpl());
  }

  static setInstance(obj: SiteInfoBrowserProxy) {
    instance = obj;
  }
}

let instance: SiteInfoBrowserProxy|null = null;
