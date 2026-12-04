// Copyright 2016 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import 'chrome://history/history.js';

import type {HistoryAppElement, HistorySideBarElement} from 'chrome://history/history.js';
import {BrowserProxyImpl, CrRouter} from 'chrome://history/history.js';
import {loadTimeData} from 'chrome://resources/js/load_time_data.js';
import {assertEquals} from 'chrome://webui-test/chai_assert.js';
import {keyDownOn} from 'chrome://webui-test/keyboard_mock_interactions.js';
import {microtasksFinished} from 'chrome://webui-test/test_util.js';

import {TestHistoryBrowserProxy} from './test_browser_proxy.js';
import {navigateTo} from './test_util.js';

suite('routing-test', function() {
  let app: HistoryAppElement;
  let sidebar: HistorySideBarElement;

  suiteSetup(() => {
    loadTimeData.overrideValues({
      isHistoryClustersEnabled: false,
    });
  });

  setup(function() {
    window.history.replaceState({}, '', '/');
    document.body.innerHTML = window.trustedTypes!.emptyHTML;
    CrRouter.resetForTesting();
    BrowserProxyImpl.setInstance(new TestHistoryBrowserProxy());
    app = document.createElement('history-app');
    document.body.appendChild(app);

    assertEquals('chrome://history/', window.location.href);
    sidebar = app.$.contentSideBar;
    return microtasksFinished();
  });

  test('route updates from sidebar menu items', async function() {
    assertEquals('history', sidebar.$.menu.selected);
    assertEquals('chrome://history/', window.location.href);

    keyDownOn(sidebar.$.history, 0, [], ' ');
    await microtasksFinished();
    assertEquals('history', sidebar.$.menu.selected);
    assertEquals('chrome://history/', window.location.href);
  });

  test('search updates from route', async function() {
    assertEquals('chrome://history/', window.location.href);
    const searchTerm = 'Mei';
    assertEquals('history', app.$.content.selected);
    navigateTo('/?q=' + searchTerm, app);
    await microtasksFinished();
    assertEquals(searchTerm, app.$.toolbar.searchTerm);
  });

  test('route updates from search', async function() {
    const searchTerm = 'McCree';
    assertEquals('history', app.$.content.selected);
    app.dispatchEvent(new CustomEvent(
        'change-query',
        {bubbles: true, composed: true, detail: {search: searchTerm}}));
    await microtasksFinished();
    assertEquals('chrome://history/?q=' + searchTerm, window.location.href);
  });

  test('search is preserved across sidebar menu items', async function() {
    const searchTerm = 'Soldier76';
    assertEquals('history', sidebar.$.menu.selected);
    navigateTo('/?q=' + searchTerm, app);

    sidebar.$.history.click();
    await microtasksFinished();
    assertEquals('history', sidebar.$.menu.selected);
    assertEquals(searchTerm, app.$.toolbar.searchTerm);
    assertEquals('chrome://history/?q=' + searchTerm, window.location.href);
  });
});
