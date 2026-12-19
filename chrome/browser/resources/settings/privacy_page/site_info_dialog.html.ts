// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {SettingsSiteInfoDialogElement} from './site_info_dialog.js';

export function getHtml(this: SettingsSiteInfoDialogElement) {
  // clang-format off
  return html`<!--_html_template_start_-->
<cr-dialog id="dialog" close-text="$i18n{close}">
  <div slot="title">$i18n{siteInfoTitle}</div>
  <div slot="body">
    <div>$i18n{siteInfoIntro}</div>
    ${this.info_ ? html`
      ${this.getItems_().map(item => html`
        <div class="item">
          <label for="${item.setting}">${item.label}</label>
          <select id="${item.setting}" class="md-select"
              data-setting="${item.setting}"
              @change="${this.onSelectChange_}">
            ${item.options.map(option => html`
              <option value="${option.value}"
                  ?selected="${option.value === item.value}">
                ${option.name}
              </option>
            `)}
          </select>
          <div class="note">${item.note}</div>
        </div>
      `)}
      <div id="limit" class="note">$i18n{siteInfoLimit}</div>
    ` : ''}
  </div>
  <div slot="button-container">
    <cr-button id="cancel" class="cancel-button"
        @click="${this.onCancelClick_}">$i18n{cancel}</cr-button>
    <cr-button id="save" class="action-button" @click="${this.onSaveClick_}"
        ?disabled="${!this.info_}">$i18n{save}</cr-button>
  </div>
</cr-dialog>
<!--_html_template_end_-->`;
  // clang-format on
}
