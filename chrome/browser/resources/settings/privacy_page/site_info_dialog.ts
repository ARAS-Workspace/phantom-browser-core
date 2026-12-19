// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

/**
 * @fileoverview 'settings-site-info-dialog' sets what sites read of this
 * computer in place of the real values.
 */

import 'chrome://resources/cr_elements/cr_button/cr_button.js';
import 'chrome://resources/cr_elements/cr_collapse/cr_collapse.js';
import 'chrome://resources/cr_elements/cr_dialog/cr_dialog.js';
import 'chrome://resources/cr_elements/cr_expand_button/cr_expand_button.js';
import 'chrome://resources/cr_elements/cr_input/cr_input.js';

import type {CrButtonElement} from 'chrome://resources/cr_elements/cr_button/cr_button.js';
import type {CrDialogElement} from 'chrome://resources/cr_elements/cr_dialog/cr_dialog.js';
import type {CrInputElement} from 'chrome://resources/cr_elements/cr_input/cr_input.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import {loadTimeData} from '../i18n_setup.js';

import type {SiteInfo, SiteInfoField, SiteInfoList} from './site_info_browser_proxy.js';
import {SiteInfoBrowserProxyImpl} from './site_info_browser_proxy.js';
import {getCss} from './site_info_dialog.css.js';
import {getHtml} from './site_info_dialog.html.js';
import type {SiteInfoValues} from './site_info_file.js';
import {createSiteInfoFile, getFileValues, parseSiteInfoFile, SITE_INFO_FILE_MAX_SIZE, SITE_INFO_FILE_NAME} from './site_info_file.js';

/** A text field of the dialog. Two of them can make up a field of the proxy. */
export interface SiteInfoInput {
  id: string;
  label: string;
  numeric?: boolean;
}

export interface SiteInfoItem {
  field: SiteInfoField;
  /** The text fields. A field without them is a list. */
  inputs?: SiteInfoInput[];
  /** What is between the texts of two inputs in the value. */
  separator?: string;
  label?: string;
  note?: string;
}

export interface SiteInfoGroup {
  id: string;
  title: string;
  items: SiteInfoItem[];
  note?: string;
  link?: {label: string, url: string};
}

const GROUPS: SiteInfoGroup[] = [
  {
    id: 'language',
    title: 'siteInfoGroupLanguage',
    items: [
      {
        field: 'timeZone',
        label: 'siteInfoTimeZone',
        note: 'siteInfoTimeZoneNote',
      },
      {
        field: 'formatLanguage',
        label: 'siteInfoFormatLanguage',
        note: 'siteInfoFormatLanguageNote',
      },
      {
        field: 'keyboardLayout',
        label: 'siteInfoKeyboardLayout',
        note: 'siteInfoKeyboardLayoutNote',
      },
    ],
    link: {label: 'siteInfoLanguagesLink', url: 'chrome://settings/languages'},
  },
  {
    id: 'system',
    title: 'siteInfoGroupSystem',
    items: [
      {
        field: 'osVersion',
        inputs: [{id: 'osVersion', label: 'siteInfoOsVersion'}],
        // <if expr="is_macosx">
        note: 'siteInfoOsVersionNote',
        // </if>
        // <if expr="not is_macosx">
        note: 'siteInfoOsVersionNoteLinux',
        // </if>
      },
      {
        field: 'architecture',
        label: 'siteInfoArchitecture',
        note: 'siteInfoArchitectureNote',
      },
    ],
  },
  {
    id: 'gpu',
    title: 'siteInfoGroupGpu',
    items: [
      {
        field: 'webglVendor',
        inputs: [{id: 'webglVendor', label: 'siteInfoWebglVendor'}],
      },
      {
        field: 'webglRenderer',
        inputs: [{id: 'webglRenderer', label: 'siteInfoWebglRenderer'}],
      },
      {
        field: 'webgpuVendor',
        inputs: [{id: 'webgpuVendor', label: 'siteInfoWebgpuVendor'}],
      },
      {
        field: 'webgpuArchitecture',
        inputs:
            [{id: 'webgpuArchitecture', label: 'siteInfoWebgpuArchitecture'}],
      },
    ],
    note: 'siteInfoGpuNote',
  },
  {
    id: 'processor',
    title: 'siteInfoGroupProcessor',
    items: [
      {
        field: 'hardwareConcurrency',
        inputs: [{
          id: 'hardwareConcurrency',
          label: 'siteInfoHardwareConcurrency',
          numeric: true,
        }],
        note: 'siteInfoHardwareConcurrencyNote',
      },
      {field: 'deviceMemory', label: 'siteInfoDeviceMemory'},
    ],
  },
  {
    id: 'screen',
    title: 'siteInfoGroupScreen',
    items: [
      {
        field: 'screenSize',
        inputs: [
          {id: 'screenWidth', label: 'siteInfoScreenWidth', numeric: true},
          {id: 'screenHeight', label: 'siteInfoScreenHeight', numeric: true},
        ],
        separator: 'x',
        note: 'siteInfoScreenSizeNote',
      },
      {
        field: 'screenBars',
        inputs:
            [{id: 'screenBars', label: 'siteInfoScreenBars', numeric: true}],
      },
    ],
    note: 'siteInfoScreenNote',
  },
  {
    id: 'storage',
    title: 'siteInfoGroupStorage',
    items: [{
      field: 'storageQuota',
      inputs:
          [{id: 'storageQuota', label: 'siteInfoStorageQuota', numeric: true}],
      note: 'siteInfoStorageQuotaNote',
    }],
  },
  {
    id: 'location',
    title: 'siteInfoGroupLocation',
    items: [{
      field: 'location',
      inputs: [
        {id: 'latitude', label: 'siteInfoLatitude'},
        {id: 'longitude', label: 'siteInfoLongitude'},
      ],
      separator: ';',
      note: 'siteInfoLocationNote',
    }],
  },
  {
    id: 'network',
    title: 'siteInfoGroupConnection',
    items: [{
      field: 'connection',
      label: 'siteInfoConnection',
      note: 'siteInfoConnectionNote',
    }],
  },
];

/** The import of a file. */
interface Import {
  fileName: string;
  /** The values of the dialog before and after it. */
  before: Record<SiteInfoField, string>;
  after: Record<SiteInfoField, string>;
  /** The fields that it emptied. */
  emptied: SiteInfoField[];
  /** The size of a screen with another scale than this one. */
  otherScreenSize: string;
}

const ERRORS: Partial<Record<SiteInfoField, string>> = {
  osVersion: 'siteInfoErrorOsVersion',
  webglVendor: 'siteInfoErrorWebgl',
  webglRenderer: 'siteInfoErrorWebgl',
  webgpuVendor: 'siteInfoErrorWebgpu',
  webgpuArchitecture: 'siteInfoErrorWebgpu',
  screenSize: 'siteInfoErrorScreenSize',
  location: 'siteInfoErrorLocation',
};

/**
 * The two numbers of a text such as "41.0082, 28.9784", which maps give. Null
 * for another text. A comma without a space can be a decimal one.
 */
function splitPair(text: string): [string, string]|null {
  const match = /^(\S*\d),?\s+(\S*\d)$/.exec(text) ||
      /^([^\s,]+\.\d+),([^\s,]+\.\d+)$/.exec(text);
  return match && [match[1], match[2]];
}

/** Whether the entry is one of the first two or a language that Intl has. */
function hasFormats({value}: {value: string}): boolean {
  return !value || value === 'first' ||
      Intl.DateTimeFormat.supportedLocalesOf(value).length > 0;
}

/** The real names of the GPU, which this page has as it is not a site. */
async function getGpuNames(): Promise<Record<string, string>> {
  const texts: Record<string, string> = {};
  const gl = new OffscreenCanvas(1, 1).getContext('webgl');
  const info = gl?.getExtension('WEBGL_debug_renderer_info');
  if (gl && info) {
    texts['webglVendor'] = gl.getParameter(info.UNMASKED_VENDOR_WEBGL);
    texts['webglRenderer'] = gl.getParameter(info.UNMASKED_RENDERER_WEBGL);
    gl.getExtension('WEBGL_lose_context')?.loseContext();
  }
  const gpu =
      (navigator as unknown as {
        gpu?: {
          requestAdapter():
              Promise<{info: {vendor: string, architecture: string}}|null>,
        },
      }).gpu;
  const adapter = await gpu?.requestAdapter().catch(() => null);
  if (adapter) {
    texts['webgpuVendor'] = adapter.info.vendor;
    texts['webgpuArchitecture'] = adapter.info.architecture;
  }
  return texts;
}

export interface SettingsSiteInfoDialogElement {
  $: {
    dialog: CrDialogElement,
    file: HTMLInputElement,
    reset: CrButtonElement,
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
      initialGroup: {type: String},
      info_: {type: Object},
      refused_: {type: Array},
      expanded_: {type: Object},
      realTexts_: {type: Object},
      import_: {type: Object},
      importError_: {type: String},
    };
  }

  /** The id of the group that is open at first. */
  accessor initialGroup: string = 'language';

  // Null until the browser process has answered.
  protected accessor info_: SiteInfo|null = null;
  // The values that the browser process has.
  private savedValues_: SiteInfoValues = {};
  protected accessor refused_: SiteInfoField[] = [];
  protected accessor expanded_: Record<string, boolean> = {};
  // The real values by the id of an input.
  protected accessor realTexts_: Record<string, string> = {
    hardwareConcurrency: String(navigator.hardwareConcurrency),
    screenWidth: String(screen.width),
    screenHeight: String(screen.height),
    screenBars: String(screen.height - screen.availHeight),
    storageQuota: '10240',
  };

  // The last import, until the user empties the fields.
  protected accessor import_: Import|null = null;
  // The error about a file after it, which changed nothing.
  protected accessor importError_: string = '';

  override connectedCallback() {
    super.connectedCallback();
    this.expanded_ = {[this.initialGroup]: true};
    SiteInfoBrowserProxyImpl.getInstance().getSiteInfo().then(info => {
      info.options.formatLanguage =
          info.options.formatLanguage.filter(hasFormats);
      this.realTexts_ = {...this.realTexts_, osVersion: info.osVersion};
      this.info_ = info;
      this.savedValues_ = info.values;
    });
    getGpuNames().then(names => {
      this.realTexts_ = {...this.realTexts_, ...names};
    });
    this.$.dialog.showModal();
  }

  protected getGroups_(): SiteInfoGroup[] {
    return GROUPS;
  }

  protected getText_(name: string): string {
    return loadTimeData.getString(name);
  }

  protected isChanged_(group: SiteInfoGroup): boolean {
    return group.items.some(item => !!this.info_!.values[item.field]);
  }

  protected getOptions_(item: SiteInfoItem) {
    return this.info_!.options[item.field as SiteInfoList];
  }

  /** The text of the input `index` of a field. */
  protected getInputText_(item: SiteInfoItem, index: number): string {
    const value = this.info_!.values[item.field];
    return item.separator ? value.split(item.separator)[index] || '' : value;
  }

  protected isRefused_(item: SiteInfoItem): boolean {
    return this.refused_.includes(item.field);
  }

  protected getError_(item: SiteInfoItem): string {
    const limits = this.info_!.limits[item.field];
    const name = ERRORS[item.field] || 'siteInfoErrorRange';
    return limits ? loadTimeData.getStringF(name, ...limits) :
                    loadTimeData.getString(name);
  }

  /** What a screen reader says after the label. */
  protected getDescription_(item: SiteInfoItem): string {
    if (this.isRefused_(item)) {
      return this.getError_(item);
    }
    return item.note ? this.getText_(item.note) : '';
  }

  /** Whether the window does not fit on the screen that sites get. */
  private isWindowTooLarge_(): boolean {
    const [width, height] =
        this.info_!.values.screenSize.split('x').map(Number);
    return !!width && !!height &&
        (window.outerWidth > width || window.outerHeight > height);
  }

  /** Whether a part of the names of the GPU is chosen and another is real. */
  private isGpuMixed_(): boolean {
    const {values} = this.info_!;
    const fields = GROUPS.find(group => group.id === 'gpu')!.items
                       .map(item => item.field)
                       .filter(field => values[field] || this.realTexts_[field]);
    const chosen = fields.filter(field => values[field]);
    return chosen.length > 0 && chosen.length < fields.length;
  }

  /** The name of the text about a problem of the group. Empty without one. */
  protected getWarning_(group: SiteInfoGroup): string {
    if (group.id === 'screen' && this.isWindowTooLarge_()) {
      return 'siteInfoScreenWarning';
    }
    if (group.id === 'gpu' && this.isGpuMixed_()) {
      return 'siteInfoGpuWarning';
    }
    return '';
  }

  private expand_(groups: SiteInfoGroup[]) {
    this.expanded_ = {
      ...this.expanded_,
      ...Object.fromEntries(groups.map(group => [group.id, true])),
    };
  }

  private setValue_(field: SiteInfoField, value: string) {
    this.info_ = {
      ...this.info_!,
      values: {...this.info_!.values, [field]: value},
    };
    this.refused_ = this.refused_.filter(other => other !== field);
  }

  protected onExpandedChanged_(e: CustomEvent<{value: boolean}>) {
    const id = (e.currentTarget as HTMLElement).dataset['group']!;
    this.expanded_ = {...this.expanded_, [id]: e.detail.value};
  }

  protected onSelectChange_(e: Event) {
    const select = e.target as HTMLSelectElement;
    this.setValue_(select.dataset['field'] as SiteInfoField, select.value);
  }

  protected onInputValueChanged_(e: CustomEvent<{value: string}>) {
    const input = e.target as CrInputElement;
    const field = input.dataset['field'] as SiteInfoField;
    const item =
        GROUPS.flatMap(group => group.items).find(i => i.field === field)!;
    const texts = item.inputs!.map(
        ({id}, index) => id === input.id ? e.detail.value.trim() :
                                           this.getInputText_(item, index));
    const value =
        texts.some(text => !!text) ? texts.join(item.separator || '') : '';
    if (value !== this.info_!.values[field]) {
      this.setValue_(field, value);
    }
  }

  /** Fills both fields of the location from a text in one of them. */
  private splitLocation_() {
    const [latitude, longitude] = ['latitude', 'longitude'].map(
        id => this.shadowRoot.querySelector<CrInputElement>(`#${id}`)!);
    const pair = splitPair(latitude.value.trim()) ||
        splitPair(longitude.value.trim());
    if (pair) {
      this.setValue_('location', pair.join(';'));
      latitude.value = pair[0];
      longitude.value = pair[1];
    }
  }

  protected onInputChange_() {
    this.splitLocation_();
  }

  /** The labels of the given fields in a list for a text. */
  private getLabels_(fields: SiteInfoField[]): string {
    const labels =
        GROUPS.flatMap(group => group.items)
            .filter(item => fields.includes(item.field))
            .flatMap(
                item => item.inputs ? item.inputs.map(input => input.label) :
                                      [item.label!])
            .map(name => this.getText_(name));
    const language = document.documentElement.lang || undefined;
    return new Intl.ListFormat(language).format(labels);
  }

  /** The name of a type of computer, such as "macOS ARM". */
  private getComputer_({system, processor}: {
    system: string,
    processor: string,
  }): string {
    const option =
        this.info_!.options.architecture.find(({value}) => value === processor);
    return `${system} ${option ? option.name : processor}`;
  }

  /** Whether a field that is in the file has a value. */
  protected canExport_(): boolean {
    return Object.values(getFileValues(this.info_!.values))
        .some(value => !!value);
  }

  protected async onExportClick_() {
    this.importError_ = '';
    const {values, refused} =
        await SiteInfoBrowserProxyImpl.getInstance().checkSiteInfo(
            getFileValues(this.info_!.values));
    if (refused.length > 0) {
      this.showRefused_(refused);
      return;
    }
    const url = URL.createObjectURL(new Blob(
        [createSiteInfoFile(this.info_!, values)], {type: 'application/json'}));
    const link = document.createElement('a');
    link.href = url;
    link.download = SITE_INFO_FILE_NAME;
    link.click();
    URL.revokeObjectURL(url);
  }

  protected onImportClick_() {
    this.$.file.click();
  }

  protected async onFileChange_() {
    const file = this.$.file.files![0];
    if (!file) {
      return;
    }
    // A text that is not a file of this dialog stands for one that is too large
    // or that the system does not read.
    const text = file.size > SITE_INFO_FILE_MAX_SIZE ?
        '' :
        await file.text().catch(() => '');
    // The same file can be chosen again.
    this.$.file.value = '';
    // A screen reader tells the same error again if it was away in between.
    this.importError_ = '';
    await this.updateComplete;
    this.importError_ = await this.importText_(text, file.name);
  }

  /**
   * Fills the fields from the text of a file. Resolves with an error for a file
   * that changes nothing.
   */
  private async importText_(text: string, fileName: string): Promise<string> {
    const info = this.info_!;
    const file =
        parseSiteInfoFile(text, Object.keys(info.values) as SiteInfoField[]);
    if (!file) {
      return this.getText_('siteInfoImportErrorFile');
    }
    if (file.system !== info.system || file.processor !== info.processor) {
      return loadTimeData.getStringF(
          'siteInfoImportErrorComputer', this.getComputer_(file),
          this.getComputer_(info));
    }
    const {values, refused} =
        await SiteInfoBrowserProxyImpl.getInstance().checkSiteInfo(file.values);
    // A list cannot show a value that it does not have.
    const isMissing = (field: SiteInfoField) => {
      const options = info.options[field as SiteInfoList];
      return !!options && !options.some(({value}) => value === values[field]);
    };
    const bad = [
      ...refused,
      ...(Object.keys(values) as SiteInfoField[]).filter(isMissing),
    ];
    if (bad.length > 0) {
      return loadTimeData.getStringF(
          'siteInfoImportErrorValues', this.getLabels_(bad));
    }
    // A file takes the place of the one before it. Their values do not mix, and
    // undo goes back to what was there before both.
    const before =
        this.canUndoImport_() ? this.import_!.before : this.info_!.values;
    const after = {...before, ...values};
    this.info_ = {...this.info_!, values: after};
    this.refused_ = [];
    this.import_ = {
      fileName,
      before,
      after,
      emptied: (Object.keys(before) as SiteInfoField[])
                   .filter(field => before[field] && !after[field]),
      otherScreenSize:
          file.scale && file.scale !== info.scale && values.screenSize || '',
    };
    // The titles of the groups show what changed.
    this.expanded_ = {};
    this.expand_(GROUPS.filter(group => !!this.getWarning_(group)));
    return '';
  }

  /** The texts about the last import, as far as the fields still have it. */
  protected getImportTexts_(): string[] {
    if (!this.import_) {
      return [];
    }
    const {fileName, emptied, otherScreenSize} = this.import_;
    const {values} = this.info_!;
    const empty = emptied.filter(field => !values[field]);
    // The name of the file can have another direction than the text.
    const texts = [loadTimeData.getStringF(
        'siteInfoImported', `\u2068${fileName}\u2069`)];
    if (empty.length > 0) {
      texts.push(loadTimeData.getStringF(
          'siteInfoImportedReal', this.getLabels_(empty)));
    }
    if (otherScreenSize && values.screenSize === otherScreenSize) {
      texts.push(this.getText_('siteInfoImportedScale'));
    }
    return texts;
  }

  /** Whether the fields have the values of the last import as they were. */
  protected canUndoImport_(): boolean {
    return !!this.import_ && this.info_!.values === this.import_.after;
  }

  protected onUndoImportClick_() {
    this.info_ = {...this.info_!, values: this.import_!.before};
    this.import_ = null;
    this.importError_ = '';
    this.refused_ = [];
    // The button that had the focus is not there any longer.
    this.shadowRoot.querySelector<HTMLElement>('#import')!.focus();
  }

  protected onResetClick_() {
    const values = {...this.info_!.values};
    for (const field of Object.keys(values) as SiteInfoField[]) {
      values[field] = '';
    }
    this.info_ = {...this.info_!, values};
    this.refused_ = [];
    this.import_ = null;
    this.importError_ = '';
  }

  protected onCancelClick_() {
    this.$.dialog.cancel();
  }

  protected async onSaveClick_() {
    // The Enter key gets here ahead of the change event of the field.
    this.splitLocation_();
    // Another window can have saved the other fields.
    const values = this.info_!.values;
    const changed = (Object.keys(values) as SiteInfoField[])
                        .filter(f => values[f] !== this.savedValues_[f]);
    const refused = await SiteInfoBrowserProxyImpl.getInstance().setSiteInfo(
        Object.fromEntries(changed.map(field => [field, values[field]])));
    if (refused.length === 0) {
      this.$.dialog.close();
      return;
    }
    this.showRefused_(refused);
  }

  /** Shows the error of each field and goes to the first one. */
  private async showRefused_(refused: SiteInfoField[]) {
    this.refused_ = refused;
    const isRefused = (item: SiteInfoItem) => this.isRefused_(item);
    const groups = GROUPS.filter(group => group.items.some(isRefused));
    this.expand_(groups);
    await this.updateComplete;
    const first = groups[0].items.find(isRefused)!;
    const id = first.inputs ? first.inputs[0].id : first.field;
    this.shadowRoot.querySelector<HTMLElement>(`#${id}`)!.focus();
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'settings-site-info-dialog': SettingsSiteInfoDialogElement;
  }
}

customElements.define(
    SettingsSiteInfoDialogElement.is, SettingsSiteInfoDialogElement);
