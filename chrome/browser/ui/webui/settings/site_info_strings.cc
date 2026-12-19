// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/settings/site_info_handler.h"
#include "components/phantom_strings/grit/phantom_strings.h"
#include "content/public/browser/web_ui_data_source.h"
#include "ui/base/webui/web_ui_util.h"

namespace settings {

// static
void SiteInfoHandler::AddStrings(content::WebUIDataSource* data_source) {
  static constexpr webui::LocalizedString kStrings[] = {
      {"siteInfoTitle", IDS_PHANTOM_SITE_INFO_TITLE},
      {"siteInfoSubLabel", IDS_PHANTOM_SITE_INFO_SUB_LABEL},
      {"siteInfoIntro", IDS_PHANTOM_SITE_INFO_INTRO},
      {"siteInfoChanged", IDS_PHANTOM_SITE_INFO_CHANGED},
      {"siteInfoChangedCount", IDS_PHANTOM_SITE_INFO_CHANGED_COUNT},
      {"siteInfoReset", IDS_PHANTOM_SITE_INFO_RESET},
      {"siteInfoGroupLanguage", IDS_PHANTOM_SITE_INFO_GROUP_LANGUAGE},
      {"siteInfoGroupSystem", IDS_PHANTOM_SITE_INFO_GROUP_SYSTEM},
      {"siteInfoGroupGpu", IDS_PHANTOM_SITE_INFO_GROUP_GPU},
      {"siteInfoGroupProcessor", IDS_PHANTOM_SITE_INFO_GROUP_PROCESSOR},
      {"siteInfoGroupScreen", IDS_PHANTOM_SITE_INFO_GROUP_SCREEN},
      {"siteInfoGroupStorage", IDS_PHANTOM_SITE_INFO_GROUP_STORAGE},
      {"siteInfoGroupLocation", IDS_PHANTOM_SITE_INFO_GROUP_LOCATION},
      {"siteInfoGroupConnection", IDS_PHANTOM_SITE_INFO_GROUP_CONNECTION},
      {"siteInfoSame", IDS_PHANTOM_SITE_INFO_SAME},
      {"siteInfoTimeZone", IDS_PHANTOM_SITE_INFO_TIME_ZONE},
      {"siteInfoTimeZoneNote", IDS_PHANTOM_SITE_INFO_TIME_ZONE_NOTE},
      {"siteInfoFormatLanguage", IDS_PHANTOM_SITE_INFO_FORMAT_LANGUAGE},
      {"siteInfoFormatLanguageNote", IDS_PHANTOM_SITE_INFO_FORMAT_LANGUAGE_NOTE},
      {"siteInfoLanguagesLink", IDS_PHANTOM_SITE_INFO_LANGUAGES_LINK},
      {"siteInfoKeyboardLayout", IDS_PHANTOM_SITE_INFO_KEYBOARD_LAYOUT},
      {"siteInfoKeyboardLayoutNote", IDS_PHANTOM_SITE_INFO_KEYBOARD_LAYOUT_NOTE},
      {"siteInfoOsVersion", IDS_PHANTOM_SITE_INFO_OS_VERSION},
      {"siteInfoOsVersionNote", IDS_PHANTOM_SITE_INFO_OS_VERSION_NOTE},
      {"siteInfoOsVersionNoteLinux", IDS_PHANTOM_SITE_INFO_OS_VERSION_NOTE_LINUX},
      {"siteInfoArchitecture", IDS_PHANTOM_SITE_INFO_ARCHITECTURE},
      {"siteInfoArchitectureNote", IDS_PHANTOM_SITE_INFO_ARCHITECTURE_NOTE},
      {"siteInfoWebglVendor", IDS_PHANTOM_SITE_INFO_WEBGL_VENDOR},
      {"siteInfoWebglRenderer", IDS_PHANTOM_SITE_INFO_WEBGL_RENDERER},
      {"siteInfoWebgpuVendor", IDS_PHANTOM_SITE_INFO_WEBGPU_VENDOR},
      {"siteInfoWebgpuArchitecture", IDS_PHANTOM_SITE_INFO_WEBGPU_ARCHITECTURE},
      {"siteInfoGpuNote", IDS_PHANTOM_SITE_INFO_GPU_NOTE},
      {"siteInfoGpuWarning", IDS_PHANTOM_SITE_INFO_GPU_WARNING},
      {"siteInfoHardwareConcurrency", IDS_PHANTOM_SITE_INFO_HARDWARE_CONCURRENCY},
      {"siteInfoHardwareConcurrencyNote", IDS_PHANTOM_SITE_INFO_HARDWARE_CONCURRENCY_NOTE},
      {"siteInfoDeviceMemory", IDS_PHANTOM_SITE_INFO_DEVICE_MEMORY},
      {"siteInfoScreenWidth", IDS_PHANTOM_SITE_INFO_SCREEN_WIDTH},
      {"siteInfoScreenHeight", IDS_PHANTOM_SITE_INFO_SCREEN_HEIGHT},
      {"siteInfoScreenSizeNote", IDS_PHANTOM_SITE_INFO_SCREEN_SIZE_NOTE},
      {"siteInfoScreenBars", IDS_PHANTOM_SITE_INFO_SCREEN_BARS},
      {"siteInfoScreenNote", IDS_PHANTOM_SITE_INFO_SCREEN_NOTE},
      {"siteInfoScreenWarning", IDS_PHANTOM_SITE_INFO_SCREEN_WARNING},
      {"siteInfoStorageQuota", IDS_PHANTOM_SITE_INFO_STORAGE_QUOTA},
      {"siteInfoStorageQuotaNote", IDS_PHANTOM_SITE_INFO_STORAGE_QUOTA_NOTE},
      {"siteInfoLatitude", IDS_PHANTOM_SITE_INFO_LATITUDE},
      {"siteInfoLongitude", IDS_PHANTOM_SITE_INFO_LONGITUDE},
      {"siteInfoLocationNote", IDS_PHANTOM_SITE_INFO_LOCATION_NOTE},
      {"siteInfoLocationPageNote", IDS_PHANTOM_SITE_INFO_LOCATION_PAGE_NOTE},
      {"siteInfoConnection", IDS_PHANTOM_SITE_INFO_CONNECTION},
      {"siteInfoConnectionReal", IDS_PHANTOM_SITE_INFO_CONNECTION_REAL},
      {"siteInfoConnectionNote", IDS_PHANTOM_SITE_INFO_CONNECTION_NOTE},
      {"siteInfoErrorOsVersion", IDS_PHANTOM_SITE_INFO_ERROR_OS_VERSION},
      {"siteInfoErrorWebgl", IDS_PHANTOM_SITE_INFO_ERROR_WEBGL},
      {"siteInfoErrorWebgpu", IDS_PHANTOM_SITE_INFO_ERROR_WEBGPU},
      {"siteInfoErrorRange", IDS_PHANTOM_SITE_INFO_ERROR_RANGE},
      {"siteInfoErrorScreenSize", IDS_PHANTOM_SITE_INFO_ERROR_SCREEN_SIZE},
      {"siteInfoErrorLocation", IDS_PHANTOM_SITE_INFO_ERROR_LOCATION},
      {"siteInfoImport", IDS_PHANTOM_SITE_INFO_IMPORT},
      {"siteInfoExport", IDS_PHANTOM_SITE_INFO_EXPORT},
      {"siteInfoFileNote", IDS_PHANTOM_SITE_INFO_FILE_NOTE},
      {"siteInfoImported", IDS_PHANTOM_SITE_INFO_IMPORTED},
      {"siteInfoImportedReal", IDS_PHANTOM_SITE_INFO_IMPORTED_REAL},
      {"siteInfoImportedScale", IDS_PHANTOM_SITE_INFO_IMPORTED_SCALE},
      {"siteInfoUndoImport", IDS_PHANTOM_SITE_INFO_UNDO_IMPORT},
      {"siteInfoImportErrorFile", IDS_PHANTOM_SITE_INFO_IMPORT_ERROR_FILE},
      {"siteInfoImportErrorComputer", IDS_PHANTOM_SITE_INFO_IMPORT_ERROR_COMPUTER},
      {"siteInfoImportErrorValues", IDS_PHANTOM_SITE_INFO_IMPORT_ERROR_VALUES},
      {"siteInfoLimit", IDS_PHANTOM_SITE_INFO_LIMIT},
  };
  data_source->AddLocalizedStrings(kStrings);
}

}  // namespace settings
