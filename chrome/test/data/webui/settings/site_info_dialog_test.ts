// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import 'chrome://settings/lazy_load.js';

import type {SettingsSiteInfoDialogElement, SiteInfo, SiteInfoBrowserProxy, SiteInfoSetting} from 'chrome://settings/lazy_load.js';
import {SiteInfoBrowserProxyImpl} from 'chrome://settings/lazy_load.js';
import type {SettingsPrivacyPageElement} from 'chrome://settings/settings.js';
import {CrSettingsPrefs} from 'chrome://settings/settings.js';
import {assertDeepEquals, assertEquals, assertFalse, assertTrue} from 'chrome://webui-test/chai_assert.js';
import {flushTasks} from 'chrome://webui-test/polymer_test_util.js';
import {TestBrowserProxy} from 'chrome://webui-test/test_browser_proxy.js';
import {eventToPromise, microtasksFinished} from 'chrome://webui-test/test_util.js';

class TestSiteInfoBrowserProxy extends TestBrowserProxy implements
    SiteInfoBrowserProxy {
  info: SiteInfo = {
    timeZone: {
      value: '',
      options:
          [
            {value: '', name: 'Real zone'},
            {value: 'UTC', name: '(UTC+00:00) UTC'},
            {value: 'America/New_York', name: '(UTC-05:00) America/New York'},
          ],
    },
    formatLanguage: {
      value: '',
      options:
          [
            {value: '', name: 'Real language'},
            {value: 'first', name: 'First language'},
            {value: 'de', name: 'German'},
            {value: 'eo', name: 'Esperanto'},
          ],
    },
    keyboardLayout: {
      value: '',
      options:
          [
            {value: '', name: 'Real layout'},
            {value: 'en-US', name: 'English'},
          ],
    },
    osVersion: {
      value: '',
      options:
          [
            {value: '', name: 'Real version'},
            {value: 'major', name: 'Major version'},
          ],
    },
  };

  constructor() {
    super(['getSiteInfo', 'setSiteInfo']);
  }

  getSiteInfo() {
    this.methodCalled('getSiteInfo');
    return Promise.resolve(structuredClone(this.info));
  }

  setSiteInfo(values: Record<SiteInfoSetting, string>) {
    this.methodCalled('setSiteInfo', values);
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

  function select(setting: SiteInfoSetting) {
    return dialog.shadowRoot.querySelector<HTMLSelectElement>(`#${setting}`);
  }

  async function choose(setting: SiteInfoSetting, value: string) {
    select(setting)!.value = value;
    select(setting)!.dispatchEvent(new CustomEvent('change'));
    await microtasksFinished();
  }

  function values() {
    return Array.from(
        dialog.shadowRoot.querySelectorAll('select'), e => e.value);
  }

  test('ShowsSettings', async function() {
    await open();
    assertDeepEquals(['', '', '', ''], values());
    assertEquals(3, select('timeZone')!.options.length);
    assertEquals('Real zone', select('timeZone')!.options[0]!.text.trim());
    dialog.remove();

    proxy.reset();
    proxy.info.timeZone.value = 'America/New_York';
    proxy.info.formatLanguage.value = 'de';
    proxy.info.keyboardLayout.value = 'en-US';
    proxy.info.osVersion.value = 'major';
    await open();
    assertDeepEquals(['America/New_York', 'de', 'en-US', 'major'], values());
  });

  test('Save', async function() {
    await open();
    await choose('timeZone', 'America/New_York');
    await choose('formatLanguage', 'first');
    await choose('keyboardLayout', 'en-US');
    assertDeepEquals(['America/New_York', 'first', 'en-US', ''], values());
    const closed = eventToPromise('close', dialog);
    dialog.$.save.click();
    assertDeepEquals(
        {
          timeZone: 'America/New_York',
          formatLanguage: 'first',
          keyboardLayout: 'en-US',
          osVersion: '',
        },
        await proxy.whenCalled('setSiteInfo'));
    await closed;
  });

  test('BackToTheComputer', async function() {
    proxy.info.timeZone.value = 'UTC';
    proxy.info.osVersion.value = 'major';
    await open();
    await choose('timeZone', '');
    dialog.$.save.click();
    const saved = await proxy.whenCalled('setSiteInfo');
    assertEquals('', saved.timeZone);
    assertEquals('major', saved.osVersion);
  });

  test('Cancel', async function() {
    await open();
    await choose('timeZone', 'UTC');
    dialog.shadowRoot.querySelector<HTMLElement>('#cancel')!.click();
    await microtasksFinished();
    assertFalse(dialog.$.dialog.open);
    assertEquals(0, proxy.getCallCount('setSiteInfo'));
  });

  test('LanguageWithoutFormats', async function() {
    await open();
    assertDeepEquals(
        ['', 'first', 'de'],
        Array.from(select('formatLanguage')!.options, o => o.value));
  });

  // Linux has no version in the client hints.
  test('NoOsVersion', async function() {
    proxy.info.osVersion.options = [];
    await open();
    assertFalse(!!select('osVersion'));
    assertTrue(!!select('keyboardLayout'));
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
