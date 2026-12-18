// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import 'chrome://settings/lazy_load.js';

import type {ProxyMode, ProxySettings, ProxySettingsError, SettingsProxyDialogElement, SettingsProxyServerInputElement, SystemPageBrowserProxy} from 'chrome://settings/lazy_load.js';
import {SystemPageBrowserProxyImpl} from 'chrome://settings/lazy_load.js';
import type {CrInputElement} from 'chrome://resources/cr_elements/cr_input/cr_input.js';
import {assertEquals, assertFalse, assertTrue} from 'chrome://webui-test/chai_assert.js';
import {TestBrowserProxy} from 'chrome://webui-test/test_browser_proxy.js';
import {eventToPromise, microtasksFinished} from 'chrome://webui-test/test_util.js';

class TestProxy extends TestBrowserProxy implements SystemPageBrowserProxy {
  settings: ProxySettings;
  error: Partial<ProxySettingsError> = {};

  constructor(mode: ProxyMode) {
    super(['showProxySettings', 'getProxySettings', 'setProxySettings']);
    const server = {
      host: '',
      port: 0,
      username: '',
      hasPassword: false,
      passwordKept: true,
    };
    this.settings = {
      mode,
      http: {...server},
      https: {...server},
      socks: {...server},
      shareHttp: true,
      socksV5: true,
      bypassList: '',
      pacUrl: '',
      protectWebRtc: false,
    };
  }

  showProxySettings() {
    this.methodCalled('showProxySettings');
  }

  getProxySettings() {
    this.methodCalled('getProxySettings');
    return Promise.resolve(structuredClone(this.settings));
  }

  setProxySettings(settings: ProxySettings) {
    this.methodCalled('setProxySettings', settings);
    return Promise.resolve(this.error);
  }

  wasHardwareAccelerationEnabledAtStartup() {
    return true;
  }
}

suite('ProxyDialog', function() {
  let proxy: TestProxy;
  let dialog: SettingsProxyDialogElement;

  async function open(mode: ProxyMode, change: Partial<ProxySettings> = {}) {
    document.body.innerHTML = window.trustedTypes!.emptyHTML;
    proxy = new TestProxy(mode);
    Object.assign(proxy.settings, change);
    SystemPageBrowserProxyImpl.setInstance(proxy);
    dialog = document.createElement('settings-proxy-dialog');
    document.body.appendChild(dialog);
    await proxy.whenCalled('getProxySettings');
    await microtasksFinished();
  }

  function query<T extends HTMLElement>(selector: string): T|null {
    return dialog.shadowRoot.querySelector<T>(selector);
  }

  // Returns the field `name` of the server input with the id `server`.
  function field(server: string, name: string): CrInputElement|null {
    const element = query<SettingsProxyServerInputElement>(`#${server}`);
    assertTrue(!!element, server);
    return element.shadowRoot.querySelector<CrInputElement>(`#${name}`);
  }

  async function type(server: string, name: string, value: string) {
    field(server, name)!.value = value;
    await microtasksFinished();
  }

  async function pickMode(mode: ProxyMode) {
    query(`cr-radio-button[name=${mode}]`)!.click();
    await microtasksFinished();
  }

  async function save(): Promise<ProxySettings> {
    dialog.$.save.click();
    const settings = await proxy.whenCalled('setProxySettings');
    await microtasksFinished();
    return settings;
  }

  test('FieldsFollowMode', async function() {
    await open('system');
    assertFalse(!!query('#manual'));
    assertFalse(!!query('#pacUrl'));
    assertFalse(!!query('#protectWebRtc'));
    query('#openSystem')!.click();
    await proxy.whenCalled('showProxySettings');

    await pickMode('fixed_servers');
    assertTrue(!!query('#manual'));
    assertTrue(!!query('#protectWebRtc'));
    await pickMode('pac_script');
    assertFalse(!!query('#manual'));
    assertTrue(!!query('#pacUrl'));
    await pickMode('direct');
    assertFalse(!!query('#pacUrl'));

    const closed = eventToPromise('close', dialog);
    assertEquals('direct', (await save()).mode);
    await closed;
  });

  test('Socks5WithPassword', async function() {
    await open('system');
    await pickMode('fixed_servers');
    assertFalse(!!field('socks', 'username'));
    await type('socks', 'host', 'proxy.test');
    await type('socks', 'port', '1080');
    assertTrue(field('socks', 'password')!.disabled);
    await type('socks', 'username', 'alice');
    assertTrue(!!query('#socksV5Note'));
    await type('socks', 'password', 'secret');

    const settings = await save();
    assertEquals('fixed_servers', settings.mode);
    assertEquals('proxy.test', settings.socks.host);
    assertEquals(1080, settings.socks.port);
    assertEquals('alice', settings.socks.username);
    assertEquals('secret', settings.socks.password);
    // A new proxy comes with the WebRTC protection.
    assertTrue(settings.protectWebRtc);
  });

  test('Socks4HasNoPassword', async function() {
    await open('fixed_servers', {
      socks: {
        host: 'proxy.test',
        port: 1080,
        username: 'alice',
        hasPassword: true,
        passwordKept: true,
      },
    });
    assertTrue(!!field('socks', 'username'));
    query('#socksVersion cr-radio-button[name="4"]')!.click();
    await microtasksFinished();
    assertFalse(!!field('socks', 'username'));
    assertTrue(!!query('#socksV4Note'));
    assertFalse((await save()).socksV5);
  });

  // The page learns that there is a password, and a save without a change does
  // not send one.
  test('StoredPassword', async function() {
    await open('fixed_servers', {
      protectWebRtc: false,
      socks: {
        host: 'proxy.test',
        port: 1080,
        username: 'alice',
        hasPassword: true,
        passwordKept: true,
      },
    });
    const password = field('socks', 'password')!;
    assertEquals('', password.value);
    assertTrue(!!password.placeholder);
    const settings = await save();
    assertEquals(undefined, settings.socks.password);
    assertFalse(settings.protectWebRtc);
  });

  test('StoredPasswordBelongsToServer', async function() {
    await open('fixed_servers', {
      socks: {
        host: 'proxy.test',
        port: 1080,
        username: 'alice',
        hasPassword: true,
        passwordKept: false,
      },
    });
    assertTrue(!!field('socks', 'password')!.placeholder);
    await type('socks', 'host', 'other.test');
    assertFalse(!!field('socks', 'password')!.placeholder);
  });

  test('HttpsFieldWithoutSharing', async function() {
    await open('fixed_servers');
    assertFalse(!!query('#https'));
    query('#shareHttp')!.click();
    await microtasksFinished();
    await type('https', 'host', 'https://two.test');
    await type('https', 'port', '443');
    const settings = await save();
    assertFalse(settings.shareHttp);
    assertEquals('https://two.test', settings.https.host);
  });

  // Fields that change at the same time do not undo each other.
  test('SimultaneousChanges', async function() {
    await open('fixed_servers');
    await type('http', 'host', 'one.test');
    await type('http', 'port', '3128');
    query('#shareHttp')!.click();
    field('http', 'host')!.value = '';
    field('http', 'port')!.value = '';
    field('socks', 'host')!.value = 'three.test';
    field('socks', 'port')!.value = '1080';
    await microtasksFinished();
    const settings = await save();
    assertFalse(settings.shareHttp);
    assertEquals('', settings.http.host);
    assertEquals(0, settings.http.port);
    assertEquals('three.test', settings.socks.host);
    assertEquals(1080, settings.socks.port);
  });

  test('Errors', async function() {
    await open('fixed_servers');
    const tests = [
      {server: 'http', code: 'noServer', name: 'host'},
      {server: 'http', code: 'host', name: 'host'},
      {server: 'socks', code: 'port', name: 'port'},
      {server: 'socks', code: 'credentials', name: 'username'},
    ];
    await type('socks', 'host', 'proxy.test');
    for (const {server, code, name} of tests) {
      proxy.reset();
      proxy.error = {field: server, code, detail: ''};
      await save();
      assertTrue(dialog.$.dialog.open);
      for (const other of ['host', 'port', 'username']) {
        const element = field(server, other);
        if (element) {
          assertEquals(other === name, element.invalid, `${code} ${other}`);
        }
      }
      assertTrue(field(server, name)!.errorMessage.length > 0);
    }

    proxy.reset();
    proxy.error = {field: 'bypassList', code: 'bypassList', detail: '1.2.3/99'};
    await save();
    assertTrue(query('#bypassError')!.textContent.includes('1.2.3/99'));

    // The message leaves with the next change.
    await type('http', 'host', 'proxy.test');
    assertFalse(!!query('#bypassError'));
    assertFalse(field('http', 'host')!.invalid);
  });
});
