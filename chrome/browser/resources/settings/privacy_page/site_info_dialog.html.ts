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
      <div id="fileButtons">
        <cr-button id="import" @click="${this.onImportClick_}">
          $i18n{siteInfoImport}
        </cr-button>
        <cr-button id="export" @click="${this.onExportClick_}"
            ?disabled="${!this.canExport_()}">
          $i18n{siteInfoExport}
        </cr-button>
      </div>
      <div class="note">$i18n{siteInfoFileNote}</div>
      <div id="importError" role="alert">
        ${this.importError_ ? html`
          <div class="error">${this.importError_}</div>
        ` : ''}
      </div>
      <div id="importStatus" role="status">
        ${this.getImportTexts_().map(text => html`
          <div class="note warning">${text}</div>
        `)}
      </div>
      <cr-button id="undoImport" ?hidden="${!this.canUndoImport_()}"
          @click="${this.onUndoImportClick_}">
        $i18n{siteInfoUndoImport}
      </cr-button>
      ${this.getGroups_().map(group => html`
        <cr-expand-button class="group" data-group="${group.id}"
            ?expanded="${this.expanded_[group.id]}"
            @expanded-changed="${this.onExpandedChanged_}">
          <div class="group-title">
            <span>${this.getText_(group.title)}</span>
            <span class="changed" ?hidden="${!this.isChanged_(group)}">
              $i18n{siteInfoChanged}
            </span>
          </div>
        </cr-expand-button>
        <cr-collapse id="${group.id}"
            ?opened="${this.expanded_[group.id]}">
          ${group.items.map(item => html`
            <div class="item">
              ${item.inputs ? html`
                <div class="inputs">
                  ${item.inputs.map((input, index) => html`
                    <cr-input id="${input.id}" data-field="${item.field}"
                        label="${this.getText_(input.label)}" spellcheck="false"
                        inputmode="${input.numeric ? 'numeric' : 'text'}"
                        .value="${this.getInputText_(item, index)}"
                        placeholder="${this.realTexts_[input.id] || ''}"
                        @value-changed="${this.onInputValueChanged_}"
                        @change="${this.onInputChange_}"
                        .ariaDescription="${this.getDescription_(item)}"
                        ?invalid="${this.isRefused_(item)}">
                    </cr-input>
                  `)}
                </div>
                <div class="error" ?hidden="${!this.isRefused_(item)}">
                  ${this.isRefused_(item) ? this.getError_(item) : ''}
                </div>
              ` : html`
                <label class="cr-form-field-label" for="${item.field}">${this.getText_(item.label!)}</label>
                <select id="${item.field}" class="md-select" data-field="${item.field}"
                    aria-description="${this.getDescription_(item)}"
                    @change="${this.onSelectChange_}">
                  ${this.getOptions_(item).map(option => html`
                    <option value="${option.value}"
                        .selected="${option.value === this.info_!.values[item.field]}">
                      ${option.name}
                    </option>
                  `)}
                </select>
              `}
              ${item.note ? html`
                <div class="note">${this.getText_(item.note)}</div>
              ` : ''}
            </div>
          `)}
          ${this.getWarning_(group) ? html`
            <div id="${group.id}Warning" class="note warning">
              ${this.getText_(this.getWarning_(group))}
            </div>
          ` : ''}
          ${group.note ? html`
            <div class="note">${this.getText_(group.note)}</div>
          ` : ''}
          ${group.link ? html`
            <a class="note" href="${group.link.url}" target="_blank">
              ${this.getText_(group.link.label)}
            </a>
          ` : ''}
        </cr-collapse>
      `)}
      <div id="limit" class="note">$i18n{siteInfoLimit}</div>
    ` : ''}
    <input id="file" type="file" accept=".json,application/json" hidden
        @change="${this.onFileChange_}">
  </div>
  <div slot="button-container">
    <cr-button id="reset" @click="${this.onResetClick_}"
        ?disabled="${!this.info_}">$i18n{siteInfoReset}</cr-button>
    <cr-button id="cancel" class="cancel-button"
        @click="${this.onCancelClick_}">$i18n{cancel}</cr-button>
    <cr-button id="save" class="action-button" @click="${this.onSaveClick_}"
        ?disabled="${!this.info_}">$i18n{save}</cr-button>
  </div>
</cr-dialog>
<!--_html_template_end_-->`;
  // clang-format on
}
