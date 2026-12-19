// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

/** @fileoverview The file with values for the site info dialog. */

import type {SiteInfo, SiteInfoField} from './site_info_browser_proxy.js';

export const SITE_INFO_FILE_NAME = 'phantom-site-info.json';

/** More than a file with each value at its longest has. */
export const SITE_INFO_FILE_MAX_SIZE = 64 * 1024;

const FORMAT = 'phantom-site-info';
const VERSION = 1;

export type SiteInfoValues = Partial<Record<SiteInfoField, string>>;

export interface SiteInfoFile {
  /** The kind of computer that the values are from. */
  system: string;
  processor: string;
  /** Pixels of the display for one of the screen size. */
  scale?: number;
  values: SiteInfoValues;
}

/** The fields of a file. The location is personal. */
export function getFileValues(values: SiteInfoValues): SiteInfoValues {
  const {location, ...others} = values;
  return others;
}

export function createSiteInfoFile(
    {system, processor, scale}: SiteInfo, values: SiteInfoValues): string {
  return JSON.stringify(
             {
               format: FORMAT,
               version: VERSION,
               system,
               processor,
               ...(values.screenSize ? {scale} : {}),
               values: getFileValues(values),
             },
             null, 2) +
      '\n';
}

function isObject(value: unknown): value is Record<string, unknown> {
  return typeof value === 'object' && value !== null && !Array.isArray(value);
}

/** A short one, as an error can show it. */
function isName(value: unknown): value is string {
  return typeof value === 'string' && /^[\w ]{1,20}$/.test(value);
}

/**
 * Reads the text of a file. Names that are not in `fields` have no effect. Null
 * for a text that is not of this format.
 */
export function parseSiteInfoFile(
    text: string, fields: SiteInfoField[]): SiteInfoFile|null {
  let file: unknown;
  try {
    file = JSON.parse(text);
  } catch {
    return null;
  }
  if (!isObject(file) || file['format'] !== FORMAT ||
      file['version'] !== VERSION || !isObject(file['values'])) {
    return null;
  }
  const {system, processor, scale} = file;
  if (!isName(system) || !isName(processor) ||
      (scale !== undefined && typeof scale !== 'number')) {
    return null;
  }
  const all = file['values'];
  const values = getFileValues(
      Object.fromEntries(fields.filter(field => Object.hasOwn(all, field))
                             .map(field => [field, all[field]])));
  const texts = Object.values(values);
  if (texts.length === 0 || texts.some(value => typeof value !== 'string')) {
    return null;
  }
  return {system, processor, scale, values};
}
