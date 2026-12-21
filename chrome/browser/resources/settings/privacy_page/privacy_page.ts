// Copyright 2015 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

/**
 * @fileoverview
 * 'settings-privacy-page' is the settings page containing privacy and
 * security settings.
 */
import '/shared/settings/prefs/prefs.js';
import 'chrome://resources/cr_elements/icons.html.js';
import 'chrome://resources/cr_elements/cr_link_row/cr_link_row.js';
import 'chrome://resources/cr_elements/cr_shared_style.css.js';
import 'chrome://resources/cr_elements/cr_toast/cr_toast.js';
import '../icons.html.js';
import '../privacy_icons.html.js';
import '../settings_page/settings_section.js';
import '../settings_shared.css.js';

import {PrefsMixin} from '/shared/settings/prefs/prefs_mixin.js';
import type {CrLinkRowElement} from 'chrome://resources/cr_elements/cr_link_row/cr_link_row.js';
import type {CrToastElement} from 'chrome://resources/cr_elements/cr_toast/cr_toast.js';
import {I18nMixin} from 'chrome://resources/cr_elements/i18n_mixin.js';
import {WebUiListenerMixin} from 'chrome://resources/cr_elements/web_ui_listener_mixin.js';
import {assert, assertNotReached} from 'chrome://resources/js/assert.js';
import {focusWithoutInk} from 'chrome://resources/js/focus_without_ink.js';
import {afterNextRender, PolymerElement} from 'chrome://resources/polymer/v3_0/polymer/polymer_bundled.min.js';

import type {MetricsBrowserProxy} from '../metrics_browser_proxy.js';
import {MetricsBrowserProxyImpl} from '../metrics_browser_proxy.js';
import {routes} from '../route.js';
import {RouteObserverMixin, Router} from '../router.js';
import type {Route} from '../router.js';
import {SettingsViewMixin} from '../settings_page/settings_view_mixin.js';
import {CookieControlsMode} from '../site_settings/constants.js';

import {getTemplate} from './privacy_page.html.js';
import {SiteInfoBrowserProxyImpl} from './site_info_browser_proxy.js';

export interface SettingsPrivacyPageElement {
  $: {
    clearBrowsingData: CrLinkRowElement,
    siteInfoLinkRow: CrLinkRowElement,
    siteSettingsLinkRow: CrLinkRowElement,
    securityLinkRow: CrLinkRowElement,
  };
}

const SettingsPrivacyPageElementBase =
    SettingsViewMixin(RouteObserverMixin(
        WebUiListenerMixin(I18nMixin(PrefsMixin(PolymerElement)))));

export class SettingsPrivacyPageElement extends SettingsPrivacyPageElementBase {
  static get is() {
    return 'settings-privacy-page';
  }

  static get template() {
    return getTemplate();
  }

  static get properties() {
    return {
      showClearBrowsingDataDialog_: Boolean,

      showSiteInfoDialog_: {
        type: Boolean,
        value: false,
      },

      siteInfoChangedCount_: {
        type: Number,
        value: 0,
      },

      // The label of the confirmation toast that is displayed after deletion
      // from 'Delete Browsing data' is completed.
      dbdDeletionConfirmationToastLabel_: {
        type: String,
        value: '',
      },

      shouldShowDbdDeletionConfirmationToast_: {
        type: Boolean,
        value: false,
      },
    };
  }

  declare private showClearBrowsingDataDialog_: boolean;
  declare private showSiteInfoDialog_: boolean;
  declare private siteInfoChangedCount_: number;
  declare private dbdDeletionConfirmationToastLabel_: string;
  declare private shouldShowDbdDeletionConfirmationToast_: boolean;

  private metricsBrowserProxy_: MetricsBrowserProxy =
      MetricsBrowserProxyImpl.getInstance();

  override connectedCallback() {
    super.connectedCallback();

    const setCount = (count: number) => {
      this.siteInfoChangedCount_ = count;
    };
    this.addWebUiListener('site-info-changed-count', setCount);
    SiteInfoBrowserProxyImpl.getInstance().getChangedCount().then(setCount);
  }

  override currentRouteChanged(newRoute: Route, oldRoute?: Route) {
    super.currentRouteChanged(newRoute, oldRoute);

    this.showClearBrowsingDataDialog_ =
        Router.getInstance().getCurrentRoute() === routes.CLEAR_BROWSER_DATA;
  }

  private onClearBrowsingDataClick_() {
    Router.getInstance().navigateTo(routes.CLEAR_BROWSER_DATA);
  }

  private onCookiesClick_() {
    Router.getInstance().navigateTo(routes.COOKIES);
  }

  private onCbdDialogClosed_() {
    Router.getInstance().navigateTo(routes.CLEAR_BROWSER_DATA.parent!);

    if (this.shouldShowDbdDeletionConfirmationToast_) {
      assert(this.dbdDeletionConfirmationToastLabel_);
      const toast = this.shadowRoot!.querySelector<CrToastElement>(
          '#deleteBrowsingDataToast');
      assert(toast);
      toast.show();
      this.shouldShowDbdDeletionConfirmationToast_ = false;
    }

    afterNextRender(this, () => {
      // Focus after next render has completed to ensure any a11y messages get
      // read and the UI has updated before screen readers read out the newly
      // focused element.
      const toFocus =
          this.shadowRoot!.querySelector<HTMLElement>('#clearBrowsingData');
      assert(toFocus);
      focusWithoutInk(toFocus);
    });
  }

  private onSiteSettingsLinkRowClick_() {
    Router.getInstance().navigateTo(routes.SITE_SETTINGS);
  }

  private getSiteInfoSubLabel_(count: number): string {
    return count ? this.i18n('siteInfoChangedCount', String(count)) :
                   this.i18n('siteInfoSubLabel');
  }

  private onSiteInfoClick_() {
    this.showSiteInfoDialog_ = true;
  }

  private onSiteInfoDialogClosed_() {
    this.showSiteInfoDialog_ = false;
    focusWithoutInk(this.$.siteInfoLinkRow);
  }

  private onSecurityPageClick_() {
    this.metricsBrowserProxy_.recordAction(
        'SafeBrowsing.Settings.ShowedFromParentSettings');
    Router.getInstance().navigateTo(routes.SECURITY);
  }

  private computeThirdPartyCookiesSublabel_(): string {
    const currentCookieSetting =
        this.getPref('profile.cookie_controls_mode').value;
    switch (currentCookieSetting) {
      case CookieControlsMode.OFF:
      case CookieControlsMode.INCOGNITO_ONLY:
        return this.i18n('thirdPartyCookiesLinkRowSublabelEnabled');
      case CookieControlsMode.BLOCK_THIRD_PARTY:
        return this.i18n('thirdPartyCookiesLinkRowSublabelDisabled');
      default:
        assertNotReached();
    }
  }

  private onBrowsingDataDeleted_(
      e: CustomEvent<{deletionConfirmationText: string}>) {
    this.dbdDeletionConfirmationToastLabel_ = e.detail.deletionConfirmationText;
    this.shouldShowDbdDeletionConfirmationToast_ = true;
  }

  // SettingsViewMixin implementation.
  override getFocusConfig() {
    const map = new Map();

    if (routes.COOKIES) {
      map.set(routes.COOKIES.path, '#thirdPartyCookiesLinkRow');
    }

    if (routes.SECURITY) {
      map.set(routes.SECURITY.path, '#securityLinkRow');
    }

    if (routes.SITE_SETTINGS) {
      map.set(routes.SITE_SETTINGS.path, '#siteSettingsLinkRow');
    }

    return map;
  }

  // SettingsViewMixin implementation.
  override getAssociatedControlFor(childViewId: string): HTMLElement {
    let triggerId: string|null = null;
    switch (childViewId) {
      case 'cookies':
        triggerId = 'thirdPartyCookiesLinkRow';
        break;
      case 'security':
        triggerId = 'securityLinkRow';
        break;
      case 'siteSettings':
      case 'siteSettingsAll':
      case 'siteSettingsAr':
      case 'siteSettingsAutomaticDownloads':
      case 'siteSettingsAutomaticFullscreen':
      case 'siteSettingsAutoPictureInPicture':
      case 'siteSettingsAutoVerify':
      case 'siteSettingsBackgroundSync':
      case 'siteSettingsBluetoothScanning':
      case 'siteSettingsCamera':
      case 'siteSettingsCapturedSurfaceControl':
      case 'siteSettingsClipboard':
      case 'siteSettingsFederatedIdentityApi':
      case 'siteSettingsFilesystemWrite':
      case 'siteSettingsFilesystemWriteDetails':
      case 'siteSettingsHandlers':
      case 'siteSettingsHandTracking':
      case 'siteSettingsIdleDetection':
      case 'siteSettingsImages':
      case 'siteSettingsJavascript':
      case 'siteSettingsJavascriptOptimizer':
      case 'siteSettingsKeyboardLock':
      case 'siteSettingsLocalFonts':
      case 'siteSettingsLocalNetwork':
      case 'siteSettingsLocalNetworkAccess':
      case 'siteSettingsLoopbackNetwork':
      case 'siteSettingsLocation':
      case 'siteSettingsMicrophone':
      case 'siteSettingsMidiDevices':
      case 'siteSettingsMixedscript':
      case 'siteSettingsNotifications':
      case 'siteSettingsPaymentHandler':
      case 'siteSettingsPdfDocuments':
      case 'siteSettingsPopups':
      case 'siteSettingsProtectedContent':
      case 'siteSettingsSensors':
      case 'siteSettingsSiteData':
      case 'siteSettingsSiteDetails':
      // <if expr="is_chromeos">
      case 'siteSettingsSmartCardReaders':
      case 'siteSettingsWebPrinting':
      // </if>
      case 'siteSettingsSound':
      case 'siteSettingsStorageAccess':
      case 'siteSettingsVr':
      case 'siteSettingsWindowManagement':
      case 'siteSettingsZoomLevels':
        triggerId = 'siteSettingsLinkRow';
        break;
      default:
        assertNotReached();
    }

    assert(triggerId);

    const control =
        this.shadowRoot!.querySelector<HTMLElement>(`#${triggerId}`);
    assert(
        control,
        `Failed to find associated control for child '${childViewId}'`);
    return control;
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'settings-privacy-page': SettingsPrivacyPageElement;
  }
}

customElements.define(
    SettingsPrivacyPageElement.is, SettingsPrivacyPageElement);
