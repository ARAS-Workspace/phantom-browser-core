// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

/**
 * @fileoverview 'settings-site-info-dialog' sets what sites read of this
 * computer without a permission.
 */

import 'chrome://resources/cr_elements/cr_button/cr_button.js';
import 'chrome://resources/cr_elements/cr_dialog/cr_dialog.js';

import type {CrButtonElement} from 'chrome://resources/cr_elements/cr_button/cr_button.js';
import type {CrDialogElement} from 'chrome://resources/cr_elements/cr_dialog/cr_dialog.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import {loadTimeData} from '../i18n_setup.js';

import type {SiteInfo, SiteInfoChoice, SiteInfoSetting} from './site_info_browser_proxy.js';
import {SiteInfoBrowserProxyImpl} from './site_info_browser_proxy.js';
import {getCss} from './site_info_dialog.css.js';
import {getHtml} from './site_info_dialog.html.js';

// The settings, and the names of the label and the note of each.
const SETTINGS: Array<[SiteInfoSetting, string]> = [
  ['timeZone', 'siteInfoTimeZone'],
  ['formatLanguage', 'siteInfoFormatLanguage'],
  ['keyboardLayout', 'siteInfoKeyboardLayout'],
  ['osVersion', 'siteInfoOsVersion'],
];

/** Whether the entry is one of the first two or a language that Intl has. */
function hasFormats({value}: {value: string}): boolean {
  return !value || value === 'first' ||
      Intl.DateTimeFormat.supportedLocalesOf(value).length > 0;
}

interface SiteInfoItem extends SiteInfoChoice {
  setting: SiteInfoSetting;
  label: string;
  note: string;
}

export interface SettingsSiteInfoDialogElement {
  $: {
    dialog: CrDialogElement,
    save: CrButtonElement,
  };
}

export class SettingsSiteInfoDialogElement extends CrLitElement {
  static get is() {
    return 'settings-site-info-dialog';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      info_: {type: Object},
    };
  }

  // Null until the browser process has answered.
  protected accessor info_: SiteInfo|null = null;

  override connectedCallback() {
    super.connectedCallback();
    SiteInfoBrowserProxyImpl.getInstance().getSiteInfo().then(info => {
      info.formatLanguage.options =
          info.formatLanguage.options.filter(hasFormats);
      this.info_ = info;
    });
    this.$.dialog.showModal();
  }

  protected getItems_(): SiteInfoItem[] {
    return SETTINGS
        .map(([setting, label]) => ({
               setting,
               label: loadTimeData.getString(label),
               note: loadTimeData.getString(`${label}Note`),
               ...this.info_![setting],
             }))
        .filter(item => item.options.length > 0);
  }

  protected onSelectChange_(e: Event) {
    const select = e.target as HTMLSelectElement;
    const setting = select.dataset['setting'] as SiteInfoSetting;
    this.info_ = {
      ...this.info_!,
      [setting]: {...this.info_![setting], value: select.value},
    };
  }

  protected onCancelClick_() {
    this.$.dialog.cancel();
  }

  protected onSaveClick_() {
    if (!this.info_) {
      return;
    }
    const {timeZone, formatLanguage, keyboardLayout, osVersion} = this.info_;
    SiteInfoBrowserProxyImpl.getInstance().setSiteInfo({
      timeZone: timeZone.value,
      formatLanguage: formatLanguage.value,
      keyboardLayout: keyboardLayout.value,
      osVersion: osVersion.value,
    });
    this.$.dialog.close();
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'settings-site-info-dialog': SettingsSiteInfoDialogElement;
  }
}

customElements.define(
    SettingsSiteInfoDialogElement.is, SettingsSiteInfoDialogElement);
