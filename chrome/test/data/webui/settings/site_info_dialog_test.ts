// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import 'chrome://settings/lazy_load.js';

import type {CrInputElement, SettingsSiteInfoDialogElement, SiteInfo, SiteInfoBrowserProxy, SiteInfoField} from 'chrome://settings/lazy_load.js';
import {SiteInfoBrowserProxyImpl} from 'chrome://settings/lazy_load.js';
import type {SettingsPrivacyPageElement} from 'chrome://settings/settings.js';
import {CrSettingsPrefs, loadTimeData} from 'chrome://settings/settings.js';
import {webUIListenerCallback} from 'chrome://resources/js/cr.js';
import {assertDeepEquals, assertEquals, assertFalse, assertTrue} from 'chrome://webui-test/chai_assert.js';
import {flushTasks} from 'chrome://webui-test/polymer_test_util.js';
import {TestBrowserProxy} from 'chrome://webui-test/test_browser_proxy.js';
import {eventToPromise, isVisible, microtasksFinished} from 'chrome://webui-test/test_util.js';

const REAL = {
  value: '',
  name: 'Real',
};

const EMPTY: Record<SiteInfoField, string> = {
  timeZone: '',
  formatLanguage: '',
  keyboardLayout: '',
  osVersion: '',
  architecture: '',
  webglVendor: '',
  webglRenderer: '',
  webgpuVendor: '',
  webgpuArchitecture: '',
  hardwareConcurrency: '',
  deviceMemory: '',
  screenSize: '',
  screenBars: '',
  storageQuota: '',
  location: '',
  connection: '',
};

class TestSiteInfoBrowserProxy extends TestBrowserProxy implements
    SiteInfoBrowserProxy {
  refused: SiteInfoField[] = [];
  refusedByCheck: SiteInfoField[] = [];
  changedCount = 0;
  info: SiteInfo = {
    values: {...EMPTY},
    options: {
      timeZone:
          [
            REAL,
            {value: 'UTC', name: 'UTC'},
            {value: 'America/New_York', name: 'America/New York (UTC-05:00)'},
          ],
      formatLanguage:
          [
            REAL,
            {value: 'first', name: 'First language'},
            {value: 'de', name: 'German'},
            {value: 'eo', name: 'Esperanto'},
          ],
      keyboardLayout: [REAL, {value: 'en-US', name: 'English'}],
      architecture:
          [REAL, {value: 'arm', name: 'ARM'}, {value: 'x86', name: 'x86'}],
      deviceMemory: [REAL, {value: '8', name: '8 GB'}],
      connection: [REAL, {value: '4g', name: '4g'}],
    },
    limits: {
      hardwareConcurrency: [2, 128],
      screenSize: [600, 7680],
      screenBars: [0, 300],
      storageQuota: [1024, 16777216],
    },
    osVersion: '27.2.1',
    system: 'macOS',
    processor: 'arm',
    scale: 2,
  };

  constructor() {
    super(['getSiteInfo', 'checkSiteInfo', 'setSiteInfo', 'getChangedCount']);
  }

  getSiteInfo() {
    this.methodCalled('getSiteInfo');
    return Promise.resolve(structuredClone(this.info));
  }

  checkSiteInfo(values: Partial<Record<SiteInfoField, string>>) {
    this.methodCalled('checkSiteInfo', values);
    return Promise.resolve({
      values: Object.fromEntries(Object.entries(values).filter(
          ([field]) => !this.refusedByCheck.includes(field as SiteInfoField))),
      refused: this.refusedByCheck,
    });
  }

  setSiteInfo(values: Partial<Record<SiteInfoField, string>>) {
    this.methodCalled('setSiteInfo', values);
    return Promise.resolve(this.refused);
  }

  getChangedCount() {
    this.methodCalled('getChangedCount');
    return Promise.resolve(this.changedCount);
  }
}

suite('SiteInfoDialog', function() {
  let proxy: TestSiteInfoBrowserProxy;
  let dialog: SettingsSiteInfoDialogElement;

  setup(function() {
    document.body.innerHTML = window.trustedTypes!.emptyHTML;
    proxy = new TestSiteInfoBrowserProxy();
    SiteInfoBrowserProxyImpl.setInstance(proxy);
  });

  async function open() {
    dialog = document.createElement('settings-site-info-dialog');
    document.body.appendChild(dialog);
    await proxy.whenCalled('getSiteInfo');
    await microtasksFinished();
  }

  function get<T extends HTMLElement>(id: string): T {
    const element = dialog.shadowRoot.querySelector<T>(`#${id}`);
    assertTrue(!!element, id);
    return element;
  }

  async function choose(id: string, value: string) {
    const select = get<HTMLSelectElement>(id);
    select.value = value;
    select.dispatchEvent(new CustomEvent('change'));
    await microtasksFinished();
  }

  async function type(id: string, value: string) {
    get<CrInputElement>(id).value = value;
    await microtasksFinished();
  }

  async function save() {
    dialog.$.save.click();
    const values = await proxy.whenCalled('setSiteInfo');
    await microtasksFinished();
    return values;
  }

  function expandButton(group: string) {
    const button = dialog.shadowRoot.querySelector<HTMLElement>(
        `cr-expand-button[data-group=${group}]`);
    assertTrue(!!button, group);
    return button;
  }

  // Each field of the browser process has a control, and an untouched dialog
  // saves nothing.
  test('ShowsValues', async function() {
    await open();
    assertDeepEquals({}, await save());
    dialog.remove();

    proxy.reset();
    proxy.info.values = {
      timeZone: 'America/New_York',
      formatLanguage: 'de',
      keyboardLayout: 'en-US',
      osVersion: '15.5.0',
      architecture: 'x86',
      webglVendor: 'Vendor',
      webglRenderer: 'Renderer',
      webgpuVendor: 'apple',
      webgpuArchitecture: 'metal-3',
      hardwareConcurrency: '8',
      deviceMemory: '8',
      screenSize: '1440x900',
      screenBars: '95',
      storageQuota: '2048',
      location: '41.0082;28.9784',
      connection: '4g',
    };
    await open();
    const shown =
        Array
            .from(dialog.shadowRoot
                      .querySelectorAll<HTMLSelectElement|CrInputElement>(
                          'select, cr-input'))
            .map(control => [control.id, control.value]);
    assertDeepEquals(
        {
          ...proxy.info.values,
          screenWidth: '1440',
          screenHeight: '900',
          latitude: '41.0082',
          longitude: '28.9784',
        },
        {
          ...Object.fromEntries(shown),
          screenSize: '1440x900',
          location: '41.0082;28.9784',
        });
    assertDeepEquals({}, await save());
  });

  // The fields that did not change can have another value by now.
  test('Save', async function() {
    proxy.info.values.deviceMemory = '8';
    await open();
    await choose('timeZone', 'America/New_York');
    await choose('connection', '4g');
    await type('osVersion', ' 15.5.0 ');
    await type('hardwareConcurrency', '8');
    await type('screenWidth', '1440');
    await type('screenHeight', '900');
    await type('longitude', '28,9784');
    await type('latitude', '41,0082');
    const closed = eventToPromise('close', dialog);
    assertDeepEquals(
        {
          timeZone: 'America/New_York',
          connection: '4g',
          osVersion: '15.5.0',
          hardwareConcurrency: '8',
          screenSize: '1440x900',
          location: '41,0082;28,9784',
        },
        await save());
    await closed;
  });

  // One of two texts goes to the browser process, which refuses it.
  test('HalfOfAPair', async function() {
    await open();
    await type('screenWidth', '1440');
    await type('latitude', '41');
    const values = await save();
    assertEquals('1440x', values.screenSize);
    assertEquals('41;', values.location);
    dialog.remove();

    proxy.reset();
    await open();
    await type('screenWidth', '1440');
    await type('screenWidth', '');
    assertDeepEquals({}, await save());
  });

  // A map gives both numbers in one text.
  test('PastedLocation', async function() {
    const paste = async (id: string, text: string) => {
      const input = get<CrInputElement>(id);
      input.value = text;
      await input.updateComplete;
      input.inputElement.dispatchEvent(new CustomEvent('change'));
      await microtasksFinished();
      return ['latitude', 'longitude'].map(
          i => get<CrInputElement>(i).value);
    };
    await open();
    for (const text
             of ['41.0082, 28.9784', ' 41.0082,28.9784', '41.0082 28.9784']) {
      assertDeepEquals(['41.0082', '28.9784'], await paste('latitude', text));
      await type('longitude', '');
    }
    assertDeepEquals(
        ['-33,5', '151,25'], await paste('longitude', '-33,5, 151,25'));
    assertDeepEquals(['41,0082', '151,25'], await paste('latitude', '41,0082'));
    assertDeepEquals(['a b', '151,25'], await paste('latitude', 'a b'));
    // The Enter key saves ahead of the change event.
    await type('latitude', '1, 2');
    assertDeepEquals({location: '1;2'}, await save());
  });

  test('Refused', async function() {
    proxy.refused = ['hardwareConcurrency', 'location'];
    await open();
    assertFalse(isVisible(get('hardwareConcurrency')));
    await type('hardwareConcurrency', '1');
    await save();
    assertTrue(dialog.$.dialog.open);
    const input = get<CrInputElement>('hardwareConcurrency');
    assertTrue(input.invalid);
    assertTrue(isVisible(input));
    assertTrue(get<CrInputElement>('latitude').invalid);
    assertTrue(get<CrInputElement>('longitude').invalid);
    assertFalse(get<CrInputElement>('screenWidth').invalid);
    const error = input.closest('.item')!.querySelector('.error');
    assertTrue(isVisible(error));
    assertEquals('2 to 128', error!.textContent.trim());
    assertEquals('2 to 128', input.ariaDescription);

    await type('hardwareConcurrency', '2');
    assertEquals(
        loadTimeData.getString('siteInfoHardwareConcurrencyNote'),
        input.ariaDescription);
    assertFalse(input.invalid);
    assertFalse(isVisible(error));
    assertTrue(get<CrInputElement>('latitude').invalid);
  });

  test('Reset', async function() {
    proxy.info.values.timeZone = 'UTC';
    proxy.info.values.screenSize = '1440x900';
    proxy.info.values.osVersion = '15.5.0';
    await open();
    dialog.$.reset.click();
    await microtasksFinished();
    assertEquals('', get<HTMLSelectElement>('timeZone').value);
    assertEquals('', get<CrInputElement>('screenWidth').value);
    assertEquals(0, proxy.getCallCount('setSiteInfo'));
    assertDeepEquals(
        {timeZone: '', screenSize: '', osVersion: ''}, await save());
  });

  // A list that the user has changed shows the reset too.
  test('ResetAfterChoice', async function() {
    proxy.info.values.timeZone = 'UTC';
    await open();
    await choose('timeZone', '');
    await choose('timeZone', 'UTC');
    dialog.$.reset.click();
    await microtasksFinished();
    assertEquals('', get<HTMLSelectElement>('timeZone').value);
    assertDeepEquals({timeZone: ''}, await save());
  });

  test('Groups', async function() {
    proxy.info.values.osVersion = '15.5.0';
    await open();
    assertTrue(isVisible(get('timeZone')));
    assertFalse(isVisible(get('osVersion')));
    const changed = (group: string) =>
        isVisible(expandButton(group).querySelector('.changed'));
    assertFalse(changed('language'));
    assertTrue(changed('system'));
    await choose('timeZone', 'UTC');
    assertTrue(changed('language'));
    await type('osVersion', '');
    assertFalse(changed('system'));

    expandButton('system').click();
    await eventToPromise('transitionend', get('system'));
    assertTrue(isVisible(get('osVersion')));
  });

  // The page is not a site, so it has the real values.
  test('Placeholders', async function() {
    await open();
    const placeholder = (id: string) => get<CrInputElement>(id).placeholder;
    assertEquals('27.2.1', placeholder('osVersion'));
    assertEquals(
        String(navigator.hardwareConcurrency),
        placeholder('hardwareConcurrency'));
    assertEquals(String(screen.width), placeholder('screenWidth'));
    assertEquals('', placeholder('latitude'));
  });

  test('ScreenWarning', async function() {
    await open();
    const warning = () => dialog.shadowRoot.querySelector('#screenWarning');
    assertFalse(!!warning());
    await type('screenWidth', String(window.outerWidth - 1));
    await type('screenHeight', String(window.outerHeight));
    assertTrue(!!warning());
    await type('screenWidth', String(window.outerWidth));
    assertFalse(!!warning());
  });

  // Sites compare the names that WebGL and WebGPU have.
  test('GpuWarning', async function() {
    const isShown = () => !!dialog.shadowRoot.querySelector('#gpuWarning');
    await open();
    // The fields with a real value, which depends on the computer.
    const fields =
        ['webglVendor', 'webglRenderer', 'webgpuVendor', 'webgpuArchitecture'];
    await Promise.all([
      type('webglVendor', 'A'),
      type('webglRenderer', 'B'),
    ]);
    const hasReal = (id: string) => !!get<CrInputElement>(id).placeholder;
    await microtasksFinished();
    assertEquals(
        hasReal('webgpuVendor') || hasReal('webgpuArchitecture'), isShown());
    for (const field of fields) {
      await type(field, 'a');
    }
    assertFalse(isShown());
    await type('webgpuVendor', '');
    await type('webgpuArchitecture', 'b');
    assertEquals(hasReal('webgpuVendor'), isShown());
    for (const field of fields) {
      await type(field, '');
    }
    assertFalse(isShown());
  });

  test('LanguagesLink', async function() {
    await open();
    const link = dialog.shadowRoot.querySelector<HTMLAnchorElement>(
        '#language a');
    assertTrue(isVisible(link));
    assertEquals('chrome://settings/languages', link!.href);
    // The texts of the dialog are not lost.
    assertEquals('_blank', link!.target);
    assertEquals(
        loadTimeData.getString('siteInfoLanguagesLink'),
        link!.textContent.trim());
  });

  test('Cancel', async function() {
    await open();
    await choose('timeZone', 'UTC');
    get('cancel').click();
    await microtasksFinished();
    assertFalse(dialog.$.dialog.open);
    assertEquals(0, proxy.getCallCount('setSiteInfo'));
  });

  test('LanguageWithoutFormats', async function() {
    await open();
    assertDeepEquals(
        ['', 'first', 'de'],
        Array.from(
            get<HTMLSelectElement>('formatLanguage').options, o => o.value));
  });

  test('InitialGroup', async function() {
    dialog = document.createElement('settings-site-info-dialog');
    dialog.initialGroup = 'location';
    document.body.appendChild(dialog);
    await proxy.whenCalled('getSiteInfo');
    await microtasksFinished();
    assertTrue(isVisible(get('latitude')));
    assertFalse(isVisible(get('timeZone')));
  });

  // The values of a file that the dialog writes.
  const VALUES = {
    timeZone: 'America/New_York',
    osVersion: '15.5.0',
    hardwareConcurrency: '8',
    deviceMemory: '8',
    screenSize: '1440x900',
  };

  function createFile(changes: object = {}): string {
    return JSON.stringify({
      format: 'phantom-site-info',
      version: 1,
      system: 'macOS',
      processor: 'arm',
      scale: 2,
      values: VALUES,
      ...changes,
    });
  }

  async function importFile(text: string) {
    const transfer = new DataTransfer();
    transfer.items.add(new File([text], 'values.json'));
    dialog.$.file.files = transfer.files;
    dialog.$.file.dispatchEvent(new CustomEvent('change'));
    // The dialog reads the file, and empties the input for the next one.
    for (let i = 0; i < 100 && dialog.$.file.value; ++i) {
      await microtasksFinished();
    }
    assertEquals('', dialog.$.file.value);
    await microtasksFinished();
  }

  /** The name and the text of the file that the dialog exports, or null. */
  async function exportFile(): Promise<{name: string, text: string}|null> {
    const {createObjectURL} = URL;
    const {click} = HTMLAnchorElement.prototype;
    let blob: Blob|null = null;
    let name = '';
    URL.createObjectURL = object => {
      blob = object as Blob;
      return createObjectURL.call(URL, object);
    };
    HTMLAnchorElement.prototype.click = function() {
      name = this.download;
    };
    try {
      get('export').click();
      await proxy.whenCalled('checkSiteInfo');
      await microtasksFinished();
    } finally {
      URL.createObjectURL = createObjectURL;
      HTMLAnchorElement.prototype.click = click;
    }
    return blob && {name, text: await (blob as Blob).text()};
  }

  function getTexts(id: string): string[] {
    return Array.from(get(id).children, child => child.textContent.trim());
  }

  /** What the dialog tells after the import of a file. */
  function getImportedText(): string {
    return loadTimeData.getStringF(
        'siteInfoImported', '\u2068values.json\u2069');
  }

  function getValue(id: string): string {
    return get<HTMLSelectElement|CrInputElement>(id).value;
  }

  test('Export', async function() {
    proxy.info.values = {...EMPTY, ...VALUES, location: '41.0082;28.9784'};
    await open();
    // What is not saved yet is in the file too.
    await type('osVersion', '16.0.0');
    const {location, ...others} = {
      ...proxy.info.values,
      osVersion: '16.0.0',
    };
    const file = await exportFile();
    assertEquals('phantom-site-info.json', file!.name);
    assertDeepEquals(
        {
          format: 'phantom-site-info',
          version: 1,
          system: 'macOS',
          processor: 'arm',
          scale: 2,
          values: others,
        },
        JSON.parse(file!.text));
    assertFalse(file!.text.includes('41.0082'));
    assertTrue(dialog.$.dialog.open);
    assertEquals(0, proxy.getCallCount('setSiteInfo'));
  });

  // The scale says something about the size of the screen only.
  test('ExportWithoutScreen', async function() {
    proxy.info.values.deviceMemory = '8';
    await open();
    const file = JSON.parse((await exportFile())!.text);
    assertFalse('scale' in file);
    assertEquals('8', file.values.deviceMemory);
    assertEquals('', file.values.screenSize);
  });

  test('ExportNeedsAValue', async function() {
    const isDisabled = () => get<HTMLButtonElement>('export').disabled;
    await open();
    assertTrue(isDisabled());
    await type('latitude', '41');
    await type('longitude', '28');
    assertTrue(isDisabled());
    await choose('deviceMemory', '8');
    assertFalse(isDisabled());
    dialog.$.reset.click();
    await microtasksFinished();
    assertTrue(isDisabled());
  });

  // The error is the one of a click on Save.
  test('ExportRefused', async function() {
    proxy.refusedByCheck = ['hardwareConcurrency'];
    await open();
    await type('hardwareConcurrency', '1');
    assertEquals(null, await exportFile());
    const input = get<CrInputElement>('hardwareConcurrency');
    assertTrue(input.invalid);
    assertTrue(isVisible(input));
    assertEquals('hardwareConcurrency', dialog.shadowRoot.activeElement?.id);
  });

  test('Import', async function() {
    proxy.info.values = {
      ...EMPTY,
      architecture: 'x86',
      deviceMemory: '8',
      connection: '4g',
      location: '1;2',
    };
    await open();
    // What the file does not name has its value as before.
    await importFile(
        createFile({values: {...VALUES, deviceMemory: '', connection: ''}}));
    assertEquals('America/New_York', getValue('timeZone'));
    assertEquals('15.5.0', getValue('osVersion'));
    assertEquals('1440', getValue('screenWidth'));
    assertEquals('900', getValue('screenHeight'));
    assertEquals('', getValue('deviceMemory'));
    assertEquals('x86', getValue('architecture'));
    assertEquals('1', getValue('latitude'));
    assertDeepEquals(
        [
          getImportedText(),
          loadTimeData.getStringF(
              'siteInfoImportedReal',
              [
                loadTimeData.getString('siteInfoDeviceMemory'),
                loadTimeData.getString('siteInfoConnection'),
              ].join(' and ')),
        ],
        getTexts('importStatus'));
    assertDeepEquals([], getTexts('importError'));
    assertEquals(0, proxy.getCallCount('setSiteInfo'));
    assertTrue(dialog.$.dialog.open);

    // A field that has a value again is not in the text, and neither is one
    // that the user empties.
    await choose('deviceMemory', '8');
    await type('osVersion', '');
    assertEquals(
        loadTimeData.getStringF(
            'siteInfoImportedReal',
            loadTimeData.getString('siteInfoConnection')),
        getTexts('importStatus')[1]);
    await choose('deviceMemory', '');
    await type('osVersion', '15.5.0');

    assertDeepEquals(
        {
          timeZone: 'America/New_York',
          osVersion: '15.5.0',
          hardwareConcurrency: '8',
          screenSize: '1440x900',
          deviceMemory: '',
          connection: '',
        },
        await save());
  });

  // A file that the dialog wrote brings each field back.
  test('ImportOfAnExport', async function() {
    const values = {
      timeZone: 'America/New_York',
      formatLanguage: 'de',
      keyboardLayout: 'en-US',
      osVersion: '15.5.0',
      architecture: 'x86',
      webglVendor: 'Vendor "1" \\ <b>',
      webglRenderer: 'Renderer',
      webgpuVendor: 'apple',
      webgpuArchitecture: 'metal-3',
      hardwareConcurrency: '8',
      deviceMemory: '8',
      screenSize: '1440x900',
      screenBars: '0',
      storageQuota: '2048',
      connection: '4g',
    };
    proxy.info.values = {...values, location: ''};
    await open();
    const file = await exportFile();
    dialog.remove();

    proxy.reset();
    proxy.info.values = {...EMPTY};
    await open();
    await importFile(file!.text);
    assertDeepEquals(values, await save());
  });

  // A file with the location did not come from this dialog. Other names can
  // come from a later version.
  test('ImportIgnoresOtherNames', async function() {
    await open();
    await importFile(createFile({
      more: true,
      values: {deviceMemory: '8', location: '41;28', other: '1'},
    }));
    assertEquals('', getValue('latitude'));
    assertDeepEquals({deviceMemory: '8'}, await save());
  });

  test('ImportRefused', async function() {
    proxy.info.values.osVersion = '1.2.3';
    await open();
    const damaged = loadTimeData.getString('siteInfoImportErrorFile');
    const computer = (name: string) => loadTimeData.getStringF(
        'siteInfoImportErrorComputer', name, 'macOS ARM');
    const values = (...labels: string[]) => loadTimeData.getStringF(
        'siteInfoImportErrorValues',
        labels.map(label => loadTimeData.getString(label)).join(' and '));
    for (const [text, error] of [
             ['', damaged],
             ['{', damaged],
             ['null', damaged],
             ['[]', damaged],
             ['{}', damaged],
             [createFile({format: 'other'}), damaged],
             [createFile({version: 2}), damaged],
             [createFile({values: {}}), damaged],
             [createFile({values: {other: '1'}}), damaged],
             [createFile({values: []}), damaged],
             [createFile({values: {...VALUES, deviceMemory: 8}}), damaged],
             [createFile({system: undefined}), damaged],
             [createFile({system: 'macOS'.repeat(20)}), damaged],
             [createFile({processor: 1}), damaged],
             [createFile({scale: '2'}), damaged],
             [createFile() + ' '.repeat(64 * 1024), damaged],
             [createFile({system: 'Linux'}), computer('Linux ARM')],
             [createFile({processor: 'x86'}), computer('macOS x86')],
             [createFile({processor: 'riscv'}), computer('macOS riscv')],
             // The lists do not have these.
             [
               createFile({
                 values: {
                   ...VALUES,
                   timeZone: 'Asia/Calcutta',
                   formatLanguage: 'eo',
                 },
               }),
               values('siteInfoTimeZone', 'siteInfoFormatLanguage'),
             ],
    ] as Array<[string, string]>) {
      await importFile(text);
      assertDeepEquals([error], getTexts('importError'), text.slice(0, 200));
      assertDeepEquals([], getTexts('importStatus'));
      assertEquals('1.2.3', getValue('osVersion'));
      assertEquals('', getValue('timeZone'));
    }
    proxy.refusedByCheck = ['screenSize'];
    await importFile(createFile());
    assertDeepEquals(
        [values('siteInfoScreenWidth', 'siteInfoScreenHeight')],
        getTexts('importError'));
    assertEquals('', getValue('timeZone'));

    // A good file takes the error away.
    proxy.refusedByCheck = [];
    await importFile(createFile());
    assertDeepEquals([], getTexts('importError'));
    assertDeepEquals([getImportedText()], getTexts('importStatus'));

    // The fields have the values of the good file after a bad one too.
    await importFile('');
    assertDeepEquals([damaged], getTexts('importError'));
    assertDeepEquals([getImportedText()], getTexts('importStatus'));
    assertTrue(isVisible(get('undoImport')));
    assertEquals('15.5.0', getValue('osVersion'));

    // The same error is a new one for a screen reader.
    const error = get('importError').firstElementChild;
    await importFile('');
    assertDeepEquals([damaged], getTexts('importError'));
    assertFalse(error === get('importError').firstElementChild);
    // The next action takes it away.
    assertTrue(!!await exportFile());
    assertDeepEquals([], getTexts('importError'));
  });

  // Some languages have no comma between units.
  test('ImportLabelsInOtherLanguages', async function() {
    proxy.refusedByCheck = ['screenSize'];
    await open();
    const root = document.documentElement;
    const language = root.lang;
    for (const [lang, between] of [['tr', ' ve '], ['ja', '\u3001']] as const) {
      root.lang = lang;
      await importFile(createFile());
      const [error] = getTexts('importError');
      assertTrue(
          error!.includes(
              loadTimeData.getString('siteInfoScreenWidth') + between +
              loadTimeData.getString('siteInfoScreenHeight')),
          error);
    }
    root.lang = language;
  });

  // The processor that the user chose for sites is not the one of the computer.
  test('ImportWithAnotherProcessorChosen', async function() {
    proxy.info.values.architecture = 'x86';
    await open();
    await importFile(createFile({processor: 'x86'}));
    assertEquals(1, getTexts('importError').length);
    await importFile(createFile());
    assertDeepEquals([], getTexts('importError'));
  });

  test('ImportedScale', async function() {
    const warning = loadTimeData.getString('siteInfoImportedScale');
    const isShown = () => getTexts('importStatus').includes(warning);
    await open();
    await importFile(createFile());
    assertFalse(isShown());
    await importFile(createFile({scale: undefined}));
    assertFalse(isShown());
    await importFile(createFile({scale: 1, values: {deviceMemory: '8'}}));
    assertFalse(isShown());
    await importFile(createFile({scale: 1}));
    assertTrue(isShown());
    await type('screenWidth', '1441');
    assertFalse(isShown());
    // The size is the one of the user here, and not of the file.
    await importFile(createFile({scale: 1, values: {deviceMemory: '8'}}));
    assertEquals('1441', getValue('screenWidth'));
    assertFalse(isShown());
  });

  // The fields get back what they had, saved or not.
  test('UndoImport', async function() {
    proxy.info.values.deviceMemory = '8';
    await open();
    const isShown = () => isVisible(get('undoImport'));
    assertFalse(isShown());
    await type('osVersion', '1.2.3');
    await importFile(createFile({values: {...VALUES, deviceMemory: ''}}));
    assertTrue(isShown());
    get('undoImport').click();
    await microtasksFinished();
    assertEquals('1.2.3', getValue('osVersion'));
    assertEquals('8', getValue('deviceMemory'));
    assertEquals('', getValue('screenWidth'));
    assertFalse(isShown());
    assertDeepEquals([], getTexts('importStatus'));
    assertEquals('import', dialog.shadowRoot.activeElement?.id);

    // It does not take away what the user typed after the import.
    await importFile(createFile());
    assertTrue(isShown());
    await type('osVersion', '2.0.0');
    assertFalse(isShown());
    assertEquals(1, getTexts('importStatus').length);
    dialog.$.reset.click();
    await microtasksFinished();
    assertDeepEquals([], getTexts('importStatus'));
  });

  // The user tries one file after the other. They do not mix, and undo goes
  // back to what was there before them.
  test('ImportAfterImport', async function() {
    proxy.info.values.timeZone = 'UTC';
    await open();
    const emptied = loadTimeData.getStringF(
        'siteInfoImportedReal', loadTimeData.getString('siteInfoTimeZone'));
    const first = createFile({values: {...VALUES, timeZone: ''}});
    await importFile(first);
    assertDeepEquals([getImportedText(), emptied], getTexts('importStatus'));
    await importFile(first);
    assertDeepEquals([getImportedText(), emptied], getTexts('importStatus'));
    await importFile(createFile({values: {deviceMemory: '8'}}));
    assertDeepEquals([getImportedText()], getTexts('importStatus'));
    assertEquals('UTC', getValue('timeZone'));
    assertEquals('8', getValue('deviceMemory'));
    assertEquals('', getValue('osVersion'));
    assertEquals('', getValue('screenWidth'));
    get('undoImport').click();
    await microtasksFinished();
    assertDeepEquals({}, await save());
  });

  // What the user changed after a file is there before the next one.
  test('ImportAfterAChange', async function() {
    await open();
    await importFile(createFile());
    await type('osVersion', '2.0.0');
    await importFile(createFile({values: {deviceMemory: ''}}));
    assertEquals('2.0.0', getValue('osVersion'));
    assertEquals('1440', getValue('screenWidth'));
    get('undoImport').click();
    await microtasksFinished();
    assertEquals('2.0.0', getValue('osVersion'));
    assertEquals('8', getValue('deviceMemory'));
  });

  // The titles of the groups show what changed, and the warnings are visible.
  test('ImportShowsGroups', async function() {
    await open();
    assertTrue(isVisible(get('timeZone')));
    const collapsed = eventToPromise('transitionend', get('language'));
    await importFile(createFile({values: {screenSize: '7680x4320'}}));
    await collapsed;
    assertFalse(isVisible(get('timeZone')));
    assertFalse(isVisible(get('screenWidth')));
    assertTrue(isVisible(expandButton('screen').querySelector('.changed')));
    const size = `600x${window.outerHeight + 1}`;
    await importFile(createFile({values: {screenSize: size}}));
    assertTrue(isVisible(get('screenWarning')));
  });

  test('ImportOpensTheFileChooser', async function() {
    await open();
    const clicked = eventToPromise('click', dialog.$.file);
    dialog.$.file.addEventListener('click', e => e.preventDefault());
    get('import').click();
    await clicked;
    assertEquals('file', dialog.$.file.type);
    // The user closes it without a file.
    dialog.$.file.dispatchEvent(new CustomEvent('change'));
    await microtasksFinished();
    assertDeepEquals([], getTexts('importError'));
    assertDeepEquals([], getTexts('importStatus'));
  });

  test('ChangedCountOnThePrivacyPage', async function() {
    proxy.changedCount = 3;
    const prefs = document.createElement('settings-prefs');
    await CrSettingsPrefs.initialized;
    const page: SettingsPrivacyPageElement =
        document.createElement('settings-privacy-page');
    page.prefs = prefs.prefs!;
    document.body.appendChild(page);
    await proxy.whenCalled('getChangedCount');
    await flushTasks();
    const row = page.$.siteInfoLinkRow;
    assertEquals(
        loadTimeData.getStringF('siteInfoChangedCount', 3), row.subLabel);
    assertTrue(row.subLabel.includes('3'));
    webUIListenerCallback('site-info-changed-count', 16);
    await flushTasks();
    assertTrue(row.subLabel.includes('16'));
    webUIListenerCallback('site-info-changed-count', 0);
    await flushTasks();
    assertEquals(loadTimeData.getString('siteInfoSubLabel'), row.subLabel);
  });

  test('OpensFromThePrivacyPage', async function() {
    const prefs = document.createElement('settings-prefs');
    await CrSettingsPrefs.initialized;
    const page: SettingsPrivacyPageElement =
        document.createElement('settings-privacy-page');
    page.prefs = prefs.prefs!;
    document.body.appendChild(page);
    await flushTasks();
    const find = () =>
        page.shadowRoot!.querySelector('settings-site-info-dialog');
    assertFalse(!!find());
    page.$.siteInfoLinkRow.click();
    await flushTasks();
    const opened = find();
    assertTrue(!!opened);
    await microtasksFinished();
    opened.$.dialog.cancel();
    await eventToPromise('close', opened);
    await flushTasks();
    assertFalse(!!find());
  });
});
