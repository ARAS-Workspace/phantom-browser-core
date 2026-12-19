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
  };

  constructor() {
    super(['getSiteInfo', 'setSiteInfo', 'getChangedCount']);
  }

  getSiteInfo() {
    this.methodCalled('getSiteInfo');
    return Promise.resolve(structuredClone(this.info));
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
